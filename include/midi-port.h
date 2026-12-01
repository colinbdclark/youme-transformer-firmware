// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstddef> // size_t
#include <cstdint> // uint8_t
#include "midi-input.h"

template<size_t sysexBufferSize,
         size_t readBufferSize>
struct MidiPort {
    MidiInput<sysexBufferSize> input;
    uint8_t readBuffer[readBufferSize] = {0};
};
