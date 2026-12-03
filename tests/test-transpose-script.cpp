// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#include <cstdint> // uint8_t, uint64_t
#include <cstring> // size_t, strlen
#include <unity.h>
#include "clock.h"
#include "js-engine.h"
#include "js-log.h"
#include "js-midi.h"
#include "js-stdlib.h"
#include "transpose-script.h"

#define RECEIVE(input, ...) do { \
    const uint8_t bytes[] = {__VA_ARGS__}; \
    receive(input, bytes, sizeof(bytes)); \
} while (0)

JSEngine<65536> js;

static uint64_t readStoppedClock(void) {
    return 0;
}

static void evalScript(const char* src) {
    JSValue result = js.eval(src, strlen(src));
    TEST_ASSERT_FALSE_MESSAGE(JS_IsException(result), jsLog_text());
}

static void receive(const char* input, const uint8_t* bytes, size_t size) {
    JSValue args[] = {
        JSMidi::messageEvent(js.ctx, bytes, size, 0, input)
    };

    JSValue result = js.applyFn("onMIDI", args);
    TEST_ASSERT_FALSE_MESSAGE(JS_IsException(result), jsLog_text());
}

static void assertSent(const char* expected) {
    evalScript("globalThis.result = sent.join('; ');");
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
    evalScript("var sent = [];"
        "function fakeOutput(name) { return { send: function (data) {"
        "var bytes = []; for (var i = 0; i < data.length; i++) {"
        "bytes.push(data[i]); } sent.push(name + ' ' + bytes.join(','));"
        "} }; }"
        "var midiOutputs = { trs: fakeOutput('trs'),"
        "usbDevice: fakeOutput('usbDevice'), usbHost: fakeOutput('usbHost') };");
    JSValue result = js.eval(TRANSPOSE_SCRIPT, sizeof(TRANSPOSE_SCRIPT) - 1,
        TRANSPOSE_SCRIPT_NAME);
    TEST_ASSERT_FALSE_MESSAGE(JS_IsException(result), jsLog_text());
}

void tearDown(void) {}

void test_transposeScript_transposesNoteOnUpAnOctave(void) {
    RECEIVE("usbDevice", 0x93, 60, 64);

    assertSent("usbDevice 147,72,64");
}

void test_transposeScript_transposesNoteOffAndPolyPressure(void) {
    RECEIVE("usbDevice", 0x80, 60, 0);
    RECEIVE("usbDevice", 0xA0, 60, 30);

    assertSent("usbDevice 128,72,0; usbDevice 160,72,30");
}

void test_transposeScript_passesOtherMessagesUnchanged(void) {
    RECEIVE("usbDevice", 0xB0, 60, 64);
    RECEIVE("usbDevice", 0xC0, 5);
    RECEIVE("usbDevice", 0xE0, 0, 64);
    RECEIVE("usbDevice", 0xF8);

    assertSent("usbDevice 176,60,64; usbDevice 192,5; usbDevice 224,0,64; "
        "usbDevice 248");
}

void test_transposeScript_sendsEachMessageBackToItsInput(void) {
    RECEIVE("trs", 0x90, 60, 64);
    RECEIVE("usbHost", 0xB0, 1, 2);

    assertSent("trs 144,72,64; usbHost 176,1,2");
}

void test_transposeScript_ignoresNotesTransposedOutOfRange(void) {
    RECEIVE("usbDevice", 0x90, 120, 64);
    RECEIVE("usbDevice", 0x80, 120, 0);

    assertSent("");
}

int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_transposeScript_transposesNoteOnUpAnOctave);
    RUN_TEST(test_transposeScript_transposesNoteOffAndPolyPressure);
    RUN_TEST(test_transposeScript_passesOtherMessagesUnchanged);
    RUN_TEST(test_transposeScript_sendsEachMessageBackToItsInput);
    RUN_TEST(test_transposeScript_ignoresNotesTransposedOutOfRange);

    return UNITY_END();
}
