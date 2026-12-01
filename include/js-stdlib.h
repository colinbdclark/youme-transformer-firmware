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

/**
 * Returns a high-resolution timestamp representing milliseconds since boot.
 */
double js_time_stamp(void);

/**
 * Sends a MIDI message.
 *
 * Must be defined by the application.
 * Called by midiOutput.send() from JavaScript.
 */
JSValue js_sendMIDI(JSContext* ctx, int argc, JSValue* argv);

#ifdef __cplusplus
}
#endif
