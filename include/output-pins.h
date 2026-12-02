// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstdint> // uint8_t

struct OutputPins {
    void (*configure)(uint8_t pin);
    void (*write)(uint8_t pin, bool isHigh);
};
