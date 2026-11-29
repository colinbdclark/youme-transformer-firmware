#pragma once

#include "js-stdlib.h"

class JSMidi {
public:
    static JSValue note(JSContext* ctx,
        const char* type,
        uint8_t channel,
        uint8_t noteNum, uint8_t velocity) {
        JSGCRef objRef;
        JSValue* obj = JS_PushGCRef(ctx, &objRef);
        *obj = JS_NewObject(ctx);

        bool succeeded = !JS_IsException(*obj) &&
            setProperty(ctx, obj, "type", JS_NewString(ctx, type)) &&
            setProperty(ctx, obj, "channel", JS_NewInt32(ctx, channel)) &&
            setProperty(ctx, obj, "note", JS_NewInt32(ctx, noteNum)) &&
            setProperty(ctx, obj, "velocity", JS_NewInt32(ctx, velocity));

        JSValue result = JS_PopGCRef(ctx, &objRef);

        return succeeded ? result : JS_EXCEPTION;
    }

    static JSValue noteOn(JSContext* ctx,
        uint8_t channel,
        uint8_t noteNum,
        uint8_t velocity) {
        return note(ctx, "noteOn", channel, noteNum, velocity);
    }

    static JSValue noteOff(JSContext* ctx,
        uint8_t channel,
        uint8_t noteNum,
        uint8_t velocity) {
        return note(ctx, "noteOff", channel, noteNum, velocity);
    }

    // obj must point to a value registered with JS_PushGCRef because setting a property can move the object.
    static bool setProperty(JSContext* ctx, JSValue* obj, const char* key,
        JSValue value) {
        return !JS_IsException(value) &&
            !JS_IsException(JS_SetPropertyStr(ctx, *obj, key, value));
    }
};
