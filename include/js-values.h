// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstddef> // size_t
#include <cstdint> // uint8_t, int32_t, uint32_t
#include "js-stdlib.h"

struct JSValues {
    static JSValue newUint8Array(JSContext* ctx, const uint8_t* bytes,
        size_t size) {
        JSGCRef arrayRef;
        JSValue* array = JS_PushGCRef(ctx, &arrayRef);
        *array = construct(ctx, "Uint8Array",
            JS_NewInt32(ctx, (int32_t) size));

        bool succeeded = !JS_IsException(*array);
        if (succeeded) {
            succeeded = setElements(ctx, array, bytes, size);
        }

        JSValue result = JS_PopGCRef(ctx, &arrayRef);

        return succeeded ? result : JS_EXCEPTION;
    }

    // array must point to a value registered with JS_PushGCRef because setting an element can move the array.
    static bool setElements(JSContext* ctx, JSValue* array,
        const uint8_t* bytes, size_t size) {
        for (size_t i = 0; i < size; i++) {
            JSValue status = JS_SetPropertyUint32(ctx, *array, (uint32_t) i,
                JS_NewInt32(ctx, bytes[i]));
            if (JS_IsException(status)) {
                return false;
            }
        }

        return true;
    }

    // arg must be an integer because objects move when the engine allocates.
    static JSValue construct(JSContext* ctx, const char* className,
        JSValue arg) {
        JSGCRef constructorRef;
        JSValue* constructor = JS_PushGCRef(ctx, &constructorRef);
        *constructor = JS_GetPropertyStr(ctx, JS_GetGlobalObject(ctx),
            className);

        JSValue result = JS_EXCEPTION;
        if (!JS_IsException(*constructor) && !JS_StackCheck(ctx, 3)) {
            JS_PushArg(ctx, arg);
            JS_PushArg(ctx, *constructor);
            JS_PushArg(ctx, JS_NULL);
            result = JS_Call(ctx, FRAME_CF_CTOR | 1);
        }

        JS_PopGCRef(ctx, &constructorRef);

        return result;
    }

    // obj must point to a value registered with JS_PushGCRef because setting a property can move the object.
    static bool setProperty(JSContext* ctx, JSValue* obj, const char* key,
        JSValue value) {
        if (JS_IsException(value)) {
            return false;
        }

        JSValue status = JS_SetPropertyStr(ctx, *obj, key, value);

        return !JS_IsException(status);
    }

    static uint32_t arrayLength(JSContext* ctx, JSValue array) {
        int length = 0;
        JS_ToInt32(ctx, &length, JS_GetPropertyStr(ctx, array, "length"));
        return length > 0 ? (uint32_t) length : 0;
    }

    static bool isArrayLike(JSContext* ctx, JSValue value) {
        int classID = JS_GetClassID(ctx, value);
        return classID == JS_CLASS_ARRAY ||
            (classID >= JS_CLASS_UINT8C_ARRAY &&
                classID <= JS_CLASS_FLOAT64_ARRAY);
    }
};
