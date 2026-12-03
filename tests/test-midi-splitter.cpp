// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#include <cstddef> // size_t
#include <cstdint> // uint8_t
#include <cstring> // memcpy
#include <initializer_list> // initializer_list
#include <unity.h>
#include "midi-receiver.h"
#include "midi-splitter.h"
#include "utils/callback.hpp"

#define MAX_RECORDED_BYTES 16

struct Recording {
    uint8_t bytes[MAX_RECORDED_BYTES];
    size_t numBytes;
    size_t numMessages;
    size_t numSysexChunks;
    size_t numSysexEnds;
    bool hasRoom = true;

    void record(const uint8_t* data, size_t size) {
        TEST_ASSERT_LESS_OR_EQUAL_size_t(MAX_RECORDED_BYTES, numBytes + size);
        memcpy(bytes + numBytes, data, size);
        numBytes += size;
    }

    void recordMessage(const uint8_t* message, size_t size) {
        record(message, size);
        numMessages++;
    }

    void recordSysexChunk(const uint8_t* sysexData, size_t size) {
        record(sysexData, size);
        numSysexChunks++;
    }

    void recordSysexEnd(const uint8_t* sysexData, size_t size) {
        record(sysexData, size);
        numSysexEnds++;
    }

    bool checkRoom(size_t numInputBytes, size_t sysexChunkSize) const {
        (void) numInputBytes;
        (void) sysexChunkSize;
        return hasRoom;
    }
};

Recording first;
Recording second;
MidiSplitter splitter;

static MidiReceiver receiverFor(Recording& recording) {
    return MidiReceiver{
        utils::bind<&Recording::recordMessage>(&recording),
        utils::bind<&Recording::recordSysexChunk>(&recording),
        utils::bind<&Recording::recordSysexEnd>(&recording),
        utils::bind<&Recording::checkRoom>(&recording)};
}

static void assertEachRecorded(const uint8_t* bytes, size_t size) {
    for (const Recording* recording : {&first, &second}) {
        TEST_ASSERT_EQUAL_size_t(size, recording->numBytes);
        TEST_ASSERT_EQUAL_HEX8_ARRAY(bytes, recording->bytes, size);
    }
}

void setUp(void) {
    first = Recording{};
    second = Recording{};
    splitter.init(receiverFor(first), receiverFor(second));
}

void tearDown(void) {}

void test_MidiSplitter_passesEachMessageToBothReceivers(void) {
    const uint8_t noteOn[] = {0x90, 0x3C, 0x40};

    splitter.receiveMessage(noteOn, sizeof(noteOn));

    assertEachRecorded(noteOn, sizeof(noteOn));
    TEST_ASSERT_EQUAL_size_t(1, first.numMessages);
    TEST_ASSERT_EQUAL_size_t(1, second.numMessages);
}

void test_MidiSplitter_passesSysexToBothReceivers(void) {
    const uint8_t chunk[] = {0xF0, 0x01, 0x02, 0x03};
    const uint8_t end[] = {0x04, 0xF7};

    splitter.receiveSysexChunk(chunk, sizeof(chunk));
    splitter.receiveSysexEnd(end, sizeof(end));

    const uint8_t sysex[] = {0xF0, 0x01, 0x02, 0x03, 0x04, 0xF7};
    assertEachRecorded(sysex, sizeof(sysex));
    TEST_ASSERT_EQUAL_size_t(1, first.numSysexChunks);
    TEST_ASSERT_EQUAL_size_t(1, first.numSysexEnds);
    TEST_ASSERT_EQUAL_size_t(1, second.numSysexChunks);
    TEST_ASSERT_EQUAL_size_t(1, second.numSysexEnds);
}

void test_MidiSplitter_hasRoomOnlyWhenBothReceiversHaveRoom(void) {
    TEST_ASSERT_TRUE(splitter.hasRoomToParse(3, 4));

    first.hasRoom = false;
    TEST_ASSERT_FALSE(splitter.hasRoomToParse(3, 4));

    first.hasRoom = true;
    second.hasRoom = false;
    TEST_ASSERT_FALSE(splitter.hasRoomToParse(3, 4));
}

int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_MidiSplitter_passesEachMessageToBothReceivers);
    RUN_TEST(test_MidiSplitter_passesSysexToBothReceivers);
    RUN_TEST(test_MidiSplitter_hasRoomOnlyWhenBothReceiversHaveRoom);

    return UNITY_END();
}
