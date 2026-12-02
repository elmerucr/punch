// ---------------------------------------------------------------------
// system.hpp
// hydra
//
// Copyright © 2026 elmerucr. All rights reserved.
// ---------------------------------------------------------------------

#ifndef SYSTEM_HPP
#define SYSTEM_HPP

#include <chrono>
#include <cstdint>
#include <vector>

#include "common.hpp"
#include "vdc.hpp"

class host_t;
class nerve_t;
class storage_t;

class system_t {
private:
    std::chrono::time_point<std::chrono::steady_clock> system_start_time;
    std::chrono::time_point<std::chrono::steady_clock> end_of_frame_time;
    bool running;

    sprite_t bird;
    int8_t bird_dx;
    int8_t bird_dy;

    sprite_t swordmaster;
    sprite_t hero_girl;
    sprite_t hydra;

public:
    // 64-byte aligned virtual RAM holding tilemaps, sprite sheets, and
    // general data addressed by byte offsets (`0 .. RAM_SIZE - 1`).
    alignas(64) std::vector<uint8_t> ram;

    system_t();
    ~system_t();

    uint8_t r;
    uint8_t g;
    uint8_t b;

    host_t    *host;
    nerve_t   *nerve;
    storage_t *storage;
    vdc_t     *vdc;

    void reset();

    void run();

    uint32_t alloc_ptr;
    uint32_t bump(uint32_t size, uint32_t align = 16);
};

#endif // SYSTEM_HPP
