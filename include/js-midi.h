// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <stddef.h> // size_t
#include <stdint.h> // uint8_t, uint32_t
#include <optional> // optional, nullopt
#include "js-stdlib.h"
#include "js-values.h"
#include "midi-stream.h"

struct JSMidi {
    static constexpr size_t SEND_BATCH_SIZE = 32;

    static JSValue messageEvent(JSContext* ctx, const uint8_t* bytes,
        size_t size, double timeStamp, const char* input) {
        JSGCRef eventRef;
        JSValue* event = JS_PushGCRef(ctx, &eventRef);
        *event = JS_NewObject(ctx);

        bool succeeded = !JS_IsException(*event);
        if (succeeded) {
            succeeded = JSValues::setProperty(ctx, event, "data",
                JSValues::newUint8Array(ctx, bytes, size));
        }

        if (succeeded) {
            succeeded = JSValues::setProperty(ctx, event, "timeStamp",
                JS_NewFloat64(ctx, timeStamp));
        }

        if (succeeded) {
            succeeded = JSValues::setProperty(ctx, event, "input",
                JS_NewString(ctx, input));
        }

        JSValue result = JS_PopGCRef(ctx, &eventRef);

        return succeeded ? result : JS_EXCEPTION;
    }

    static JSValue send(JSContext* ctx, int argc, JSValue* argv,
        MidiStream stream) {
        if (argc < 1 || !JSValues::isArrayLike(ctx, argv[0])) {
            return JS_ThrowTypeError(ctx, "%s",
                "send() requires an array of bytes as its first argument");
        }

        uint32_t numElements = JSValues::arrayLength(ctx, argv[0]);
        if (!containsOnlyBytes(ctx, argv, numElements)) {
            return JS_ThrowTypeError(ctx, "%s",
                "send() only accepts 8-bit bytes");
        }

        writeBytes(ctx, argv, numElements, stream);

        return JS_UNDEFINED;
    }

    static bool containsOnlyBytes(JSContext* ctx, JSValue* argv,
        uint32_t numElements) {
        for (uint32_t i = 0; i < numElements; i++) {
            if (!readByte(ctx, argv, i)) {
                return false;
            }
        }

        return true;
    }

    static void writeBytes(JSContext* ctx, JSValue* argv, uint32_t numElements,
        MidiStream stream) {
        uint8_t bytes[SEND_BATCH_SIZE];
        size_t numBytes = 0;
        for (uint32_t i = 0; i < numElements; i++) {
            bytes[numBytes] = readByte(ctx, argv, i).value_or(0);
            numBytes++;
            if (numBytes == SEND_BATCH_SIZE || i == numElements - 1) {
                stream.write(bytes, numBytes);
                numBytes = 0;
            }
        }
    }

    static std::optional<uint8_t> readByte(JSContext* ctx, JSValue* argv,
        uint32_t index) {
        JSValue element = JS_GetPropertyUint32(ctx, argv[0], index);
        int value = 0;
        if (!JS_IsInt(element) || JS_ToInt32(ctx, &value, element) != 0 ||
            value < 0 || value > 255) {
            return std::nullopt;
        }

        return (uint8_t) value;
    }
};
