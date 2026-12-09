// ---------------------------------------------------------------------
// timer.hpp (punch)
//
// Copyright © 2026 elmerucr. All rights reserved.
// ---------------------------------------------------------------------

#ifndef TIMER_HPP
#define TIMER_HPP

#include <cstdint>
#include "common.hpp"

class punch_timer {
private:
    static constexpr int64_t cycles_per_minute = 60LL * SID_CLOCK_SPEED;

    bool     active{false};
    bool     interrupt{false};
    uint16_t bpm{3000};            // 50 Hz

    int64_t  cycles_left{0};
    int64_t  cycles_mod{0};

    void reload() {
        int64_t total = cycles_per_minute + cycles_mod;
        cycles_left  += total / bpm;
        cycles_mod    = total % bpm;
    }

public:
    void restart() {
        cycles_left = 0;
        cycles_mod  = 0;
        reload();
    }

    void set_bpm(uint16_t b) {
        uint16_t new_bpm = (b == 0) ? 1 : b;
        if (active) {
            // keep the same fraction of the interval remaining
            cycles_left = cycles_left * bpm / new_bpm;
            cycles_mod  = 0;
        }
        bpm = new_bpm;
    }

    void start() {
        active = true;
        restart();
    }

    void stop() { active = false; }

    void run(int64_t cycles) {
        if (!active) return;
        cycles_left -= cycles;
        while (cycles_left <= 0) {
            interrupt = true;
            reload();
        }
    }

    int64_t cycles_to_interrupt() const {
        return active ? cycles_left : INT64_MAX;   // <cstdint>
    }

    // returns true once per pending interrupt, and clears it
    bool consume_interrupt() {
        bool r = interrupt;
        interrupt = false;
        return r;
    }
};

#endif // TIMER_HPP
