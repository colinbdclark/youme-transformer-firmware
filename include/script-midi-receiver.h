// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstddef> // size_t
#include <cstdint> // uint8_t
#include "signaletic-midi-parser.h"
#include "midi-merger.h"
#include "midi-receiver.h"
#include "midi-source.h"
#include "script.h"

struct ScriptMidiReceiver : MidiReceiver {
    static constexpr size_t MAX_OUTPUTS = 3;

    const char* name = "";
    const MidiMerger* outputs[MAX_OUTPUTS] = {};
    Script script = {};

    ScriptMidiReceiver() = default;
    ScriptMidiReceiver(const ScriptMidiReceiver&) = delete;

    void init(const char* inputName,
        const MidiMerger* const (&outputMergers)[MAX_OUTPUTS],
        Script targetScript) {
        onMessage = writeMessage;
        onSysexChunk = ignoreSysex;
        onSysexEnd = ignoreSysex;
        hasRoomToParse = hasRoomInOutputs;
        name = inputName;
        for (size_t i = 0; i < MAX_OUTPUTS; i++) {
            outputs[i] = outputMergers[i];
        }
        script = targetScript;
    }

    static void writeMessage(sig_MidiParser_Callbacks* self,
        const uint8_t* message, size_t size) {
        ScriptMidiReceiver* receiver = static_cast<ScriptMidiReceiver*>(self);
        receiver->script.onMIDI(receiver->name, message, size);
    }

    static bool hasRoomInOutputs(const MidiReceiver* self,
        size_t numInputBytes, size_t sysexChunkSize) {
        const ScriptMidiReceiver* receiver =
            static_cast<const ScriptMidiReceiver*>(self);
        size_t queueSpace = MidiSource::queueSpaceNeededToParse(numInputBytes,
            sysexChunkSize);
        for (const MidiMerger* output : receiver->outputs) {
            if (output != nullptr &&
                !output->hasRoom(queueSpace, numInputBytes)) {
                return false;
            }
        }

        return true;
    }

    static void ignoreSysex(sig_MidiParser_Callbacks* self,
        const uint8_t* sysexData, size_t size) {
        (void) self;
        (void) sysexData;
        (void) size;
    }
};
