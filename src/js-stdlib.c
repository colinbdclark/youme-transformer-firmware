// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#include <stddef.h> // size_t
#include <stdint.h> // int64_t
#include <string.h> // strlen

#include "mquickjs.h"
#include "js-stdlib.h"
#include "pico/time.h"

#define JS_CLASS_MIDI_OUTPUT (JS_CLASS_USER + 0)
// Must be defined before js-stdlib-table.h,
// which uses this to size its class tables.
#define JS_CLASS_COUNT (JS_CLASS_USER + 1)

static const enum js_midi_output js_midi_output_ids[] = {
    JS_MIDI_OUTPUT_TRS,
    JS_MIDI_OUTPUT_USB_DEVICE,
    JS_MIDI_OUTPUT_USB_HOST
};

static const char* const js_midi_output_names[] = {
    "trs",
    "usbDevice",
    "usbHost"
};

void js_log_func(void *opaque, const void *buf, size_t buf_len) {
    js_write_console(opaque, (const char*) buf, buf_len);
}

static int64_t get_time_ms(void) {
    return (int64_t)(time_us_64() / 1000);
}

double js_time_stamp(void) {
    return (double) time_us_64() / 1000.0;
}

static JSValue js_print(JSContext *ctx, JSValue *this_val,
    int argc, JSValue *argv) {
    (void) this_val;
    void *opaque = JS_GetContextOpaque(ctx);
    for (int i = 0; i < argc; i++) {
        if (i > 0) js_write_console(opaque, " ", 1);
        JSCStringBuf buf;
        const char *str = JS_ToCString(ctx, argv[i], &buf);
        if (str) {
            js_write_console(opaque, str, strlen(str));
        }
    }
    js_write_console(opaque, "\r\n", 2);
    return JS_UNDEFINED;
}

static JSValue js_gc(JSContext *ctx, JSValue *this_val,
    int argc, JSValue *argv) {
    (void) this_val; (void) argc; (void) argv;
    JS_GC(ctx);
    return JS_UNDEFINED;
}

static JSValue js_date_now(JSContext *ctx, JSValue *this_val,
    int argc, JSValue *argv) {
    (void) this_val; (void) argc; (void) argv;
    return JS_NewInt64(ctx, get_time_ms());
}

static JSValue js_date_constructor(JSContext *ctx, JSValue *this_val,
    int argc, JSValue *argv) {
    (void) this_val;
    argc &= ~FRAME_CF_CTOR;
    double time = (double) get_time_ms();
    if (argc == 1 && JS_IsNumber(ctx, argv[0])) {
        if (JS_ToNumber(ctx, &time, argv[0])) {
            return JS_EXCEPTION;
        }
    } else if (argc != 0) {
        return JS_ThrowTypeError(ctx, "%s", "unsupported Date() parameter");
    }

    return JS_NewDate(ctx, time);
}

static JSValue js_performance_now(JSContext *ctx, JSValue *this_val,
    int argc, JSValue *argv) {
    (void) this_val; (void) argc; (void) argv;
    return JS_NewFloat64(ctx, js_time_stamp());
}

static JSValue js_midi_output_constructor(JSContext* ctx, JSValue* this_val,
    int argc, JSValue* argv) {
    (void) this_val; (void) argc; (void) argv;
    return JS_ThrowTypeError(ctx, "%s", "Illegal constructor");
}

static JSValue js_midiOutput_send(JSContext* ctx, JSValue* this_val,
    int argc, JSValue* argv) {
    if (JS_GetClassID(ctx, *this_val) != JS_CLASS_MIDI_OUTPUT) {
        return JS_ThrowTypeError(ctx, "%s",
            "send() must be called on a MIDIOutput");
    }

    const enum js_midi_output* output = JS_GetOpaque(ctx, *this_val);
    return js_sendMIDI(ctx, *output, argc, argv);
}

static JSValue js_add_midi_output(JSContext* ctx, JSValue* outputs,
    size_t index) {
    JSValue output = JS_NewObjectClassUser(ctx, JS_CLASS_MIDI_OUTPUT, 0);
    if (JS_IsException(output)) {
        return output;
    }

    JS_SetOpaque(ctx, output, (void*) &js_midi_output_ids[index]);
    return JS_SetPropertyStr(ctx, *outputs, js_midi_output_names[index],
        output);
}

JSValue js_init_context(JSContext* ctx) {
    JSGCRef outputs_ref;
    JSValue* outputs = JS_PushGCRef(ctx, &outputs_ref);
    *outputs = JS_NewObject(ctx);
    JSValue result = *outputs;
    size_t numOutputs = sizeof(js_midi_output_ids) / sizeof(js_midi_output_ids[0]);
    for (size_t i = 0; i < numOutputs && !JS_IsException(result); i++) {
        result = js_add_midi_output(ctx, outputs, i);
    }

    if (!JS_IsException(result)) {
        result = JS_SetPropertyStr(ctx, JS_GetGlobalObject(ctx),
            "midiOutputs", *outputs);
    }

    JS_PopGCRef(ctx, &outputs_ref);

    return result;
}

// Micro QuickJS generates this table with code that causes warnings
// under -Wpedantic and -Wsign-conversion.
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wpedantic"
#pragma GCC diagnostic ignored "-Wsign-conversion"
#include "js-stdlib-table.h"
#pragma GCC diagnostic pop
