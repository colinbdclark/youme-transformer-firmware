// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#include <cstdint> // uint8_t
#include <cstring> // memset
#include <unity.h>
#include "fake-midi-output.h"
#include "midi-merger.h"
#include "midi-parser-support.h"
#include "midi-source.h"
#include "midi-input-source.h"

MidiMerger mergerA;
MidiMerger mergerB;
MidiInputSource inputA;
MidiInputSource inputB;

void setUp(void) {
    memset(fakes, 0, sizeof(fakes));
    memset(&heard, 0, sizeof(heard));
    mergerA = MidiMerger{{utils::bind<writeFirstFake>()}};
    mergerB = MidiMerger{{utils::bind<writeSecondFake>()}};
    inputA.init(MidiSource{1, {&mergerA}});
    inputB.init(MidiSource{2, {&mergerB}});
    input.init(inputA.receiver);
}

void tearDown(void) {}

void test_MidiInputSource_passesParsedMidiToConfiguredDestination(void) {
    FEED(0x90, 0x3C, 0x40, 0xF8);

    ASSERT_OUTPUT(0, 0x90, 0x3C, 0x40, 0xF8);
}

void test_MidiInputSource_bindsEachReceiverToItsOwnSource(void) {
    FEED(0x90, 0x3C, 0x40);

    ASSERT_OUTPUT(0, 0x90, 0x3C, 0x40);
    TEST_ASSERT_EQUAL_size_t(0, fakes[1].size);

    input.init(inputB.receiver);
    FEED(0x80, 0x3C, 0x40);

    ASSERT_OUTPUT(0, 0x90, 0x3C, 0x40);
    ASSERT_OUTPUT(1, 0x80, 0x3C, 0x40);
}

void test_MidiInputSource_keepsConfiguredMessageCallback(void) {
    inputB.init(MidiSource{2, {&mergerB}, utils::bind<hear>()});

    input.init(inputB.receiver);
    FEED(0x90, 0x3C, 0x40);

    ASSERT_OUTPUT(1, 0x90, 0x3C, 0x40);
    ASSERT_HEARD(0x90, 0x3C, 0x40);
}

void test_MidiInputSource_passesParsedSysexToItsSource(void) {
    FEED(0xF0, 0x01, 0x02, 0x03, 0x04, 0xF7);

    ASSERT_OUTPUT(0, 0xF0, 0x01, 0x02, 0x03, 0x04, 0xF7);
}

void test_MidiInputSource_hasRoomToParseOnlyWhenItsSourceHasRoom(void) {
    TEST_ASSERT_TRUE(input.hasRoomToParse(4));

    const uint8_t chunk[] = {0xF0, 0x01};
    const uint8_t message[] = {0x90, 0x3C, 0x40};
    mergerA.writeSysexChunk(9, chunk, sizeof(chunk));
    while (inputA.source.hasRoomToParse(4, SYSEX_CHUNK_SIZE)) {
        mergerA.writeMessage(8, message, sizeof(message));
    }

    TEST_ASSERT_FALSE(input.hasRoomToParse(4));
}

int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_MidiInputSource_passesParsedMidiToConfiguredDestination);
    RUN_TEST(test_MidiInputSource_bindsEachReceiverToItsOwnSource);
    RUN_TEST(test_MidiInputSource_keepsConfiguredMessageCallback);
    RUN_TEST(test_MidiInputSource_passesParsedSysexToItsSource);
    RUN_TEST(test_MidiInputSource_hasRoomToParseOnlyWhenItsSourceHasRoom);

    return UNITY_END();
}
