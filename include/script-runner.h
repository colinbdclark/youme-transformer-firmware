// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstddef> // size_t

struct ScriptRunner {
    // Returns false if the script throws an exception while it loads.
    bool (*run)(const char* source, size_t size, const char* name);
};
