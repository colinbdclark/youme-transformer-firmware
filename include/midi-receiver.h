// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstddef> // size_t
#include <cstdint> // uint8_t
#include "utils/callback.hpp"

struct MidiReceiver {
    utils::Callback<void(const uint8_t* message, size_t size)> receiveMessage =
        {};
    utils::Callback<void(const uint8_t* sysexData, size_t size)>
        receiveSysexChunk = {};
    utils::Callback<void(const uint8_t* sysexData, size_t size)>
        receiveSysexEnd = {};
    utils::Callback<bool(size_t numInputBytes, size_t sysexChunkSize)>
        hasRoomToParse = utils::bind<alwaysHasRoom>();

    static bool alwaysHasRoom(size_t numInputBytes, size_t sysexChunkSize) {
        (void) numInputBytes;
        (void) sysexChunkSize;
        return true;
    }
};
