// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#include <cstring> // memset
#include <unity.h>
#include "signaletic-midi-parser.h"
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
    mergerA = MidiMerger{{writeFirstFake}};
    mergerB = MidiMerger{{writeSecondFake}};
    inputA.init(MidiSource{1, {&mergerA}});
    inputB.init(MidiSource{2, {&mergerB}});
    initParser(&inputA.receiver);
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

    initParser(&inputB.receiver);
    FEED(0x80, 0x3C, 0x40);

    ASSERT_OUTPUT(0, 0x90, 0x3C, 0x40);
    ASSERT_OUTPUT(1, 0x80, 0x3C, 0x40);
}

void test_MidiInputSource_keepsConfiguredMessageCallback(void) {
    inputB.init(MidiSource{2, {&mergerB}, hear});

    initParser(&inputB.receiver);
    FEED(0x90, 0x3C, 0x40);

    ASSERT_OUTPUT(1, 0x90, 0x3C, 0x40);
    ASSERT_HEARD(0x90, 0x3C, 0x40);
}

int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_MidiInputSource_passesParsedMidiToConfiguredDestination);
    RUN_TEST(test_MidiInputSource_bindsEachReceiverToItsOwnSource);
    RUN_TEST(test_MidiInputSource_keepsConfiguredMessageCallback);

    return UNITY_END();
}
