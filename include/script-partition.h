// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstddef> // size_t
#include <cstdint> // uint8_t
#include "tread.hpp"

struct ScriptPartition {
    Tread::Status (*read)(uint8_t* data, size_t maxSize, size_t* bytesRead);
};
