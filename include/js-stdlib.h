// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <stddef.h> // size_t

#ifdef __cplusplus
extern "C" {
#endif

#include "mquickjs.h"

extern const JSSTDLibraryDef js_stdlib;
void js_log_func(void *opaque, const void *buf, size_t buf_len);

// Milliseconds since the board started.
double js_time_stamp(void);

enum js_midi_output {
    JS_MIDI_OUTPUT_TRS,
    JS_MIDI_OUTPUT_USB_DEVICE,
    JS_MIDI_OUTPUT_USB_HOST
};

// Must be called after a context is created.
JSValue js_init_context(JSContext* ctx);

void js_write_console(void* opaque, const char* text, size_t size);

JSValue js_sendMIDI(JSContext* ctx, enum js_midi_output output, int argc,
    JSValue* argv);

#ifdef __cplusplus
}
#endif
