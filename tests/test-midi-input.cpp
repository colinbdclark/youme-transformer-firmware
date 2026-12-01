// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#include <cstdint> // uint8_t
#include <cstring> // size_t, memcpy
#include <unity.h>
#include "signaletic-midi-parser.h"
#include "midi-input.h"
#include "midi-receiver.h"

#define SYSEX_BUFFER_SIZE 4
#define MAX_EVENTS 8
#define MAX_EVENT_SIZE 8

enum EventKind {
    MESSAGE,
    SYSEX_CHUNK,
    SYSEX_END
};

struct Event {
    EventKind kind;
    uint8_t bytes[MAX_EVENT_SIZE];
    size_t size;
};

struct FakeReceiver : MidiReceiver {
    Event events[MAX_EVENTS];
    size_t numEvents;
};

struct RoomCheck {
    size_t numInputBytes;
    size_t sysexChunkSize;
    bool hasRoom;
};

FakeReceiver receiver;
RoomCheck roomCheck;
MidiInput<SYSEX_BUFFER_SIZE> input;

static void record(sig_MidiParser_Callbacks* self, EventKind kind,
    const uint8_t* bytes, size_t size) {
    FakeReceiver* fake = static_cast<FakeReceiver*>(self);
    TEST_ASSERT_LESS_THAN_size_t(MAX_EVENTS, fake->numEvents);
    TEST_ASSERT_LESS_OR_EQUAL_size_t(MAX_EVENT_SIZE, size);

    Event* event = &fake->events[fake->numEvents];
    event->kind = kind;
    memcpy(event->bytes, bytes, size);
    event->size = size;
    fake->numEvents++;
}

static void recordMessage(sig_MidiParser_Callbacks* self,
    const uint8_t* message, size_t size) {
    record(self, MESSAGE, message, size);
}

static void recordSysexChunk(sig_MidiParser_Callbacks* self,
    const uint8_t* sysexData, size_t size) {
    record(self, SYSEX_CHUNK, sysexData, size);
}

static void recordSysexEnd(sig_MidiParser_Callbacks* self,
    const uint8_t* sysexData, size_t size) {
    record(self, SYSEX_END, sysexData, size);
}

static bool checkRoom(const MidiReceiver* self, size_t numInputBytes,
    size_t sysexChunkSize) {
    (void) self;
    roomCheck.numInputBytes = numInputBytes;
    roomCheck.sysexChunkSize = sysexChunkSize;
    return roomCheck.hasRoom;
}

static void assertEvent(size_t index, EventKind kind, const uint8_t* bytes,
    size_t size) {
    TEST_ASSERT_LESS_THAN_size_t(receiver.numEvents, index);

    Event* event = &receiver.events[index];
    TEST_ASSERT_EQUAL_INT(kind, event->kind);
    TEST_ASSERT_EQUAL_size_t(size, event->size);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(bytes, event->bytes, size);
}

#define PARSE(...) do { \
    const uint8_t bytes[] = {__VA_ARGS__}; \
    input.parse(bytes, sizeof(bytes)); \
} while (0)

#define ASSERT_EVENT(index, kind, ...) do { \
    const uint8_t expected[] = {__VA_ARGS__}; \
    assertEvent((index), (kind), expected, sizeof(expected)); \
} while (0)

void setUp(void) {
    receiver = FakeReceiver{};
    receiver.onMessage = recordMessage;
    receiver.onSysexChunk = recordSysexChunk;
    receiver.onSysexEnd = recordSysexEnd;
    receiver.hasRoomToParse = checkRoom;
    roomCheck = RoomCheck{};
    input.init(receiver);
}

void tearDown(void) {}

void test_MidiInput_passesParsedMessagesToReceiver(void) {
    PARSE(0x90, 0x3C, 0x40);

    TEST_ASSERT_EQUAL_size_t(1, receiver.numEvents);
    ASSERT_EVENT(0, MESSAGE, 0x90, 0x3C, 0x40);
}

void test_MidiInput_passesSysexInChunksOfItsBufferSize(void) {
    PARSE(0xF0, 0x01, 0x02, 0x03, 0x04, 0xF7);

    TEST_ASSERT_EQUAL_size_t(2, receiver.numEvents);
    ASSERT_EVENT(0, SYSEX_CHUNK, 0xF0, 0x01, 0x02, 0x03);
    ASSERT_EVENT(1, SYSEX_END, 0x04, 0xF7);
}

void test_MidiInput_asksReceiverForRoomWithItsBufferSize(void) {
    roomCheck.hasRoom = false;

    TEST_ASSERT_FALSE(input.hasRoomToParse(3));
    TEST_ASSERT_EQUAL_size_t(3, roomCheck.numInputBytes);
    TEST_ASSERT_EQUAL_size_t(SYSEX_BUFFER_SIZE, roomCheck.sysexChunkSize);

    roomCheck.hasRoom = true;

    TEST_ASSERT_TRUE(input.hasRoomToParse(3));
}

void test_MidiInput_resetEndsSysexMessage(void) {
    PARSE(0xF0, 0x01);

    input.reset();

    TEST_ASSERT_EQUAL_size_t(1, receiver.numEvents);
    ASSERT_EVENT(0, SYSEX_END, 0xF0, 0x01);
}

int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_MidiInput_passesParsedMessagesToReceiver);
    RUN_TEST(test_MidiInput_passesSysexInChunksOfItsBufferSize);
    RUN_TEST(test_MidiInput_asksReceiverForRoomWithItsBufferSize);
    RUN_TEST(test_MidiInput_resetEndsSysexMessage);

    return UNITY_END();
}
