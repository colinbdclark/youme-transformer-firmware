// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstdint> // uint64_t
#include "utils/callback.hpp"

struct Clock {
    // Microseconds since the board started.
    utils::Callback<uint64_t()> now;
};
