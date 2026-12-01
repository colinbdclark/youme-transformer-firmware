// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstddef> // size_t
#include "midi-input-source.h"
#include "midi-receiver.h"
#include "midi-source.h"

template<size_t numDevices, size_t numCables>
struct USBMidiHostInputs {
    MidiInputSource inputs[numDevices][numCables];
    MidiReceiver* receivers[numDevices][numCables] = {};

    USBMidiHostInputs() = default;
    USBMidiHostInputs(const USBMidiHostInputs&) = delete;

    // The inputs use numDevices * numCables consecutive source IDs, starting with the ID in config.
    void init(const MidiSource& config) {
        MidiSource inputConfig = config;
        for (size_t device = 0; device < numDevices; device++) {
            for (size_t cable = 0; cable < numCables; cable++) {
                inputs[device][cable].init(inputConfig);
                receivers[device][cable] = &inputs[device][cable].receiver;
                inputConfig.id++;
            }
        }
    }
};
