// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "midi-source.h"
#include "midi-source-receiver.h"

struct MidiInputSource {
    MidiSource source;
    MidiSourceReceiver receiver;

    MidiInputSource() = default;
    MidiInputSource(const MidiInputSource&) = delete;

    void init(const MidiSource& config) {
        source = config;
        receiver = MidiSourceReceiver::forSource(&source);
    }
};
