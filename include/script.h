// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstddef> // size_t
#include <cstdint> // uint8_t
#include "utils/callback.hpp"

struct Script {
    utils::Callback<void(const char* input, const uint8_t* message,
        size_t size)> onMIDI;
};
