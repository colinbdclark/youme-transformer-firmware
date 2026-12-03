// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#include <cstdint> // uint8_t, uint64_t
#include <cstring> // strlen
#include <unity.h>
#include "built-in-script.h"
#include "clock.h"
#include "js-engine.h"
#include "js-log.h"
#include "js-midi.h"
#include "js-stdlib.h"

JSEngine<65536> js;

static uint64_t readStoppedClock(void) {
    return 0;
}

static void evalScript(const char* src, size_t size) {
    JSValue result = js.eval(src, size);
    TEST_ASSERT_FALSE_MESSAGE(JS_IsException(result), jsLog_text());
}

static void receive(const char* input) {
    const uint8_t bytes[] = {0x90, 0x3C, 0x40};
    JSValue args[] = {
        JSMidi::messageEvent(js.ctx, bytes, sizeof(bytes), 0, input)
    };

    JSValue result = js.applyFn("onMIDI", args);
    TEST_ASSERT_FALSE_MESSAGE(JS_IsException(result), jsLog_text());
}

static void assertSent(const char* expected) {
    const char* src = "globalThis.result = sent.join('; ');";
    evalScript(src, strlen(src));
    JSValue value = JS_GetPropertyStr(js.ctx, JS_GetGlobalObject(js.ctx),
        "result");
    JSCStringBuf buf;
    const char* actual = JS_ToCString(js.ctx, value, &buf);
    TEST_ASSERT_NOT_NULL(actual);
    TEST_ASSERT_EQUAL_STRING(expected, actual);
}

void setUp(void) {
    jsLog_clear();
    js.init(Clock{utils::bind<readStoppedClock>()});
    const char* fakeOutputs = "var sent = [];"
        "function fakeOutput(name) { return { send: function (data) {"
        "var bytes = []; for (var i = 0; i < data.length; i++) {"
        "bytes.push(data[i]); } sent.push(name + ' ' + bytes.join(','));"
        "} }; }"
        "var midiOutputs = { trs: fakeOutput('trs'),"
        "usbDevice: fakeOutput('usbDevice'), usbHost: fakeOutput('usbHost') };";
    evalScript(fakeOutputs, strlen(fakeOutputs));
    evalScript(BUILT_IN_SCRIPT, sizeof(BUILT_IN_SCRIPT) - 1);
}

void tearDown(void) {}

void test_builtInScript_isNamedForItsFile(void) {
    TEST_ASSERT_EQUAL_STRING("forward.js", BUILT_IN_SCRIPT_NAME);
}

void test_builtInScript_forwardsTRSInputToEveryOutput(void) {
    receive("trs");

    assertSent("trs 144,60,64; usbDevice 144,60,64; usbHost 144,60,64");
}

void test_builtInScript_forwardsUSBDeviceInputToTRSAndUSBHost(void) {
    receive("usbDevice");

    assertSent("trs 144,60,64; usbHost 144,60,64");
}

void test_builtInScript_forwardsUSBHostInputToTRSAndUSBDevice(void) {
    receive("usbHost");

    assertSent("trs 144,60,64; usbDevice 144,60,64");
}

int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_builtInScript_isNamedForItsFile);
    RUN_TEST(test_builtInScript_forwardsTRSInputToEveryOutput);
    RUN_TEST(test_builtInScript_forwardsUSBDeviceInputToTRSAndUSBHost);
    RUN_TEST(test_builtInScript_forwardsUSBHostInputToTRSAndUSBDevice);

    return UNITY_END();
}
