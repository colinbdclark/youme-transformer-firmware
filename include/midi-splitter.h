// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstddef> // size_t
#include <cstdint> // uint8_t
#include "midi-receiver.h"

struct MidiSplitter {
    MidiReceiver first = {};
    MidiReceiver second = {};

    MidiSplitter() = default;
    MidiSplitter(const MidiSplitter&) = delete;

    void init(MidiReceiver firstReceiver, MidiReceiver secondReceiver) {
        first = firstReceiver;
        second = secondReceiver;
    }

    void receiveMessage(const uint8_t* message, size_t size) {
        first.receiveMessage(message, size);
        second.receiveMessage(message, size);
    }

    void receiveSysexChunk(const uint8_t* sysexData, size_t size) {
        first.receiveSysexChunk(sysexData, size);
        second.receiveSysexChunk(sysexData, size);
    }

    void receiveSysexEnd(const uint8_t* sysexData, size_t size) {
        first.receiveSysexEnd(sysexData, size);
        second.receiveSysexEnd(sysexData, size);
    }

    bool hasRoomToParse(size_t numInputBytes, size_t sysexChunkSize) const {
        return first.hasRoomToParse(numInputBytes, sysexChunkSize) &&
            second.hasRoomToParse(numInputBytes, sysexChunkSize);
    }
};
