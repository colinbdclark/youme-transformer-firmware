// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#include <cstdint> // uint8_t
#include <cstring> // memset
#include <unity.h>
#include "signaletic-midi-parser.h"
#include "fake-midi-output.h"
#include "midi-merger.h"
#include "midi-parser-support.h"
#include "midi-source.h"
#include "midi-source-receiver.h"

MidiMerger merger;
MidiSource source;
MidiSourceReceiver receiver;

void setUp(void) {
    memset(fakes, 0, sizeof(fakes));
    merger = MidiMerger{{writeFirstFake}};
    source = MidiSource{1, {&merger}};
    receiver = MidiSourceReceiver::forSource(&source);
    initParser(&receiver);
}

void tearDown(void) {}

void test_MidiSourceReceiver_passesParsedMessagesToSource(void) {
    FEED(0x90, 0x3C, 0x40, 0xF8);

    ASSERT_OUTPUT(0, 0x90, 0x3C, 0x40, 0xF8);
}

void test_MidiSourceReceiver_passesParsedSysexToSource(void) {
    FEED(0xF0, 0x01, 0x02, 0x03, 0x04, 0xF7);

    ASSERT_OUTPUT(0, 0xF0, 0x01, 0x02, 0x03, 0x04, 0xF7);
}

void test_MidiSourceReceiver_hasRoomToParseOnlyWhenSourceHasRoom(void) {
    TEST_ASSERT_TRUE(receiver.hasRoomToParse(&receiver, 4, SYSEX_CHUNK_SIZE));

    const uint8_t chunk[] = {0xF0, 0x01};
    const uint8_t message[] = {0x90, 0x3C, 0x40};
    merger.writeSysexChunk(9, chunk, sizeof(chunk));
    while (source.hasRoomToParse(4, SYSEX_CHUNK_SIZE)) {
        merger.writeMessage(8, message, sizeof(message));
    }

    TEST_ASSERT_FALSE(receiver.hasRoomToParse(&receiver, 4, SYSEX_CHUNK_SIZE));
}

int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_MidiSourceReceiver_passesParsedMessagesToSource);
    RUN_TEST(test_MidiSourceReceiver_passesParsedSysexToSource);
    RUN_TEST(test_MidiSourceReceiver_hasRoomToParseOnlyWhenSourceHasRoom);

    return UNITY_END();
}
