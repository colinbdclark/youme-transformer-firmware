// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstdint> // uint8_t
#include "pico/stdlib.h"

struct PicoOutputPins {
    static void configure(uint8_t pin) {
        gpio_init(pin);
        gpio_set_dir(pin, GPIO_OUT);
    }

    static void write(uint8_t pin, bool isHigh) {
        gpio_put(pin, isHigh);
    }
};
