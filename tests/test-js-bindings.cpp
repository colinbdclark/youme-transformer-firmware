// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#include <cstdint> // uint8_t, uint64_t
#include <cstring> // size_t, strlen, memcpy, strstr
#include <unity.h>
#include "clock.h"
#include "js-engine.h"
#include "js-log.h"
#include "js-midi.h"
#include "js-stdlib.h"
#include "midi-stream.h"
#include "script-console.h"
#include "script-outputs.h"

JSEngine<65536> js;
uint8_t sent[64];
size_t numSent;
uint8_t sentToUSBHost[8];
size_t numSentToUSBHost;
char consoleText[128];
size_t consoleLength;
// Microseconds.
uint64_t fakeTime;

static uint64_t readFakeClock(void) {
    fakeTime += 1000;
    return fakeTime;
}

void setUp(void) {
    numSent = 0;
    numSentToUSBHost = 0;
    consoleText[0] = '\0';
    consoleLength = 0;
    fakeTime = 0;
    jsLog_clear();
    js.init(Clock{utils::bind<readFakeClock>()});
}

void tearDown(void) {}

static void evalScript(const char* src) {
    JSValue result = js.eval(src, strlen(src));
    TEST_ASSERT_FALSE_MESSAGE(JS_IsException(result), jsLog_text());
}

static void assertGlobalString(const char* name, const char* expected) {
    JSValue value = JS_GetPropertyStr(js.ctx, JS_GetGlobalObject(js.ctx), name);
    JSCStringBuf buf;
    const char* actual = JS_ToCString(js.ctx, value, &buf);
    TEST_ASSERT_NOT_NULL(actual);
    TEST_ASSERT_EQUAL_STRING(expected, actual);
}

static void recordSent(const uint8_t* bytes, size_t size) {
    TEST_ASSERT_LESS_OR_EQUAL_size_t(sizeof(sent), numSent + size);

    memcpy(sent + numSent, bytes, size);
    numSent += size;
}

static JSValue sendValueOf(const char* src) {
    JSGCRef dataRef;
    JSValue* data = JS_PushGCRef(js.ctx, &dataRef);
    *data = js.eval(src, strlen(src), "test", JS_EVAL_RETVAL);
    TEST_ASSERT_FALSE_MESSAGE(JS_IsException(*data), jsLog_text());

    JSValue result = JSMidi::send(js.ctx, 1, data, MidiStream{utils::bind<recordSent>()});

    JS_PopGCRef(js.ctx, &dataRef);

    return result;
}

void test_JSMidi_sendWritesArrayBytes(void) {
    JSValue result = sendValueOf("[0x90, 60, 100]");

    TEST_ASSERT_FALSE(JS_IsException(result));
    const uint8_t expected[] = {0x90, 0x3C, 0x64};
    TEST_ASSERT_EQUAL_size_t(sizeof(expected), numSent);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, sent, sizeof(expected));
}

void test_JSMidi_sendWritesTypedArrayBytes(void) {
    JSValue result = sendValueOf("new Uint8Array([0xC0, 5])");

    TEST_ASSERT_FALSE(JS_IsException(result));
    const uint8_t expected[] = {0xC0, 0x05};
    TEST_ASSERT_EQUAL_size_t(sizeof(expected), numSent);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, sent, sizeof(expected));
}

void test_JSMidi_sendWritesArrayLongerThanOneBatch(void) {
    JSValue result = sendValueOf("(function () { var bytes = []; "
        "for (var i = 0; i < 40; i++) { bytes.push(i); } return bytes; })()");

    TEST_ASSERT_FALSE(JS_IsException(result));
    uint8_t expected[40];
    for (size_t i = 0; i < sizeof(expected); i++) {
        expected[i] = (uint8_t) i;
    }
    TEST_ASSERT_EQUAL_size_t(sizeof(expected), numSent);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, sent, sizeof(expected));
}

void test_JSMidi_sendRejectsInvalidByte(void) {
    JSValue result = sendValueOf("[0x90, 60, 300]");

    TEST_ASSERT_TRUE(JS_IsException(result));
    TEST_ASSERT_EQUAL_size_t(0, numSent);
}

void test_JSMidi_sendRejectsValueThatIsNotAnArray(void) {
    JSValue result = sendValueOf("144");

    TEST_ASSERT_TRUE(JS_IsException(result));
    TEST_ASSERT_EQUAL_size_t(0, numSent);
}

void test_JSMidi_messageEventContainsDataAndTimeStamp(void) {
    const uint8_t bytes[] = {0x90, 0x3C, 0x00};
    JSValue event = JSMidi::messageEvent(js.ctx, bytes, sizeof(bytes), 12.5,
        "trs");
    TEST_ASSERT_FALSE(JS_IsException(event));
    JS_SetPropertyStr(js.ctx, JS_GetGlobalObject(js.ctx), "event", event);

    evalScript("globalThis.result = [event.data instanceof Uint8Array, "
        "event.data.length, event.data[0], event.data[1], event.data[2], "
        "event.timeStamp].join(' ');");

    assertGlobalString("result", "true 3 144 60 0 12.5");
}

void test_JSMidi_messageEventContainsInput(void) {
    const uint8_t bytes[] = {0xF8};
    JSValue event = JSMidi::messageEvent(js.ctx, bytes, sizeof(bytes), 0,
        "usbHost");
    TEST_ASSERT_FALSE(JS_IsException(event));
    JS_SetPropertyStr(js.ctx, JS_GetGlobalObject(js.ctx), "event", event);

    evalScript("globalThis.result = event.input;");

    assertGlobalString("result", "usbHost");
}

void test_JSEngine_applyFn_passesArgumentsInOrder(void) {
    evalScript("function f(a, b, c) { globalThis.result = [a, b, c].join(','); }");
    JSValue args[] = {
        JS_NewInt32(js.ctx, 1), JS_NewInt32(js.ctx, 2), JS_NewInt32(js.ctx, 3)
    };

    js.applyFn("f", args);

    assertGlobalString("result", "1,2,3");
}

void test_JSEngine_applyFn_passesMessageEvent(void) {
    evalScript("function onMIDI(event) { globalThis.result = "
        "[event.data.length, event.data[0], event.data[1]].join(' '); }");
    const uint8_t bytes[] = {0xC2, 0x05};
    JSValue args[] = {
        JSMidi::messageEvent(js.ctx, bytes, sizeof(bytes), 0, "trs")
    };

    js.applyFn("onMIDI", args);

    assertGlobalString("result", "2 194 5");
}

void test_JSEngine_applyFn_reportsExceptions(void) {
    evalScript("function f(a) { throw new Error('boom ' + a); }");
    JSValue args[] = {JS_NewInt32(js.ctx, 7)};

    JSValue result = js.applyFn("f", args);

    TEST_ASSERT_TRUE(JS_IsException(result));
    TEST_ASSERT_NOT_NULL(strstr(jsLog_text(), "boom 7"));
}

void test_JSEngine_applyFn_ignoresMissingFunction(void) {
    JSValue args[] = {JS_NewInt32(js.ctx, 1)};

    JSValue result = js.applyFn("missing", args);

    TEST_ASSERT_TRUE(JS_IsUndefined(result));
    TEST_ASSERT_EQUAL_STRING("", jsLog_text());
}

void test_JSEngine_eval_reportsExceptions(void) {
    const char* src = "function (";

    JSValue result = js.eval(src, strlen(src));

    TEST_ASSERT_TRUE(JS_IsException(result));
    TEST_ASSERT_NOT_EQUAL(0, strlen(jsLog_text()));
}

void test_JSEngine_eval_reportsLineAndColumnOfSyntaxError(void) {
    const char* src = "var a = 1;\nvar b = ;";

    JSValue result = js.eval(src, strlen(src), "script.js");

    TEST_ASSERT_TRUE(JS_IsException(result));
    TEST_ASSERT_NOT_NULL_MESSAGE(strstr(jsLog_text(), "script.js:2:9"),
        jsLog_text());
}

void test_JSEngine_eval_interruptsLoadingAfterOneSecond(void) {
    const char* src = "for (;;) {}";
    uint64_t start = fakeTime;

    JSValue result = js.eval(src, strlen(src));

    TEST_ASSERT_TRUE(JS_IsException(result));
    TEST_ASSERT_NOT_NULL(strstr(jsLog_text(), "interrupted"));
    TEST_ASSERT_UINT64_WITHIN(3000, 1000000, fakeTime - start);
}

void test_JSEngine_applyFn_interruptsCallAfterFiftyMilliseconds(void) {
    evalScript("function f() { try { for (;;) {} } "
        "catch (e) { globalThis.caught = true; } }");
    JSValue args[] = {JS_NewInt32(js.ctx, 0)};
    uint64_t start = fakeTime;

    JSValue result = js.applyFn("f", args);

    TEST_ASSERT_TRUE(JS_IsException(result));
    TEST_ASSERT_NOT_NULL(strstr(jsLog_text(), "interrupted"));
    TEST_ASSERT_UINT64_WITHIN(3000, 50000, fakeTime - start);
    evalScript("globalThis.result = String(globalThis.caught);");
    assertGlobalString("result", "undefined");
}

void test_JSEngine_applyFn_callsFunctionsAfterInterruption(void) {
    evalScript("function loop() { for (;;) {} } "
        "function f(a) { globalThis.result = 'called ' + a; }");
    JSValue loopArgs[] = {JS_NewInt32(js.ctx, 0)};
    js.applyFn("loop", loopArgs);
    JSValue args[] = {JS_NewInt32(js.ctx, 2)};

    JSValue result = js.applyFn("f", args);

    TEST_ASSERT_FALSE(JS_IsException(result));
    assertGlobalString("result", "called 2");
}

void test_JSEngine_run_startsScriptInNewContext(void) {
    evalScript("var previous = 1;");
    const char* src = "var result = typeof previous;";

    JSValue result = js.run(src, strlen(src), "script.js");

    TEST_ASSERT_FALSE_MESSAGE(JS_IsException(result), jsLog_text());
    assertGlobalString("result", "undefined");
}

void test_JSEngine_eval_createsDates(void) {
    evalScript("var result = new Date(1234).valueOf() + ' ' + "
        "(new Date() - 0);");

    assertGlobalString("result", "1234 0");
}

static void recordSentToUSBHost(const uint8_t* bytes, size_t size) {
    memcpy(sentToUSBHost + numSentToUSBHost, bytes, size);
    numSentToUSBHost += size;
}

static void recordConsoleText(const char* text, size_t size) {
    size_t space = sizeof(consoleText) - 1 - consoleLength;
    size_t length = size < space ? size : space;
    memcpy(consoleText + consoleLength, text, length);
    consoleLength += length;
    consoleText[consoleLength] = '\0';
}

void test_jsSendMIDI_writesToTheEnginesStreamForEachOutput(void) {
    js.init(Clock{utils::bind<readFakeClock>()},
        ScriptOutputs{MidiStream{}, MidiStream{utils::bind<recordSent>()},
            MidiStream{utils::bind<recordSentToUSBHost>()}});
    JSGCRef dataRef;
    JSValue* data = JS_PushGCRef(js.ctx, &dataRef);

    *data = js.eval("[0x90, 60, 100]", 15, "test", JS_EVAL_RETVAL);
    JSValue toUSBDevice = js_sendMIDI(js.ctx, JS_MIDI_OUTPUT_USB_DEVICE, 1,
        data);
    *data = js.eval("[0xF8]", 6, "test", JS_EVAL_RETVAL);
    JSValue toUSBHost = js_sendMIDI(js.ctx, JS_MIDI_OUTPUT_USB_HOST, 1, data);
    JS_PopGCRef(js.ctx, &dataRef);

    TEST_ASSERT_FALSE(JS_IsException(toUSBDevice));
    TEST_ASSERT_FALSE(JS_IsException(toUSBHost));
    const uint8_t expectedForUSBDevice[] = {0x90, 60, 100};
    TEST_ASSERT_EQUAL_size_t(sizeof(expectedForUSBDevice), numSent);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expectedForUSBDevice, sent, numSent);
    TEST_ASSERT_EQUAL_size_t(1, numSentToUSBHost);
    TEST_ASSERT_EQUAL_HEX8(0xF8, sentToUSBHost[0]);
}

void test_jsWriteConsole_writesToTheEnginesConsole(void) {
    js.init(Clock{utils::bind<readFakeClock>()}, ScriptOutputs{},
        ScriptConsole{utils::bind<recordConsoleText>()});

    js_write_console(JS_GetContextOpaque(js.ctx), "text", 4);

    TEST_ASSERT_EQUAL_STRING("text", consoleText);
}

void test_JSEngine_eval_reportsExceptionsOnTheConsole(void) {
    js.init(Clock{utils::bind<readFakeClock>()}, ScriptOutputs{},
        ScriptConsole{utils::bind<recordConsoleText>()});
    const char* src = "var b = ;";

    JSValue result = js.eval(src, strlen(src), "script.js");

    TEST_ASSERT_TRUE(JS_IsException(result));
    TEST_ASSERT_EQUAL_STRING(jsLog_text(), consoleText);
    TEST_ASSERT_EQUAL_CHAR('\n', consoleText[consoleLength - 1]);
}

int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_JSMidi_messageEventContainsDataAndTimeStamp);
    RUN_TEST(test_JSMidi_messageEventContainsInput);
    RUN_TEST(test_JSMidi_sendWritesArrayBytes);
    RUN_TEST(test_JSMidi_sendWritesTypedArrayBytes);
    RUN_TEST(test_JSMidi_sendWritesArrayLongerThanOneBatch);
    RUN_TEST(test_JSMidi_sendRejectsInvalidByte);
    RUN_TEST(test_JSMidi_sendRejectsValueThatIsNotAnArray);
    RUN_TEST(test_JSEngine_applyFn_passesArgumentsInOrder);
    RUN_TEST(test_JSEngine_applyFn_passesMessageEvent);
    RUN_TEST(test_JSEngine_applyFn_reportsExceptions);
    RUN_TEST(test_JSEngine_applyFn_ignoresMissingFunction);
    RUN_TEST(test_JSEngine_eval_reportsExceptions);
    RUN_TEST(test_JSEngine_eval_reportsLineAndColumnOfSyntaxError);
    RUN_TEST(test_JSEngine_eval_interruptsLoadingAfterOneSecond);
    RUN_TEST(test_JSEngine_applyFn_interruptsCallAfterFiftyMilliseconds);
    RUN_TEST(test_JSEngine_applyFn_callsFunctionsAfterInterruption);
    RUN_TEST(test_JSEngine_run_startsScriptInNewContext);
    RUN_TEST(test_JSEngine_eval_createsDates);
    RUN_TEST(test_jsSendMIDI_writesToTheEnginesStreamForEachOutput);
    RUN_TEST(test_jsWriteConsole_writesToTheEnginesConsole);
    RUN_TEST(test_JSEngine_eval_reportsExceptionsOnTheConsole);

    return UNITY_END();
}
