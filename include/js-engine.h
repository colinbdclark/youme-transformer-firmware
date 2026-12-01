// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <stddef.h> // size_t
#include <stdint.h> // uint8_t, uint32_t
#include "js-stdlib.h"

template <size_t heapSize>
struct JSEngine {
    JSContext* ctx;
    uint8_t heap[heapSize];

    void init() {
        ctx = JS_NewContext(heap,
            heapSize, &js_stdlib);
        JS_SetLogFunc(ctx, js_log_func);
    }

    JSValue eval(const char* src,
        size_t size,
        const char* fileName = "unknown",
        int flags = 0) {
        return reportIfException(JS_Eval(ctx, src, size, fileName, flags));
    }

    // All arguments must have been created since the engine last allocated because objects move when it allocates.
    // TODO: Decide whether calling a missing function should be reported.
    template <size_t numArgs>
    JSValue applyFn(const char* fnName, JSValue (&args)[numArgs],
        JSValue thiz = JS_NULL) {
        for (size_t i = 0; i < numArgs; i++) {
            if (JS_IsException(args[i])) {
                return reportIfException(args[i]);
            }
        }

        JSGCRef refs[numArgs + 2];
        for (size_t i = 0; i < numArgs; i++) {
            *JS_PushGCRef(ctx, &refs[i]) = args[i];
        }
        *JS_PushGCRef(ctx, &refs[numArgs]) = thiz;
        JSValue* func = JS_PushGCRef(ctx, &refs[numArgs + 1]);
        *func = JS_GetPropertyStr(ctx, JS_GetGlobalObject(ctx), fnName);

        JSValue result = JS_UNDEFINED;
        if (JS_IsException(*func)) {
            result = JS_EXCEPTION;
        } else if (JS_IsFunction(ctx, *func)) {
            result = call(refs, numArgs, &refs[numArgs], &refs[numArgs + 1]);
        }

        for (size_t i = numArgs + 2; i > 0; i--) {
            JS_PopGCRef(ctx, &refs[i - 1]);
        }

        return reportIfException(result);
    }

    // All refs must be registered with JS_PushGCRef.
    JSValue call(JSGCRef* args, size_t numArgs, JSGCRef* thiz, JSGCRef* func) {
        if (JS_StackCheck(ctx, (uint32_t) (numArgs + 2))) {
            return JS_EXCEPTION;
        }

        for (size_t i = numArgs; i > 0; i--) {
            JS_PushArg(ctx, args[i - 1].val);
        }
        JS_PushArg(ctx, func->val);
        JS_PushArg(ctx, thiz->val);

        return JS_Call(ctx, (int) numArgs);
    }

    JSValue reportIfException(JSValue result) {
        if (JS_IsException(result)) {
            JS_PrintValueF(ctx, JS_GetException(ctx), JS_DUMP_LONG);
            js_log_func(nullptr, "\n", 1);
        }

        return result;
    }
};
