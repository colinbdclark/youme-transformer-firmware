// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstdint> // uint8_t
#include "pico/stdlib.h"

struct LED {
    uint8_t gpioPin;
    bool isOn;

    void init(uint8_t pin) {
        gpioPin = pin;
        isOn = false;

        gpio_init(gpioPin);
        gpio_set_dir(gpioPin, GPIO_OUT);
        gpio_put(gpioPin, 0);
    }

    void on() {
        if (isOn == false) {
            isOn = true;
            gpio_put(gpioPin, 1);
        }
    }

    void off() {
        if (isOn == true) {
            isOn = false;
            gpio_put(gpioPin, 0);
        }
    }

    void toggle() {
        isOn = !isOn;
        gpio_put(gpioPin, (int) isOn);
    }
};
