// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstdint> // uint8_t
#include "utils/callback.hpp"

struct OutputPins {
    utils::Callback<void(uint8_t pin)> configure;
    utils::Callback<void(uint8_t pin, bool isHigh)> write;
};
