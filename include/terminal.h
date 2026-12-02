// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstddef> // size_t

struct Terminal {
    bool (*isConnected)();
    // Returns the number of bytes written from the start of the text buffer.
    size_t (*write)(const char* text, size_t size);
};
