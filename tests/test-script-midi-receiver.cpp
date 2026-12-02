// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#include <cstdint> // uint8_t
#include <cstring> // size_t, memset
#include <unity.h>
#include "fake-midi-output.h"
#include "midi-input.h"
#include "midi-merger.h"
#include "midi-parser-support.h"
#include "midi-source.h"
#include "script-midi-receiver.h"
#include "script.h"

MidiMerger outputs[2];
ScriptMidiReceiver receiver;
const char* heardInput;

void hearFromInput(const char* inputName, const uint8_t* message,
    size_t size) {
    heardInput = inputName;
    hear(message, size);
}

void setUp(void) {
    memset(fakes, 0, sizeof(fakes));
    memset(&heard, 0, sizeof(heard));
    heardInput = nullptr;
    outputs[0] = MidiMerger{{writeFirstFake}};
    outputs[1] = MidiMerger{{writeSecondFake}};
    receiver.init("trs", {&outputs[0], &outputs[1], nullptr},
        Script{hearFromInput});
    initParser(&receiver);
}

void tearDown(void) {}

void test_ScriptMidiReceiver_passesEachMessageWithItsInputToCallback(void) {
    FEED(0x90, 0x3C, 0x40, 0xF8);

    ASSERT_HEARD(0x90, 0x3C, 0x40, 0xF8);
    TEST_ASSERT_EQUAL_STRING("trs", heardInput);
}

void test_ScriptMidiReceiver_doesNotPassSysex(void) {
    FEED(0xF0, 0x01, 0x02, 0x03, 0x04, 0x05, 0xF7);

    TEST_ASSERT_EQUAL_size_t(0, heard.size);
    TEST_ASSERT_NULL(heardInput);
}

void test_ScriptMidiReceiver_doesNotWriteToOutputs(void) {
    FEED(0x90, 0x3C, 0x40, 0xF8, 0xF0, 0x01, 0xF7);

    TEST_ASSERT_EQUAL_size_t(0, fakes[0].size);
    TEST_ASSERT_EQUAL_size_t(0, fakes[1].size);
}

void test_ScriptMidiReceiver_waitsWhileAnOutputIsFull(void) {
    MidiInput<SYSEX_CHUNK_SIZE> midiInput;
    midiInput.init(receiver);
    TEST_ASSERT_TRUE(midiInput.hasRoomToParse(4));

    const uint8_t chunk[] = {0xF0, 0x01};
    const uint8_t message[] = {0x90, 0x3C, 0x40};
    size_t queueSpace =
        MidiSource::queueSpaceNeededToParse(4, SYSEX_CHUNK_SIZE);
    outputs[1].writeSysexChunk(9, chunk, sizeof(chunk));
    while (outputs[1].hasRoom(queueSpace, 4)) {
        outputs[1].writeMessage(8, message, sizeof(message));
    }

    TEST_ASSERT_FALSE(midiInput.hasRoomToParse(4));
}

int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_ScriptMidiReceiver_passesEachMessageWithItsInputToCallback);
    RUN_TEST(test_ScriptMidiReceiver_doesNotPassSysex);
    RUN_TEST(test_ScriptMidiReceiver_doesNotWriteToOutputs);
    RUN_TEST(test_ScriptMidiReceiver_waitsWhileAnOutputIsFull);

    return UNITY_END();
}
