// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstddef> // size_t
#include <cstdint> // uint8_t
#include "signaletic-midi-parser.h"
#include "midi-receiver.h"

template<size_t sysexBufferSize>
struct MidiInput {
    static_assert(sysexBufferSize > 0, "The parser must have a non-zero SysEx buffer size.");

    uint8_t sysexBuffer[sysexBufferSize] = {0};
    struct sig_MidiParser parser = {};
    MidiReceiver* receiver = nullptr;

    MidiInput() = default;
    MidiInput(const MidiInput&) = delete;

    void init(MidiReceiver& midiReceiver) {
        receiver = &midiReceiver;
        sig_MidiParser_init(&parser, sysexBuffer, sysexBufferSize,
            &midiReceiver);
    }

    bool hasRoomToParse(size_t numInputBytes) const {
        return receiver->hasRoomToParse(receiver, numInputBytes,
            sysexBufferSize);
    }

    void parse(const uint8_t* bytes, size_t size) {
        sig_MidiParser_feedBytes(&parser, bytes, size);
    }

    void reset() {
        sig_MidiParser_reset(&parser);
    }
};
