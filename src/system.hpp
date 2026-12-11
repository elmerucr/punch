// ---------------------------------------------------------------------
// system.hpp (punch)
//
// Copyright © 2026 elmerucr. All rights reserved.
// ---------------------------------------------------------------------

#ifndef SYSTEM_HPP
#define SYSTEM_HPP

#include <chrono>
#include <cstdint>
#include <vector>

#include "common.hpp"
#include "sound.hpp"
#include "timer.hpp"
#include "vdc.hpp"

class host_t;
class proton_t;
class stats_t;
class storage_t;

class system_t {
private:
    std::chrono::time_point<std::chrono::steady_clock> system_start_time;
    std::chrono::time_point<std::chrono::steady_clock> end_of_frame_time;
    bool running;

    sprite_t font_4x8;
    sprite_t font_cbm_8x8;

    sprite_t swordmaster;
    sprite_t hero;
    sprite_t punch;

public:
    system_t();
    ~system_t();

    // RAM holding tilemaps, sprite sheets, and
    // general data addressed by byte offsets (`0 .. RAM_SIZE - 1`).
    std::vector<uint8_t> ram;

    host_t    *host;
    proton_t  *proton;
	sound_ic  *sound;
    stats_t   *stats;
    storage_t *storage;
    punch_timer timers[4];
    vdc_t     *vdc;

    void reset();

    void run();

    uint32_t alloc_ptr;
    uint32_t bump(uint32_t size, uint32_t align = 16);
};

#endif // SYSTEM_HPP
