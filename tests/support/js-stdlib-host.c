// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#include <stddef.h> // size_t, NULL
#include <string.h> // memcpy
#include "js-stdlib.h"
#include "js-log.h"

#define LOG_SIZE 4096

static char logText[LOG_SIZE];
static size_t logLength;

void jsLog_clear(void) {
    logLength = 0;
    logText[0] = '\0';
}

const char* jsLog_text(void) {
    return logText;
}

static void appendToLog(const void* buf, size_t size) {
    size_t space = LOG_SIZE - 1 - logLength;
    size_t length = size < space ? size : space;
    memcpy(logText + logLength, buf, length);
    logLength += length;
    logText[logLength] = '\0';
}

JSValue js_init_context(JSContext* ctx) {
    (void) ctx;
    return JS_UNDEFINED;
}

void js_log_func(void* opaque, const void* buf, size_t buf_len) {
    appendToLog(buf, buf_len);
    js_write_console(opaque, (const char*) buf, buf_len);
}

static JSValue js_print(JSContext* ctx, JSValue* this_val,
    int argc, JSValue* argv) {
    (void) this_val;

    for (int i = 0; i < argc; i++) {
        if (i > 0) {
            appendToLog(" ", 1);
        }

        JSCStringBuf buf;
        size_t length;
        const char* str = JS_ToCStringLen(ctx, &length, argv[i], &buf);
        if (str == NULL) {
            return JS_EXCEPTION;
        }
        appendToLog(str, length);
    }
    appendToLog("\n", 1);

    return JS_UNDEFINED;
}

static JSValue js_gc(JSContext* ctx, JSValue* this_val,
    int argc, JSValue* argv) {
    (void) this_val; (void) argc; (void) argv;
    JS_GC(ctx);
    return JS_UNDEFINED;
}

static JSValue js_date_now(JSContext* ctx, JSValue* this_val,
    int argc, JSValue* argv) {
    (void) this_val; (void) argc; (void) argv;
    return JS_NewInt32(ctx, 0);
}

static JSValue js_date_constructor(JSContext* ctx, JSValue* this_val,
    int argc, JSValue* argv) {
    (void) this_val;
    argc &= ~FRAME_CF_CTOR;
    double time = 0;
    if (argc == 1 && JS_IsNumber(ctx, argv[0])) {
        if (JS_ToNumber(ctx, &time, argv[0])) {
            return JS_EXCEPTION;
        }
    } else if (argc != 0) {
        return JS_ThrowTypeError(ctx, "%s", "unsupported Date() parameter");
    }

    return JS_NewDate(ctx, time);
}

static JSValue js_performance_now(JSContext* ctx, JSValue* this_val,
    int argc, JSValue* argv) {
    (void) this_val; (void) argc; (void) argv;
    return JS_NewInt32(ctx, 0);
}

static JSValue unavailable(JSContext* ctx) {
    return JS_ThrowInternalError(ctx, "not available in the host tests");
}

static JSValue js_load(JSContext* ctx, JSValue* this_val,
    int argc, JSValue* argv) {
    (void) this_val; (void) argc; (void) argv;
    return unavailable(ctx);
}

static JSValue js_setTimeout(JSContext* ctx, JSValue* this_val,
    int argc, JSValue* argv) {
    (void) this_val; (void) argc; (void) argv;
    return unavailable(ctx);
}

static JSValue js_clearTimeout(JSContext* ctx, JSValue* this_val,
    int argc, JSValue* argv) {
    (void) this_val; (void) argc; (void) argv;
    return unavailable(ctx);
}

// Micro QuickJS generates this table with code that -Wpedantic and -Wsign-conversion report.
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wpedantic"
#pragma GCC diagnostic ignored "-Wsign-conversion"
#include "mqjs_stdlib.h"
#pragma GCC diagnostic pop
