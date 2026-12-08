// ---------------------------------------------------------------------
// host.cpp (hydra)
//
// Copyright © 2026 elmerucr. All rights reserved.
// ---------------------------------------------------------------------

#include <iostream>
#include <thread>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <vector>

#include "host.hpp"
#include "common.hpp"
#include "storage.hpp"
#include "system.hpp"

namespace {

// Audio latency settings
constexpr int AUDIO_DEVICE_SAMPLE_FRAMES = 512;	// requested device buffer size (frames), the driver may round up
constexpr int AUDIO_PREFILL_MS = 25;		// silence queued before the device starts

inline uint32_t video_blend(uint32_t c0, uint32_t c1, uint8_t alpha)
{
    return
        ((((c0 & 0x00ff00ff) + (c1 & 0x00ff00ff)) >> 1) & 0x00ff00ff) |
        ((((c0 & 0x0000ff00) + (c1 & 0x0000ff00)) >> 1) & 0x0000ff00) |
        (static_cast<uint32_t>(alpha) << 24);
}

constexpr std::size_t key_index(input_key_t k)
{
    return static_cast<std::size_t>(k);
}

} // namespace

host_t::host_t(system_t *owner)
    : sys(owner)
    , video_window(nullptr)
    , video_renderer(nullptr)
    , video_texture(nullptr)
    , video_texture_bytes_per_pixel(4)
    , video_scanlines(true)
    , video_scanlines_alpha(0xaa)
    , video_blend_lut{}
    , key_current{}
    , key_previous{}
{
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO)) {
        std::cerr << "[SDL] SDL_Init failed: " << SDL_GetError() << "\n";
    }

	std::printf("[SDL] Version %i.%i.%i\n", SDL_MAJOR_VERSION, SDL_MINOR_VERSION, SDL_MICRO_VERSION);

	const char *base_path = SDL_GetBasePath();
    if (base_path) {
	    std::printf("[SDL] Base path is: %s\n", base_path);
    }
	//SDL_free(base_path);
    audio_init();
    video_init();
}

host_t::~host_t()
{
    video_shutdown();
    audio_cleanup();

    if (SDL_WasInit(SDL_INIT_VIDEO)) {
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
    }
}

void host_t::video_init_blend_lut()
{
    for (int i = 0; i < 256; i++) {
        const uint32_t c0 = palette[i];
        for (int j = 0; j < 256; j++) {
            video_blend_lut[i][j] = video_blend(c0, palette[j], video_scanlines_alpha);
        }
    }
}

bool host_t::video_init()
{
    video_init_blend_lut();

    // print the list of video backends
    int num_video_drivers = SDL_GetNumVideoDrivers();
    printf("[SDL] Display %d video backend(s) compiled into SDL: ", num_video_drivers);
    for (int i=0; i<num_video_drivers; i++) {
        printf(" \'%s\' ", SDL_GetVideoDriver(i));
    }
    printf("\n[SDL] Display now using backend '%s'\n", SDL_GetCurrentVideoDriver());

    // Choose an integer window scale from the desktop size. If SDL can't tell
    // us (no display, init failure, odd backend), fall back to a fixed scale.
    constexpr int DEFAULT_SCALING = 3;
    video_scaling = DEFAULT_SCALING;

    int num_displays = 0;
    SDL_DisplayID *displays = SDL_GetDisplays(&num_displays);
    std::printf("[SDL] Number of displays: %i\n", num_displays);

    const SDL_DisplayMode *mode =
        (displays && num_displays > 0) ? SDL_GetDesktopDisplayMode(displays[0]) : nullptr;

    if (mode && mode->w > 0 && mode->h > 0) {
        std::printf("[SDL] Desktop display mode: %ix%i\n", mode->w, mode->h);
        if ((SCANLINES * mode->w / mode->h) > PIXELS_PER_SCANLINE) {
            // display is wider than aspect ratio
            video_scaling = mode->h / SCANLINES;
            if ((mode->h % SCANLINES) == 0) video_scaling--;
        } else {
            video_scaling = mode->w / PIXELS_PER_SCANLINE;
            if ((mode->w % PIXELS_PER_SCANLINE) == 0) video_scaling--;
        }
    } else {
        std::printf("[SDL] No desktop display mode available (%s), using %ix scaling\n",
                    SDL_GetError(), DEFAULT_SCALING);
    }
    SDL_free(displays);                      // SDL_free(nullptr) is a no-op
    if (video_scaling < 1) video_scaling = 1;
    printf("[SDL] Video scaling will be %i time%s\n", video_scaling, (video_scaling == 1) ? "" : "s");

    video_window = SDL_CreateWindow(
        "hydra",
        video_scaling * PIXELS_PER_SCANLINE,
        video_scaling * SCANLINES,
        SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_RESIZABLE
    );
    if (!video_window) {
        std::cerr << "SDL_CreateWindow failed: " << SDL_GetError() << "\n";
        video_shutdown();
        return false;
    }

    SDL_SetWindowAspectRatio(
        video_window,
        static_cast<float>(PIXELS_PER_SCANLINE) / SCANLINES,
        static_cast<float>(PIXELS_PER_SCANLINE) / SCANLINES
    );
    SDL_SetWindowPosition(video_window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);

    video_renderer = SDL_CreateRenderer(video_window, nullptr);
    if (!video_renderer) {
        std::cerr << "SDL_CreateRenderer failed: " << SDL_GetError() << "\n";
        video_shutdown();
        return false;
    }
	if (video_renderer) {
		std::printf("[SDL] Created a \"%s\" renderer\n", SDL_GetRendererName(video_renderer));
	}

	int w{}, h{};
	SDL_GetRenderOutputSize(video_renderer, &w, &h);
	printf("[SDL] Renderer outputs at %ix%i\n", w, h);

    int vsync_interval = 0;
    if (mode && mode->refresh_rate > 0.0f) {
        const int n = static_cast<int>(mode->refresh_rate / FPS + 0.5f);   // 60→1, 120→2, 180→3
        if (n >= 1 && std::fabs(mode->refresh_rate - n * FPS) < 0.6f * n) vsync_interval = n;
        std::printf("[SDL] Display refresh rate is %.2f Hz\n", mode->refresh_rate);
    }

    int actual = 0;
    if (vsync_interval > 0 && SDL_SetRenderVSync(video_renderer, vsync_interval)) {
        SDL_GetRenderVSync(video_renderer, &actual);
    }
    if (actual != vsync_interval || actual < 1) {           // not what we asked for: pace in software
        SDL_SetRenderVSync(video_renderer, 0);
        actual = 0;
    }
    video_vsync = (actual >= 1);
    std::printf(video_vsync ? "[SDL] vsync every %i frame(s)\n" : "[SDL] vsync is off, using software pacing\n", actual);

    SDL_SetRenderLogicalPresentation(
        video_renderer,
        PIXELS_PER_SCANLINE,
        SCANLINES,
        SDL_LOGICAL_PRESENTATION_LETTERBOX
    );

    SDL_HideCursor();

    video_texture = SDL_CreateTexture(
        video_renderer,
        SDL_PIXELFORMAT_ARGB8888,
        SDL_TEXTUREACCESS_STREAMING,
        PIXELS_PER_SCANLINE,
        2 * SCANLINES
    );
    if (!video_texture) {
        std::cerr << "SDL_CreateTexture failed: " << SDL_GetError() << "\n";
        video_shutdown();
        return false;
    }

    video_texture_bytes_per_pixel = static_cast<uint8_t>(SDL_BITSPERPIXEL(video_texture->format) >> 3);
    SDL_SetTextureScaleMode(video_texture, SDL_SCALEMODE_PIXELART);
    SDL_SetTextureBlendMode(video_texture, SDL_BLENDMODE_ADD);

    return true;
}

void host_t::video_shutdown()
{
    if (video_texture) {
        SDL_DestroyTexture(video_texture);
        video_texture = nullptr;
    }
    if (video_renderer) {
        SDL_DestroyRenderer(video_renderer);
        video_renderer = nullptr;
    }
    if (video_window) {
        SDL_DestroyWindow(video_window);
        video_window = nullptr;
    }
}

enum events_output_state host_t::events_process_events()
{
    enum events_output_state return_value = NO_EVENT;

    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        switch (event.type) {
            case SDL_EVENT_QUIT:
                return_value = QUIT_EVENT;
                break;
            case SDL_EVENT_KEY_DOWN:
                if (return_value != QUIT_EVENT) return_value = KEYPRESS_EVENT;
                break;
            case SDL_EVENT_DROP_FILE:
                if (event.drop.data) {
                    events_handle_drop_file(event.drop.data);
                }
                break;
        }
    }

    key_previous = key_current;

    std::array<bool, static_cast<std::size_t>(input_key_t::count)> raw{};
    if (const bool *s = SDL_GetKeyboardState(nullptr)) {
        raw[key_index(input_key_t::alt)]   = s[SDL_SCANCODE_LALT] || s[SDL_SCANCODE_RALT];
        raw[key_index(input_key_t::up)]    = s[SDL_SCANCODE_UP];
        raw[key_index(input_key_t::down)]  = s[SDL_SCANCODE_DOWN];
        raw[key_index(input_key_t::left)]  = s[SDL_SCANCODE_LEFT];
        raw[key_index(input_key_t::right)] = s[SDL_SCANCODE_RIGHT];
        raw[key_index(input_key_t::space)] = s[SDL_SCANCODE_SPACE];
        raw[key_index(input_key_t::a)]     = s[SDL_SCANCODE_A];
        raw[key_index(input_key_t::d)]     = s[SDL_SCANCODE_D];
        raw[key_index(input_key_t::f)]     = s[SDL_SCANCODE_F];
        raw[key_index(input_key_t::v)]     = s[SDL_SCANCODE_V];
        raw[key_index(input_key_t::h)]     = s[SDL_SCANCODE_H];
        raw[key_index(input_key_t::q)]     = s[SDL_SCANCODE_Q];
        raw[key_index(input_key_t::r)]     = s[SDL_SCANCODE_R];
        raw[key_index(input_key_t::s)]     = s[SDL_SCANCODE_S];
        raw[key_index(input_key_t::x)]     = s[SDL_SCANCODE_X];
        raw[key_index(input_key_t::y)]     = s[SDL_SCANCODE_Y];
    }

    for (std::size_t i = 0; i < raw.size(); ++i) {
        if (!raw[i]) key_suppressed[i] = false;        // released: lift suppression
        key_current[i] = raw[i] && !key_suppressed[i];
    }

    auto consume = [&](input_key_t k) {
        const auto i = key_index(k);
        key_suppressed[i] = true;
        key_current[i]    = false;
        key_previous[i]   = false;
    };

    if (key_down(input_key_t::alt)) {
        if (key_pressed(input_key_t::a)) { video_change_contrast(); consume(input_key_t::a); }
        if (key_pressed(input_key_t::d)) { video_change_scanlines_alpha(); consume(input_key_t::d); }
        if (key_pressed(input_key_t::f)) { video_toggle_fullscreen(); consume(input_key_t::f); }
        if (key_pressed(input_key_t::q)) { return_value = QUIT_EVENT;  consume(input_key_t::q); }
        if (key_pressed(input_key_t::r)) { sys->reset();               consume(input_key_t::r); }
        if (key_pressed(input_key_t::s)) { video_scanlines = !video_scanlines; consume(input_key_t::s); }
    }

    return return_value;
}

bool host_t::key_down(input_key_t key) const
{
    return key_current[key_index(key)];
}

bool host_t::key_pressed(input_key_t key) const
{
    const std::size_t idx = key_index(key);
    return key_current[idx] && !key_previous[idx];
}

bool host_t::key_released(input_key_t key) const
{
    const std::size_t idx = key_index(key);
    return !key_current[idx] && key_previous[idx];
}

void host_t::video_update_screen(const uint8_t *buffer)
{
    if (!video_renderer || !video_texture) {
        return;
    }

    SDL_SetRenderDrawColor(video_renderer, video_contrast, video_contrast, video_contrast, 255);
    SDL_RenderClear(video_renderer);

    void *pixels = nullptr;
    int pitch = 0;

    if (SDL_LockTexture(video_texture, nullptr, &pixels, &pitch)) {
        const int stride = pitch / video_texture_bytes_per_pixel;
        const int row_advance = (stride * 2) - PIXELS_PER_SCANLINE;

        const uint8_t *cur_pix_src = buffer;
        const uint8_t *nxt_pix_src = cur_pix_src + PIXELS_PER_SCANLINE;
        uint32_t *cur_pix_dst = static_cast<uint32_t *>(pixels);
        uint32_t *nxt_pix_dst = cur_pix_dst + stride;

        if (video_scanlines) {
            for (int y = 0; y < SCANLINES; y++) {
                if (y == (SCANLINES - 1)) {
                    nxt_pix_src = cur_pix_src;
                }
                for (int x = 0; x < PIXELS_PER_SCANLINE; x++) {
                    const uint8_t idx0 = *cur_pix_src++;
                    const uint8_t idx1 = *nxt_pix_src++;
                    *cur_pix_dst++ = palette[idx0];
                    *nxt_pix_dst++ = video_blend_lut[idx0][idx1];
                }
                cur_pix_dst += row_advance;
                nxt_pix_dst += row_advance;
            }
        } else {
            for (int y = 0; y < SCANLINES; y++) {
                for (int x = 0; x < PIXELS_PER_SCANLINE; x++) {
                    const uint32_t c0 = palette[*cur_pix_src++];
                    *cur_pix_dst++ = c0;
                    *nxt_pix_dst++ = c0;
                }
                cur_pix_dst += row_advance;
                nxt_pix_dst += row_advance;
            }
        }

        SDL_UnlockTexture(video_texture);
    }

    SDL_RenderTexture(video_renderer, video_texture, nullptr, nullptr);
    SDL_RenderPresent(video_renderer);
}

void host_t::video_toggle_fullscreen()
{
	bool video_fullscreen = (SDL_GetWindowFlags(video_window) & SDL_WINDOW_FULLSCREEN);
	SDL_SetWindowFullscreen(video_window, !video_fullscreen);
}

namespace {

bool has_zip_extension(const std::filesystem::path &p)
{
    if (!p.has_extension()) {
        return false;
    }
    std::string ext = p.extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return ext == ".zip";
}

bool is_zip_or_dir(const std::filesystem::path &p, bool &is_dir_out)
{
    std::error_code ec;
    if (!std::filesystem::exists(p, ec) || ec) {
        return false;
    }
    if (std::filesystem::is_directory(p, ec) && !ec) {
        is_dir_out = true;
        return true;
    }
    if (std::filesystem::is_regular_file(p, ec) && !ec && has_zip_extension(p)) {
        is_dir_out = false;
        return true;
    }
    return false;
}

} // namespace


void host_t::events_handle_drop_file(const char *path)
{
    if (!path || *path == '\0') {
        std::printf("[host] (empty path) is not a zip nor a directory\n");
        return;
    }

    const std::filesystem::path fs_path(path);
    bool is_dir = false;
    if (!is_zip_or_dir(fs_path, is_dir)) {
        std::printf("[host] %s is not a zip nor a directory\n", path);
        return;
    }

    sys->storage->mount_drop(path, is_dir);
}

void host_t::video_change_contrast()
{
    video_contrast += 8;
    if (video_contrast == 80) video_contrast = 0;
}

void host_t::video_change_scanlines_alpha()
{
    video_scanlines_alpha += 0x11;
    video_init_blend_lut();
}

void host_t::audio_init()
{
	/*
	 * Print the list of audio backends
	 */
	int numAudioDrivers = SDL_GetNumAudioDrivers();
	printf("[SDL] audio backend(s): %d compiled into SDL: ", numAudioDrivers);
	for (int i=0; i<numAudioDrivers; i++) {
		printf(" \'%s\' ", SDL_GetAudioDriver(i));
	}
	printf("\n");

	/*
	 * Ask for a small device buffer. This must be set before the device
	 * is opened. The default depends on the sample rate (about 21 ms
	 * at 48 kHz) and is a large part of the total latency.
	 */
	char frames_string[16];
	snprintf(frames_string, sizeof(frames_string), "%d", AUDIO_DEVICE_SAMPLE_FRAMES);
	SDL_SetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, frames_string);

	// What's this all about???
	SDL_zero(audio_spec);

	/*
	 * Define audio specification
	 */
	audio_spec.freq = SAMPLE_RATE;
	audio_spec.format = SDL_AUDIO_F32;
	audio_spec.channels = 2;

	audio_bytes_per_sample = SDL_AUDIO_BITSIZE(audio_spec.format) / 8;
	audio_bytes_per_ms = (double)SAMPLE_RATE * audio_spec.channels * audio_bytes_per_sample / 1000;

	/*
	 * Open audio device, allowing any changes to the specification
	 */
    audio_stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &audio_spec, nullptr, nullptr);
    if (!audio_stream) {
        // no audio: carry on silently, queue_audio() and friends check for this
        SDL_Log("[SDL] Couldn't create audio stream: %s (continuing without audio)", SDL_GetError());
        return;
    }

	printf("[SDL] audio now using backend '%s'\n", SDL_GetCurrentAudioDriver());
	printf("[SDL] audio information / format:\n");
	printf("[SDL]  frequency  : %d\n", audio_spec.freq);
	printf("[SDL]  float      : %s\n", SDL_AUDIO_ISFLOAT(audio_spec.format) ? "yes" : "no");
	printf("[SDL]  signed     : %s\n", SDL_AUDIO_ISSIGNED(audio_spec.format) ? "yes" : "no");
	printf("[SDL]  big endian : %s\n", SDL_AUDIO_ISBIGENDIAN(audio_spec.format) ? "yes" : "no");
	printf("[SDL]  bitsize    : %d\n", SDL_AUDIO_BITSIZE(audio_spec.format));
	printf("[SDL]  channels   : %d\n", audio_spec.channels);

	printf("[SDL] audio is using %d bytes per sample per channel\n", audio_bytes_per_sample);
	printf("[SDL] audio is using %f bytes per ms\n", audio_bytes_per_ms);

	/*
	 * audio_spec above is what was requested for the stream, ask the
	 * device what it really uses (SDL converts if they differ).
	 */
	SDL_AudioSpec device_spec;
	SDL_zero(device_spec);
	int device_frames = 0;
	if (SDL_GetAudioDeviceFormat(SDL_GetAudioStreamDevice(audio_stream), &device_spec, &device_frames) && device_spec.freq > 0) {
		audio_device_frames = device_frames;
		audio_device_ms = 1000.0 * device_frames / device_spec.freq;
		printf("[SDL] audio device: %d Hz, %d channels, %d frames buffer = %.1f ms (requested %d frames)\n",
			device_spec.freq, device_spec.channels, device_frames, audio_device_ms, AUDIO_DEVICE_SAMPLE_FRAMES);
	} else {
		printf("[SDL] audio device format unknown: %s\n", SDL_GetError());
	}

	/*
	 * Start with some silence in the stream, otherwise the device
	 * underruns right away and the buffer level starts at zero.
	 */
	const size_t frame_bytes = (size_t)audio_spec.channels * audio_bytes_per_sample;
	const size_t prefill_frames = ((size_t)SAMPLE_RATE * AUDIO_PREFILL_MS) / 1000;
	std::vector<uint8_t> silence(prefill_frames * frame_bytes, 0);	// zero bytes are silence in a float format
	SDL_PutAudioStreamData(audio_stream, silence.data(), (int)silence.size());

	printf("[SDL] start audio (%d ms prefill)\n", AUDIO_PREFILL_MS);
    SDL_ResumeAudioStreamDevice(audio_stream);
}

void host_t::audio_cleanup()
{
	printf("[SDL] cleanup audio\n");
	if (audio_stream) SDL_PauseAudioStreamDevice(audio_stream);
}
