// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstddef> // size_t
#include <cstdint> // uint8_t
#include "signaletic-midi-parser.h"

struct USBMidiPacket {
    // USB MIDI 1.0 code index numbers.
    static constexpr uint8_t SYSEX_START_OR_CONTINUE = 0x4;
    static constexpr uint8_t SINGLE_BYTE_SYSTEM_COMMON_OR_SYSEX_END = 0x5;
    static constexpr uint8_t SYSEX_END_WITH_TWO_BYTES = 0x6;
    static constexpr uint8_t SYSEX_END_WITH_THREE_BYTES = 0x7;
    static constexpr uint8_t SINGLE_BYTE = 0xF;

    static constexpr size_t MAX_MIDI_SIZE = 3;

    static uint8_t cable(const uint8_t packet[4]) {
        return packet[0] >> 4;
    }

    // TinyUSB's host driver notes that many USB MIDI devices send wrong code index numbers for other messages, so this method uses status bytes instead.
    static size_t midiSize(const uint8_t packet[4]) {
        switch (packet[0] & 0x0F) {
            case SYSEX_START_OR_CONTINUE:
            case SYSEX_END_WITH_THREE_BYTES:
                return 3;
            case SYSEX_END_WITH_TWO_BYTES:
                return 2;
            case SINGLE_BYTE_SYSTEM_COMMON_OR_SYSEX_END:
            case SINGLE_BYTE:
                return 1;
        }

        if (packet[1] < 0x80) {
            return 0;
        }

        return 1 + sig_MidiParser_messageDataSize(packet[1]);
    }
};
