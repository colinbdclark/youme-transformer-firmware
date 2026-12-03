// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#include <cstdint> // uint8_t, uint32_t, uint64_t
#include <cstdio> // snprintf
#include <cstring> // size_t, strlen, strstr
#include <unity.h>
#include "clock.h"
#include "js-engine.h"
#include "js-log.h"
#include "js-midi.h"
#include "js-stdlib.h"
#include "microtoner-script.h"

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

static void configure(uint32_t notesPerOctave, bool multitimbral) {
    char src[256];
    snprintf(src, sizeof(src), "configure({notesPerOctave: %u, "
        "pitchBendRange: 2, centralInputNote: 60, centralOutputNote: 60, "
        "multitimbral: %s});", (unsigned int) notesPerOctave,
        multitimbral ? "true" : "false");
    evalScript(src);
}

static void assertConfigureFails(const char* settings, const char* message) {
    char src[256];
    snprintf(src, sizeof(src), "configure(%s);", settings);
    jsLog_clear();
    JSValue result = js.eval(src, strlen(src));
    TEST_ASSERT_TRUE(JS_IsException(result));
    TEST_ASSERT_NOT_NULL_MESSAGE(strstr(jsLog_text(), message), jsLog_text());
}

static void receive(const char* input, const uint8_t* bytes, size_t size) {
    JSValue args[] = {
        JSMidi::messageEvent(js.ctx, bytes, size, 0, input)
    };

    JSValue result = js.applyFn("onMIDI", args);
    TEST_ASSERT_FALSE_MESSAGE(JS_IsException(result), jsLog_text());
}

static void clearSent(void) {
    evalScript("sent = [];");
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
    JSValue result = js.eval(MICROTONER_SCRIPT, sizeof(MICROTONER_SCRIPT) - 1,
        MICROTONER_SCRIPT_NAME);
    TEST_ASSERT_FALSE_MESSAGE(JS_IsException(result), jsLog_text());
}

void tearDown(void) {}

void test_microtoner_bendsAndRetunesNoteOnInMonotimbralMode(void) {
    configure(5, false);

    RECEIVE("usbHost", 0x90, 61, 64);

    assertSent("usbDevice 224,102,76; usbDevice 144,62,64");
}

void test_microtoner_roundsNotesBelowTheCentralNoteDown(void) {
    configure(24, false);

    RECEIVE("usbHost", 0x90, 59, 64);

    assertSent("usbDevice 224,0,80; usbDevice 144,59,64");
}

void test_microtoner_endsSoundingNoteBeforeNextNoteOnInMonotimbralMode(void) {
    configure(12, false);
    RECEIVE("usbHost", 0x90, 60, 64);
    clearSent();

    RECEIVE("usbHost", 0x90, 62, 64);

    assertSent("usbDevice 128,60,0; usbDevice 224,0,64; usbDevice 144,62,64");
}

void test_microtoner_retunesNoteOffOfSoundingKeyInMonotimbralMode(void) {
    configure(24, false);
    RECEIVE("usbHost", 0x90, 61, 64);
    clearSent();

    RECEIVE("usbHost", 0x80, 61, 64);

    assertSent("usbDevice 128,60,64");
}

void test_microtoner_ignoresNoteOffOfOtherKeysInMonotimbralMode(void) {
    configure(24, false);
    RECEIVE("usbHost", 0x90, 60, 64);
    RECEIVE("usbHost", 0x90, 61, 64);
    clearSent();

    RECEIVE("usbHost", 0x80, 60, 64);

    assertSent("");
}

void test_microtoner_doesNotEndReleasedNoteAgainInMonotimbralMode(void) {
    configure(12, false);
    RECEIVE("usbHost", 0x90, 60, 64);
    RECEIVE("usbHost", 0x80, 60, 64);
    clearSent();

    RECEIVE("usbHost", 0x90, 62, 64);

    assertSent("usbDevice 224,0,64; usbDevice 144,62,64");
}

void test_microtoner_treatsNoteOnWithoutVelocityAsNoteOff(void) {
    configure(12, false);
    RECEIVE("usbHost", 0x90, 60, 64);
    clearSent();

    RECEIVE("usbHost", 0x90, 60, 0);
    RECEIVE("usbHost", 0x90, 62, 64);

    assertSent("usbDevice 144,60,0; usbDevice 224,0,64; usbDevice 144,62,64");
}

void test_microtoner_ignoresMessagesOtherThanNotesAndPolyPressure(void) {
    configure(12, false);
    RECEIVE("usbHost", 0x90, 60, 64);
    clearSent();

    RECEIVE("usbHost", 0xB0, 60, 64);
    RECEIVE("usbHost", 0xC0, 60);
    RECEIVE("usbHost", 0xD0, 60);
    RECEIVE("usbHost", 0xE0, 60, 64);
    RECEIVE("usbHost", 0xF8);

    assertSent("");
}

void test_microtoner_ignoresKeysOutsideTheMIDINoteRange(void) {
    configure(1, false);

    RECEIVE("usbHost", 0x90, 54, 64);
    RECEIVE("usbHost", 0x90, 66, 64);
    RECEIVE("usbHost", 0x80, 66, 64);

    assertSent("");
}

void test_microtoner_tunesEveryChannelBeforeEachNoteOnInMultitimbralMode(void) {
    configure(10, true);

    RECEIVE("usbHost", 0x90, 61, 64);

    assertSent("usbDevice 225,51,70; usbDevice 226,102,76; "
        "usbDevice 227,26,83; usbDevice 228,77,89; usbDevice 229,0,64; "
        "usbDevice 230,0,64; usbDevice 231,0,64; usbDevice 232,0,64; "
        "usbDevice 233,0,64; usbDevice 234,0,64; usbDevice 235,0,64; "
        "usbDevice 236,0,64; usbDevice 237,0,64; usbDevice 238,0,64; "
        "usbDevice 239,0,64; usbDevice 145,61,64");
}

void test_microtoner_retunesNoteOffAndPolyPressureInMultitimbralMode(void) {
    configure(24, true);

    RECEIVE("usbHost", 0x80, 61, 64);
    RECEIVE("usbHost", 0xA0, 59, 32);

    assertSent("usbDevice 129,60,64; usbDevice 161,59,32");
}

void test_microtoner_retunesNotesFromEveryInput(void) {
    configure(24, true);

    RECEIVE("trs", 0x80, 61, 64);
    RECEIVE("usbDevice", 0x80, 61, 64);
    RECEIVE("usbHost", 0x80, 61, 64);

    assertSent("usbDevice 129,60,64; usbDevice 129,60,64; "
        "usbDevice 129,60,64");
}

void test_microtoner_rejectsMultitimbralTuningsThatNeedMoreThan16Channels(void) {
    assertConfigureFails("{notesPerOctave: 19, pitchBendRange: 2, "
        "centralInputNote: 60, centralOutputNote: 60, multitimbral: true}",
        "Multitimbral mode needs 19 channels for 19 notes per octave, "
        "but MIDI has 16.");
}

void test_microtoner_rejectsPitchBendRangesBelowOneSemitone(void) {
    assertConfigureFails("{notesPerOctave: 24, pitchBendRange: 0.5, "
        "centralInputNote: 60, centralOutputNote: 60, multitimbral: false}",
        "pitchBendRange must be at least 1 semitone.");
}

void test_microtoner_rejectsNotesPerOctaveThatAreNotPositiveIntegers(void) {
    assertConfigureFails("{notesPerOctave: 0, pitchBendRange: 2, "
        "centralInputNote: 60, centralOutputNote: 60, multitimbral: false}",
        "notesPerOctave must be a positive integer.");
    assertConfigureFails("{notesPerOctave: 5.5, pitchBendRange: 2, "
        "centralInputNote: 60, centralOutputNote: 60, multitimbral: false}",
        "notesPerOctave must be a positive integer.");
}

void test_microtoner_retunesToAnyNotesPerOctaveInMonotimbralMode(void) {
    configure(19, false);

    RECEIVE("usbHost", 0x90, 61, 64);

    assertSent("usbDevice 224,27,84; usbDevice 144,60,64");
}

void test_microtoner_retunesToFiveNotesPerOctaveByDefault(void) {
    RECEIVE("usbHost", 0x90, 61, 64);

    assertSent("usbDevice 224,102,76; usbDevice 144,62,64");
}

int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_microtoner_bendsAndRetunesNoteOnInMonotimbralMode);
    RUN_TEST(test_microtoner_roundsNotesBelowTheCentralNoteDown);
    RUN_TEST(test_microtoner_endsSoundingNoteBeforeNextNoteOnInMonotimbralMode);
    RUN_TEST(test_microtoner_retunesNoteOffOfSoundingKeyInMonotimbralMode);
    RUN_TEST(test_microtoner_ignoresNoteOffOfOtherKeysInMonotimbralMode);
    RUN_TEST(test_microtoner_doesNotEndReleasedNoteAgainInMonotimbralMode);
    RUN_TEST(test_microtoner_treatsNoteOnWithoutVelocityAsNoteOff);
    RUN_TEST(test_microtoner_ignoresMessagesOtherThanNotesAndPolyPressure);
    RUN_TEST(test_microtoner_ignoresKeysOutsideTheMIDINoteRange);
    RUN_TEST(test_microtoner_tunesEveryChannelBeforeEachNoteOnInMultitimbralMode);
    RUN_TEST(test_microtoner_retunesNoteOffAndPolyPressureInMultitimbralMode);
    RUN_TEST(test_microtoner_retunesNotesFromEveryInput);
    RUN_TEST(test_microtoner_rejectsMultitimbralTuningsThatNeedMoreThan16Channels);
    RUN_TEST(test_microtoner_rejectsPitchBendRangesBelowOneSemitone);
    RUN_TEST(test_microtoner_rejectsNotesPerOctaveThatAreNotPositiveIntegers);
    RUN_TEST(test_microtoner_retunesToAnyNotesPerOctaveInMonotimbralMode);
    RUN_TEST(test_microtoner_retunesToFiveNotesPerOctaveByDefault);

    return UNITY_END();
}
