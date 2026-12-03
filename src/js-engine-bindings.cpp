// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#include <cstddef> // size_t
#include "js-engine.h"
#include "js-midi.h"
#include "js-stdlib.h"
#include "midi-stream.h"
#include "script-outputs.h"

static MidiStream streamFor(const ScriptOutputs& outputs,
    enum js_midi_output output) {
    switch (output) {
        case JS_MIDI_OUTPUT_TRS:
            return outputs.trs;
        case JS_MIDI_OUTPUT_USB_DEVICE:
            return outputs.usbDevice;
        case JS_MIDI_OUTPUT_USB_HOST:
            return outputs.usbHost;
    }

    return MidiStream{};
}

extern "C" JSValue js_sendMIDI(JSContext* ctx, enum js_midi_output output,
    int argc, JSValue* argv) {
    const ScriptEnvironment* environment =
        static_cast<const ScriptEnvironment*>(JS_GetContextOpaque(ctx));
    return JSMidi::send(ctx, argc, argv,
        streamFor(environment->outputs, output));
}

extern "C" void js_write_console(void* opaque, const char* text,
    size_t size) {
    static_cast<const ScriptEnvironment*>(opaque)->console.write(text, size);
}
