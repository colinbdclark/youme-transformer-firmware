// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#include <cstdint> // uint8_t
#include <cstring> // size_t, memset
#include <unity.h>
#include "fake-midi-output.h"
#include "midi-merger.h"
#include "midi-source.h"

#define SYSEX_CHUNK_SIZE 4

MidiMerger mergers[2];
MidiSource source;

void setUp(void) {
    memset(fakes, 0, sizeof(fakes));
    memset(&heard, 0, sizeof(heard));
    mergers[0] = MidiMerger{{utils::bind<writeFirstFake>()}};
    mergers[1] = MidiMerger{{utils::bind<writeSecondFake>()}};
    source = MidiSource{1, {&mergers[0], &mergers[1]}};
}

void tearDown(void) {}

void test_MidiSource_routesMessageToEveryDestination(void) {
    const uint8_t message[] = {0x90, 0x3C, 0x40};

    source.writeMessage(message, sizeof(message));

    ASSERT_OUTPUT(0, 0x90, 0x3C, 0x40);
    ASSERT_OUTPUT(1, 0x90, 0x3C, 0x40);
}

void test_MidiSource_routesSysexToEveryDestination(void) {
    const uint8_t chunk[] = {0xF0, 0x01, 0x02, 0x03};
    const uint8_t end[] = {0xF7};

    source.writeSysexChunk(chunk, sizeof(chunk));
    source.endSysex(end, sizeof(end));

    ASSERT_OUTPUT(0, 0xF0, 0x01, 0x02, 0x03, 0xF7);
    ASSERT_OUTPUT(1, 0xF0, 0x01, 0x02, 0x03, 0xF7);
}

void test_MidiSource_callsOnMessageForEachMessage(void) {
    source.onMessage = utils::bind<hear>();
    const uint8_t message[] = {0x90, 0x3C, 0x40};
    const uint8_t clock[] = {0xF8};
    const uint8_t sysex[] = {0xF0, 0x01, 0xF7};

    source.writeMessage(message, sizeof(message));
    source.writeMessage(clock, sizeof(clock));
    source.endSysex(sysex, sizeof(sysex));

    ASSERT_HEARD(0x90, 0x3C, 0x40, 0xF8);
}

void test_MidiSource_hasRoomToParseOnlyWhenEveryDestinationHasRoom(void) {
    TEST_ASSERT_TRUE(source.hasRoomToParse(4, SYSEX_CHUNK_SIZE));

    const uint8_t chunk[] = {0xF0, 0x01};
    const uint8_t message[] = {0x90, 0x3C, 0x40};
    size_t queueSpace =
        MidiSource::queueSpaceNeededToParse(4, SYSEX_CHUNK_SIZE);
    mergers[1].writeSysexChunk(9, chunk, sizeof(chunk));
    while (mergers[1].hasRoom(queueSpace, 4)) {
        mergers[1].writeMessage(8, message, sizeof(message));
    }

    TEST_ASSERT_FALSE(source.hasRoomToParse(4, SYSEX_CHUNK_SIZE));
    TEST_ASSERT_TRUE(mergers[0].hasRoom(queueSpace, 4));
}

int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_MidiSource_routesMessageToEveryDestination);
    RUN_TEST(test_MidiSource_routesSysexToEveryDestination);
    RUN_TEST(test_MidiSource_callsOnMessageForEachMessage);
    RUN_TEST(test_MidiSource_hasRoomToParseOnlyWhenEveryDestinationHasRoom);

    return UNITY_END();
}
