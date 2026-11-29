#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "cutils.h"
#include "mquickjs.h"
#include "tusb.h"
#include "pico/time.h"

void js_log_func(void *opaque, const void *buf, size_t buf_len) {
    (void) opaque;
    tud_cdc_write(buf, buf_len);
    tud_cdc_write_flush();
}

static int64_t get_time_ms(void) {
    return (int64_t)(time_us_64() / 1000);
}

static JSValue js_print(JSContext *ctx, JSValue *this_val,
    int argc, JSValue *argv) {
    (void) this_val;
    for (int i = 0; i < argc; i++) {
        if (i > 0) tud_cdc_write(" ", 1);
        JSCStringBuf buf;
        const char *str = JS_ToCString(ctx, argv[i], &buf);
        if (str) {
            tud_cdc_write(str, strlen(str));
        }
    }
    tud_cdc_write("\r\n", 2);
    tud_cdc_write_flush();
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

static JSValue js_performance_now(JSContext *ctx, JSValue *this_val,
    int argc, JSValue *argv) {
    (void) this_val; (void) argc; (void) argv;
    return JS_NewInt64(ctx, get_time_ms());
}

static int getInt32Property(JSContext* ctx, JSValue obj, const char* key,
    int* result) {
    JSValue value = JS_GetPropertyStr(ctx, obj, key);
    if (JS_IsException(value)) {
        return -1;
    }

    return JS_ToInt32(ctx, result, value);
}

// TODO: Generalize this for all MIDI messages.
// TODO: Follow the WebMIDI API where possible.
static JSValue js_sendMIDINote(JSContext* ctx, JSValue* this_val,
    int argc, JSValue* argv) {
    (void) this_val;

    if (argc < 1) {
        return JS_ThrowTypeError(ctx,
            "sendMIDINote: At least 1 argument is required, but none were passed.");
    }

    // Read argv[0] again after each call because objects move when the engine allocates.
    int note;
    int velocity;
    if (getInt32Property(ctx, argv[0], "note", &note) ||
        getInt32Property(ctx, argv[0], "velocity", &velocity)) {
        return JS_EXCEPTION;
    }

    JSValue typeValue = JS_GetPropertyStr(ctx, argv[0], "type");
    if (JS_IsException(typeValue)) {
        return JS_EXCEPTION;
    }

    // type is valid only until the engine's next allocation.
    JSCStringBuf typeBuf;
    size_t typeLength;
    const char* type = JS_ToCStringLen(ctx, &typeLength, typeValue, &typeBuf);
    if (type == NULL) {
        return JS_EXCEPTION;
    }

    // TODO: Actually send the MIDI message instead of just logging it.
    char output[64];
    int length = snprintf(output, sizeof(output), "C: %.*s %d %d\n",
        (int) typeLength, type, note, velocity);
    if (length < 0) {
        return JS_UNDEFINED;
    }

    size_t outputLength = (size_t) length < sizeof(output) ?
        (size_t) length : sizeof(output) - 1;
    tud_cdc_write(output, outputLength);
    tud_cdc_write_flush();

    return JS_UNDEFINED;
}

#include "js-stdlib-table.h"
