// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <stddef.h> // size_t
#include <stdint.h> // uint8_t, uint32_t, uint64_t
#include <optional> // optional, nullopt
#include "clock.h"
#include "js-stdlib.h"
#include "script-console.h"
#include "script-outputs.h"

struct ScriptEnvironment {
    Clock clock;
    // Microseconds since the board started.
    std::optional<uint64_t> deadline;
    ScriptOutputs outputs;
    ScriptConsole console;
};

template <size_t heapSize>
struct JSEngine {
    // Microseconds.
    static constexpr uint64_t LOAD_TIME_LIMIT = 1000000;
    // Microseconds.
    static constexpr uint64_t CALL_TIME_LIMIT = 50000;

    ScriptEnvironment environment;
    JSContext* ctx;
    uint8_t heap[heapSize];

    void init(Clock clock, ScriptOutputs outputs = {},
        ScriptConsole console = {}) {
        environment = ScriptEnvironment{clock, std::nullopt, outputs, console};
        startContext();
    }

    void startContext() {
        ctx = JS_NewContext(heap,
            heapSize, &js_stdlib);
        JS_SetContextOpaque(ctx, &environment);
        JS_SetLogFunc(ctx, js_log_func);
        JS_SetInterruptHandler(ctx, isPastDeadline);
        reportIfException(js_init_context(ctx));
    }

    JSValue run(const char* src, size_t size, const char* fileName) {
        JS_FreeContext(ctx);
        startContext();

        return eval(src, size, fileName);
    }

    static int isPastDeadline(JSContext* ctx, void* opaque) {
        (void) ctx;
        const ScriptEnvironment* environment =
            static_cast<const ScriptEnvironment*>(opaque);
        return environment->deadline &&
            environment->clock.now() > *environment->deadline;
    }

    JSValue eval(const char* src,
        size_t size,
        const char* fileName = "unknown",
        int flags = 0) {
        environment.deadline = environment.clock.now() + LOAD_TIME_LIMIT;
        JSValue result = JS_Eval(ctx, src, size, fileName, flags);
        environment.deadline = std::nullopt;
        return reportIfException(result);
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
            environment.deadline = environment.clock.now() + CALL_TIME_LIMIT;
            result = call(refs, numArgs, &refs[numArgs], &refs[numArgs + 1]);
            environment.deadline = std::nullopt;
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
            js_log_func(JS_GetContextOpaque(ctx), "\n", 1);
        }

        return result;
    }
};
