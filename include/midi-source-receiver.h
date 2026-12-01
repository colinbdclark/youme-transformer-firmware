// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstddef> // size_t
#include <cstdint> // uint8_t
#include "signaletic-midi-parser.h"
#include "midi-receiver.h"
#include "midi-source.h"

struct MidiSourceReceiver : MidiReceiver {
    MidiSource* source;

    static MidiSourceReceiver forSource(MidiSource* midiSource) {
        return {{{writeMessage, writeSysexChunk, endSysex}, hasRoomToParse},
            midiSource};
    }

    static MidiSource* sourceOf(sig_MidiParser_Callbacks* callbacks) {
        return static_cast<MidiSourceReceiver*>(callbacks)->source;
    }

    static void writeMessage(sig_MidiParser_Callbacks* self,
        const uint8_t* message, size_t size) {
        sourceOf(self)->writeMessage(message, size);
    }

    static void writeSysexChunk(sig_MidiParser_Callbacks* self,
        const uint8_t* sysexData, size_t size) {
        sourceOf(self)->writeSysexChunk(sysexData, size);
    }

    static void endSysex(sig_MidiParser_Callbacks* self,
        const uint8_t* sysexData, size_t size) {
        sourceOf(self)->endSysex(sysexData, size);
    }

    static bool hasRoomToParse(const MidiReceiver* self,
        size_t numInputBytes, size_t sysexChunkSize) {
        const MidiSourceReceiver* receiver =
            static_cast<const MidiSourceReceiver*>(self);
        return receiver->source->hasRoomToParse(numInputBytes, sysexChunkSize);
    }
};
