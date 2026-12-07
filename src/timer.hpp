// ---------------------------------------------------------------------
// timer.hpp (hydra)
//
// Copyright © 2026 elmerucr. All rights reserved.
// ---------------------------------------------------------------------

#ifndef TIMER_HPP
#define TIMER_HPP

#include <cstdint>
#include "common.hpp"

class timer_t {
private:
    bool active{false};

    uint16_t bpm{3000};     // 50 Hz
    int  cycles_left{0};
    int  cycles_per_interval{(60 * SID_CLOCK) / 3000};
public:
    void set_bpm(uint16_t b) {
        if (b == 0) return;
        cycles_per_interval = (60 * SID_CLOCK) / b;
    }
    void start() {

    }
    void stop() {

    }
    int consume_remaining() {

    }
};

#endif // TIMER_HPP
