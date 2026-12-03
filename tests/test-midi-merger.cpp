// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#include <cstdint> // uint8_t, SIZE_MAX, UINT8_MAX
#include <cstring> // size_t, memcpy, memset, NULL
#include <unity.h>
#include "midi-merger.h"

#define MAX_OUTPUT_SIZE 1024

struct FakeOutput {
    uint8_t bytes[MAX_OUTPUT_SIZE];
    size_t size;
    size_t space;
};

FakeOutput fake;

static size_t writeFake(const uint8_t* bytes, size_t size) {
    size_t accepted = size < fake.space ? size : fake.space;
    TEST_ASSERT_LESS_OR_EQUAL_size_t(MAX_OUTPUT_SIZE, fake.size + accepted);

    memcpy(fake.bytes + fake.size, bytes, accepted);
    fake.size += accepted;
    fake.space -= accepted;
    return accepted;
}

MidiMerger merger;

#define SOURCE_A 1
#define SOURCE_B 2
#define SOURCE_C 3

#define MESSAGE(source, ...) do { \
    const uint8_t bytes[] = {__VA_ARGS__}; \
    merger.writeMessage((source), bytes, sizeof(bytes)); \
} while (0)

#define SYSEX_CHUNK(source, ...) do { \
    const uint8_t bytes[] = {__VA_ARGS__}; \
    merger.writeSysexChunk((source), bytes, sizeof(bytes)); \
} while (0)

#define SYSEX_END(source, ...) do { \
    const uint8_t bytes[] = {__VA_ARGS__}; \
    merger.endSysex((source), bytes, sizeof(bytes)); \
} while (0)

#define ASSERT_OUTPUT(...) do { \
    const uint8_t expected[] = {__VA_ARGS__}; \
    TEST_ASSERT_EQUAL_size_t(sizeof(expected), fake.size); \
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, fake.bytes, sizeof(expected)); \
} while (0)

static size_t fillWaitingQueue(uint8_t source) {
    size_t numMessages = MidiMerger::QUEUE_SIZE /
        (MidiMerger::ENTRY_HEADER_SIZE + 3);
    for (size_t i = 0; i < numMessages; i++) {
        MESSAGE(source, 0x90, (uint8_t) i, 0x40);
    }

    return numMessages;
}

static void assertNoteOnsAt(size_t offset, size_t numMessages) {
    for (size_t i = 0; i < numMessages; i++) {
        const uint8_t expected[] = {0x90, (uint8_t) i, 0x40};
        TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, fake.bytes + offset + i * 3, 3);
    }
}

void setUp(void) {
    memset(&fake, 0, sizeof(fake));
    fake.space = SIZE_MAX;
    merger = MidiMerger{{utils::bind<writeFake>()}};
}

void tearDown(void) {}

void test_MidiMerger_writesMessage(void) {
    MESSAGE(SOURCE_A, 0x90, 0x3C, 0x40);

    ASSERT_OUTPUT(0x90, 0x3C, 0x40);
}

void test_MidiMerger_holdsOtherSourcesDuringSysex(void) {
    SYSEX_CHUNK(SOURCE_A, 0xF0, 0x01, 0x02);
    MESSAGE(SOURCE_B, 0x90, 0x3C, 0x40);

    ASSERT_OUTPUT(0xF0, 0x01, 0x02);

    SYSEX_END(SOURCE_A, 0x03, 0xF7);

    ASSERT_OUTPUT(0xF0, 0x01, 0x02, 0x03, 0xF7, 0x90, 0x3C, 0x40);
}

void test_MidiMerger_holdsOtherSourcesDuringSysexFromSource255(void) {
    SYSEX_CHUNK(UINT8_MAX, 0xF0, 0x01, 0x02);
    MESSAGE(SOURCE_B, 0x90, 0x3C, 0x40);

    ASSERT_OUTPUT(0xF0, 0x01, 0x02);

    SYSEX_END(UINT8_MAX, 0x03, 0xF7);

    ASSERT_OUTPUT(0xF0, 0x01, 0x02, 0x03, 0xF7, 0x90, 0x3C, 0x40);
}

void test_MidiMerger_writesRealtimeDuringSysex(void) {
    SYSEX_CHUNK(SOURCE_A, 0xF0, 0x01, 0x02);
    MESSAGE(SOURCE_B, 0xF8);

    ASSERT_OUTPUT(0xF0, 0x01, 0x02, 0xF8);
}

void test_MidiMerger_endsSysexWithEndOfExclusive(void) {
    SYSEX_CHUNK(SOURCE_A, 0xF0, 0x01, 0x02);
    SYSEX_END(SOURCE_A, 0x03);
    MESSAGE(SOURCE_A, 0x90, 0x3C, 0x40);

    ASSERT_OUTPUT(0xF0, 0x01, 0x02, 0x03, 0xF7, 0x90, 0x3C, 0x40);
}

void test_MidiMerger_endsSysexWithEmptyFinalChunk(void) {
    SYSEX_CHUNK(SOURCE_A, 0xF0, 0x01, 0x02);
    merger.endSysex(SOURCE_A, NULL, 0);

    ASSERT_OUTPUT(0xF0, 0x01, 0x02, 0xF7);
}

void test_MidiMerger_keepsOrderWhenOutputIsFull(void) {
    fake.space = 2;
    MESSAGE(SOURCE_A, 0x90, 0x3C, 0x40);
    MESSAGE(SOURCE_B, 0x80, 0x3C, 0x40);

    ASSERT_OUTPUT(0x90, 0x3C);

    fake.space = SIZE_MAX;
    merger.tick();

    ASSERT_OUTPUT(0x90, 0x3C, 0x40, 0x80, 0x3C, 0x40);
}

void test_MidiMerger_writesQueuedRealtimeFirst(void) {
    fake.space = 0;
    MESSAGE(SOURCE_A, 0x90, 0x3C, 0x40);
    MESSAGE(SOURCE_B, 0xF8);

    fake.space = SIZE_MAX;
    merger.tick();

    ASSERT_OUTPUT(0xF8, 0x90, 0x3C, 0x40);
}

void test_MidiMerger_keepsEachSourcesOrder(void) {
    SYSEX_CHUNK(SOURCE_A, 0xF0, 0x01);
    MESSAGE(SOURCE_B, 0x90, 0x3C, 0x40);
    MESSAGE(SOURCE_C, 0x91, 0x3C, 0x40);
    MESSAGE(SOURCE_B, 0x80, 0x3C, 0x40);
    SYSEX_END(SOURCE_A, 0xF7);

    ASSERT_OUTPUT(0xF0, 0x01, 0xF7, 0x90, 0x3C, 0x40, 0x80, 0x3C, 0x40,
        0x91, 0x3C, 0x40);
}

void test_MidiMerger_holdsOutputForWaitingSysex(void) {
    SYSEX_CHUNK(SOURCE_A, 0xF0, 0x01);
    SYSEX_CHUNK(SOURCE_B, 0xF0, 0x02);
    MESSAGE(SOURCE_C, 0x90, 0x3C, 0x40);
    SYSEX_END(SOURCE_A, 0xF7);

    ASSERT_OUTPUT(0xF0, 0x01, 0xF7, 0xF0, 0x02);

    SYSEX_END(SOURCE_B, 0xF7);

    ASSERT_OUTPUT(0xF0, 0x01, 0xF7, 0xF0, 0x02, 0xF7, 0x90, 0x3C, 0x40);
}

void test_MidiMerger_cutsSysexWhenWaitingQueueIsFull(void) {
    SYSEX_CHUNK(SOURCE_A, 0xF0, 0x01, 0x02);
    size_t numMessages = fillWaitingQueue(SOURCE_B) + 1;
    MESSAGE(SOURCE_B, 0x90, (uint8_t) (numMessages - 1), 0x40);
    SYSEX_CHUNK(SOURCE_A, 0x03, 0x04);
    SYSEX_END(SOURCE_A, 0xF7);
    MESSAGE(SOURCE_A, 0xC0, 0x05);

    TEST_ASSERT_EQUAL_size_t(4 + numMessages * 3 + 2, fake.size);
    const uint8_t cutSysex[] = {0xF0, 0x01, 0x02, 0xF7};
    TEST_ASSERT_EQUAL_HEX8_ARRAY(cutSysex, fake.bytes, 4);
    assertNoteOnsAt(4, numMessages);
    const uint8_t programChange[] = {0xC0, 0x05};
    TEST_ASSERT_EQUAL_HEX8_ARRAY(programChange,
        fake.bytes + 4 + numMessages * 3, 2);
}

void test_MidiMerger_writesMessageThatInterruptsCutSysex(void) {
    SYSEX_CHUNK(SOURCE_A, 0xF0, 0x01, 0x02);
    size_t numMessages = fillWaitingQueue(SOURCE_B) + 1;
    MESSAGE(SOURCE_B, 0x90, (uint8_t) (numMessages - 1), 0x40);
    MESSAGE(SOURCE_A, 0xC0, 0x05);
    SYSEX_CHUNK(SOURCE_A, 0xF0, 0x06);

    TEST_ASSERT_EQUAL_size_t(4 + numMessages * 3 + 4, fake.size);
    assertNoteOnsAt(4, numMessages);
    const uint8_t interruptingMessages[] = {0xC0, 0x05, 0xF0, 0x06};
    TEST_ASSERT_EQUAL_HEX8_ARRAY(interruptingMessages,
        fake.bytes + 4 + numMessages * 3, 4);
}

void test_MidiMerger_dropsWhenNoSysexCanBeCut(void) {
    fake.space = 0;
    MESSAGE(SOURCE_A, 0x90, 0x3C, 0x40);
    fillWaitingQueue(SOURCE_B);
    MESSAGE(SOURCE_B, 0x80, 0x3C, 0x40);

    TEST_ASSERT_EQUAL_size_t(3, merger.numBytesDropped);
}

void test_MidiMerger_hasRoom(void) {
    fake.space = 0;
    MESSAGE(SOURCE_A, 0x90, 0x3C, 0x40);
    MESSAGE(SOURCE_B, 0xF8);

    size_t usedSpace = MidiMerger::ENTRY_HEADER_SIZE + 3;
    TEST_ASSERT_TRUE(merger.hasRoom(MidiMerger::QUEUE_SIZE - usedSpace,
        MidiMerger::REALTIME_QUEUE_SIZE - 1));
    TEST_ASSERT_FALSE(merger.hasRoom(MidiMerger::QUEUE_SIZE - usedSpace + 1,
        0));
    TEST_ASSERT_FALSE(merger.hasRoom(0, MidiMerger::REALTIME_QUEUE_SIZE));
}

void test_MidiMerger_dropsEntryLongerThanMaximum(void) {
    uint8_t chunk[MidiMerger::MAX_ENTRY_LENGTH + 1] = {0xF0};

    merger.writeSysexChunk(SOURCE_A, chunk, sizeof(chunk));

    TEST_ASSERT_EQUAL_size_t(0, fake.size);
    TEST_ASSERT_EQUAL_size_t(sizeof(chunk), merger.numBytesDropped);
}

int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_MidiMerger_writesMessage);
    RUN_TEST(test_MidiMerger_holdsOtherSourcesDuringSysex);
    RUN_TEST(test_MidiMerger_holdsOtherSourcesDuringSysexFromSource255);
    RUN_TEST(test_MidiMerger_writesRealtimeDuringSysex);
    RUN_TEST(test_MidiMerger_endsSysexWithEndOfExclusive);
    RUN_TEST(test_MidiMerger_endsSysexWithEmptyFinalChunk);
    RUN_TEST(test_MidiMerger_keepsOrderWhenOutputIsFull);
    RUN_TEST(test_MidiMerger_writesQueuedRealtimeFirst);
    RUN_TEST(test_MidiMerger_keepsEachSourcesOrder);
    RUN_TEST(test_MidiMerger_holdsOutputForWaitingSysex);
    RUN_TEST(test_MidiMerger_cutsSysexWhenWaitingQueueIsFull);
    RUN_TEST(test_MidiMerger_writesMessageThatInterruptsCutSysex);
    RUN_TEST(test_MidiMerger_dropsWhenNoSysexCanBeCut);
    RUN_TEST(test_MidiMerger_hasRoom);
    RUN_TEST(test_MidiMerger_dropsEntryLongerThanMaximum);

    return UNITY_END();
}
