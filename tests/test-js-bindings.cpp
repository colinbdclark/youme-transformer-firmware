#include <cstring>
#include <unity.h>
#include "js-engine.h"
#include "js-log.h"
#include "js-midi.h"

JSEngine<65536> js;

void setUp(void) {
    jsLog_clear();
    js.init();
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

void test_JSMidi_noteOn(void) {
    JSValue msg = JSMidi::noteOn(js.ctx, 1, 60, 100);
    TEST_ASSERT_FALSE(JS_IsException(msg));
    JS_SetPropertyStr(js.ctx, JS_GetGlobalObject(js.ctx), "msg", msg);

    evalScript("globalThis.result = [msg.type, msg.channel, msg.note, msg.velocity].join(' ');");

    assertGlobalString("result", "noteOn 1 60 100");
}

void test_JSEngine_applyFn_passesArgumentsInOrder(void) {
    evalScript("function f(a, b, c) { globalThis.result = [a, b, c].join(','); }");
    JSValue args[] = {
        JS_NewInt32(js.ctx, 1), JS_NewInt32(js.ctx, 2), JS_NewInt32(js.ctx, 3)
    };

    js.applyFn("f", args);

    assertGlobalString("result", "1,2,3");
}

void test_JSEngine_applyFn_passesNoteMessage(void) {
    evalScript("function onMIDI(msg) { globalThis.result = [msg.type, msg.channel, msg.note, msg.velocity].join(' '); }");
    JSValue args[] = {JSMidi::noteOff(js.ctx, 2, 61, 0)};

    js.applyFn("onMIDI", args);

    assertGlobalString("result", "noteOff 2 61 0");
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

int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_JSMidi_noteOn);
    RUN_TEST(test_JSEngine_applyFn_passesArgumentsInOrder);
    RUN_TEST(test_JSEngine_applyFn_passesNoteMessage);
    RUN_TEST(test_JSEngine_applyFn_reportsExceptions);
    RUN_TEST(test_JSEngine_applyFn_ignoresMissingFunction);
    RUN_TEST(test_JSEngine_eval_reportsExceptions);

    return UNITY_END();
}
