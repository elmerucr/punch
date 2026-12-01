// ---------------------------------------------------------------------
// host.cpp
// hydra
//
// Copyright © 2026 elmerucr. All rights reserved.
// ---------------------------------------------------------------------

#include <iostream>
#include <thread>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <filesystem>

#include "host.hpp"
#include "common.hpp"

namespace {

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

host_t::host_t()
    : video_window(nullptr)
    , video_renderer(nullptr)
    , video_texture(nullptr)
    , video_texture_bytes_per_pixel(4)
    , video_scanlines(true)
    , video_scanlines_alpha(0xaa)
    , video_blend_lut{}
    , key_current{}
    , key_previous{}
{
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::cerr << "[SDL] SDL_Init failed: " << SDL_GetError() << "\n";
    }

	printf("[SDL] Version %i.%i.%i\n", SDL_MAJOR_VERSION, SDL_MINOR_VERSION, SDL_MICRO_VERSION);

	const char *base_path = SDL_GetBasePath();
	printf("[SDL] Base path is: %s\n", base_path);
	//SDL_free(base_path);
    video_init();
    physfs_init_host();
}

host_t::~host_t()
{
    physfs_shutdown_host();
    video_shutdown();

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

	int num_displays = 0;
	SDL_DisplayID *displays = SDL_GetDisplays(&num_displays);
	printf("[SDL] Number of displays: %i\n", num_displays);
	const SDL_DisplayMode *mode = SDL_GetDesktopDisplayMode(*displays);
	printf("[SDL] Desktop display mode: %ix%i\n", mode->w, mode->h);
	if ((SCANLINES * mode->w / mode->h) > PIXELS_PER_SCANLINE) {
		// display is wider than aspect ratio
		video_scaling = mode->h / SCANLINES;
		if ((mode->h % SCANLINES) == 0) {
			video_scaling--;
		}
	} else {
		video_scaling = mode->w / PIXELS_PER_SCANLINE;
		if ((mode->w % PIXELS_PER_SCANLINE) == 0) {
			video_scaling--;
		}
	}
	SDL_free(displays);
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

    SDL_SetRenderVSync(video_renderer, 1);
    int vsync = 0;
    SDL_GetRenderVSync(video_renderer, &vsync);
    if (vsync) {
        video_vsync = true;
        std::printf("[SDL] vsync every %i frame(s)\n", vsync);
    } else {
        video_vsync = false;
        std::printf("[SDL] vsync is off\n");
    }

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
            case SDL_EVENT_KEY_DOWN:
                return_value = KEYPRESS_EVENT;
                break;
            case SDL_EVENT_QUIT:
                return_value = QUIT_EVENT;
                break;
            case SDL_EVENT_DROP_FILE:
                if (event.drop.data) {
                    handle_drop_file(event.drop.data);
                }
                break;
        }
    }

    key_previous = key_current;

    const bool *sdl_keys = SDL_GetKeyboardState(nullptr);
    if (!sdl_keys) {
        key_current.fill(false);
    } else {
        key_current[key_index(input_key_t::alt)]   = sdl_keys[SDL_SCANCODE_LALT] || sdl_keys[SDL_SCANCODE_RALT];
        key_current[key_index(input_key_t::up)]    = sdl_keys[SDL_SCANCODE_UP];
        key_current[key_index(input_key_t::down)]  = sdl_keys[SDL_SCANCODE_DOWN];
        key_current[key_index(input_key_t::left)]  = sdl_keys[SDL_SCANCODE_LEFT];
        key_current[key_index(input_key_t::right)] = sdl_keys[SDL_SCANCODE_RIGHT];
        key_current[key_index(input_key_t::space)] = sdl_keys[SDL_SCANCODE_SPACE];
        key_current[key_index(input_key_t::f)]     = sdl_keys[SDL_SCANCODE_F];
        key_current[key_index(input_key_t::v)]     = sdl_keys[SDL_SCANCODE_V];
        key_current[key_index(input_key_t::h)]     = sdl_keys[SDL_SCANCODE_H];
        key_current[key_index(input_key_t::q)]     = sdl_keys[SDL_SCANCODE_Q];
        key_current[key_index(input_key_t::s)]     = sdl_keys[SDL_SCANCODE_S];
        key_current[key_index(input_key_t::x)]     = sdl_keys[SDL_SCANCODE_X];
        key_current[key_index(input_key_t::y)]     = sdl_keys[SDL_SCANCODE_Y];
    }

    if (key_down(input_key_t::alt)) {
        if (key_pressed(input_key_t::f)) {
            events_wait_until_key_released(SDL_SCANCODE_F);
            video_toggle_fullscreen();
            // Prevent downstream systems from treating this F press as normal input
            key_current[key_index(input_key_t::f)] = false;
            key_previous[key_index(input_key_t::f)] = false;
        }
        if (key_pressed(input_key_t::q)) {
            events_wait_until_key_released(SDL_SCANCODE_Q);
            return_value = QUIT_EVENT;
        }
        if (key_pressed(input_key_t::s)) {
            events_wait_until_key_released(SDL_SCANCODE_S);
            video_scanlines = !video_scanlines;
            // Prevent downstream systems from treating this S press as normal input
            key_current[key_index(input_key_t::s)] = false;
            key_previous[key_index(input_key_t::s)] = false;
        }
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

void host_t::video_update_screen(const uint8_t *buffer, uint8_t bg_r, uint8_t bg_g, uint8_t bg_b)
{
    if (!video_renderer || !video_texture) {
        return;
    }

    SDL_SetRenderDrawColor(video_renderer, bg_r, bg_g, bg_b, 255);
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

void host_t::events_wait_until_key_released(SDL_Scancode key)
{
	SDL_Event event;
	bool wait = true;
	while (wait) {
	    SDL_PollEvent(&event);
	    if ((event.type == SDL_EVENT_KEY_UP) && (event.key.scancode == key)) wait = false;
	    std::this_thread::sleep_for(std::chrono::microseconds(40000));
	}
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

void host_t::physfs_init_host()
{
    if (physfs_initialized) {
        return;
    }
    if (!PHYSFS_init(nullptr)) {
        std::printf("[host] PHYSFS_init failed: %s\n",
                    PHYSFS_getErrorByCode(PHYSFS_getLastErrorCode()));
        return;
    }

    std::printf("[host] PhysicsFS %i.%i.%i initialised\n",
        PHYSFS_VER_MAJOR,
        PHYSFS_VER_MINOR,
        PHYSFS_VER_PATCH
    );

    physfs_initialized = true;
}

void host_t::physfs_shutdown_host()
{
    if (!physfs_initialized) {
        return;
    }
    if (!mounted_path.empty()) {
        PHYSFS_unmount(mounted_path.c_str());
        mounted_path.clear();
    }
    if (!PHYSFS_deinit()) {
        std::printf("[host] PHYSFS_deinit failed: %s\n",
                    PHYSFS_getErrorByCode(PHYSFS_getLastErrorCode()));
    }
    physfs_initialized = false;
}

void host_t::handle_drop_file(const char *path)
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

    if (!physfs_initialized) {
        physfs_init_host();
        if (!physfs_initialized) {
            return;
        }
    }

    if (!mounted_path.empty()) {
        PHYSFS_unmount(mounted_path.c_str());
        mounted_path.clear();
    }

    // PHYSFS_mount mounts archives and directories read-only in PhysicsFS.
    if (!PHYSFS_mount(path, nullptr, 0)) {
        std::printf("[host] failed to mount %s (%s): %s\n",
                    path,
                    is_dir ? "directory" : "zip",
                    PHYSFS_getErrorByCode(PHYSFS_getLastErrorCode()));
        return;
    }

    mounted_path = path;
    std::printf("[host] mounted %s (%s) read-only\n",
                path,
                is_dir ? "directory" : "zip");
}
