// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstdint> // uint64_t

struct Clock {
    // Microseconds since the board started.
    uint64_t (*now)();
};
