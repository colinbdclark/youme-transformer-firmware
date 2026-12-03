// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "midi-stream.h"

struct ScriptOutputs {
    MidiStream trs;
    MidiStream usbDevice;
    MidiStream usbHost;
};
