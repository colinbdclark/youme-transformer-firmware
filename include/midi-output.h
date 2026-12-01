// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstddef> // size_t
#include <cstdint> // uint8_t

struct MidiOutput {
    /**
     * @return the number of bytes, from the start of the buffer, that were written
     */
    size_t (*write)(const uint8_t* bytes, size_t size);
};
