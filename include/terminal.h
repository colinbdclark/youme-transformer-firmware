// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstddef> // size_t
#include "utils/callback.hpp"

struct Terminal {
    utils::Callback<bool()> isConnected;
    utils::Callback<size_t(const char* text, size_t size)> write;
};
