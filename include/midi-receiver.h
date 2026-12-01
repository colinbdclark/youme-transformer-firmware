// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstddef> // size_t
#include "signaletic-midi-parser.h"

struct MidiReceiver : sig_MidiParser_Callbacks {
    bool (*hasRoomToParse)(const MidiReceiver* self, size_t numInputBytes,
        size_t sysexChunkSize) = alwaysHasRoom;

    static bool alwaysHasRoom(const MidiReceiver* self, size_t numInputBytes,
        size_t sysexChunkSize) {
        (void) self;
        (void) numInputBytes;
        (void) sysexChunkSize;
        return true;
    }
};
