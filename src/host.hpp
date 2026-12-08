// ---------------------------------------------------------------------
// host.hpp (hydra)
//
// Copyright © 2026 elmerucr. All rights reserved.
// ---------------------------------------------------------------------

#ifndef HOST_HPP
#define HOST_HPP

#include <array>
#include <cstdint>
#include <string>

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

enum events_output_state {
	QUIT_EVENT = -1,
	NO_EVENT = 0,
	KEYPRESS_EVENT = 1
};

enum class input_key_t : uint8_t {
    alt,
    up,
    down,
    left,
    right,
    space,
    a,
    d,
    f,
    v,
    h,
    x,
    y,
    q,
    r,
    s,
    count
};

class system_t;

class host_t {
private:
    system_t *sys;

	// Audio related
	SDL_AudioStream *audio_stream = nullptr;
	SDL_AudioDeviceID audio_device;
	SDL_AudioSpec audio_spec;
	double audio_bytes_per_ms;
	uint8_t audio_bytes_per_sample;
	void audio_init();
	void audio_cleanup();

    // video related
    SDL_Window           *video_window;
    SDL_Renderer         *video_renderer;
	bool                 video_vsync;
    SDL_Texture          *video_texture;
    int	                 video_scaling{1};
    alignas(64) uint32_t video_blend_lut[256][256];
    uint8_t              video_texture_bytes_per_pixel;
    bool                 video_scanlines;
    uint8_t              video_scanlines_alpha;
    void                 video_change_scanlines_alpha();
    void                 video_init_blend_lut();
    bool                 video_init();
    void                 video_shutdown();
    void                 video_toggle_fullscreen();
    uint8_t              video_contrast{8};
    void                 video_change_contrast();

    // event related
    std::array<bool, static_cast<std::size_t>(input_key_t::count)> key_current;
    std::array<bool, static_cast<std::size_t>(input_key_t::count)> key_previous;
    std::array<bool, static_cast<std::size_t>(input_key_t::count)> key_suppressed{};
    void events_handle_drop_file(const char *path);

public:
    explicit host_t(system_t *sys);
    ~host_t();

	// Audio related
	inline void queue_audio(void *buffer, unsigned size) { SDL_PutAudioStreamData(audio_stream, buffer, size); }
	inline unsigned int get_queued_audio_size_bytes() { return SDL_GetAudioStreamAvailable(audio_stream); }
	inline uint8_t get_bytes_per_sample() { return audio_bytes_per_sample; }
	inline double get_bytes_per_ms() { return audio_bytes_per_ms; }

    // Video related
    void video_update_screen(const uint8_t *buffer);
    inline bool video_vsync_disabled() { return !video_vsync; }

    // Event related
    enum events_output_state events_process_events();
    bool key_down(input_key_t key) const;
    bool key_pressed(input_key_t key) const;
    bool key_released(input_key_t key) const;
};

#endif // HOST_HPP
