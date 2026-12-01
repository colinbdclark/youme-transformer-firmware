// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#include <stddef.h> // size_t, NULL
#include <stdint.h> // uint8_t
#include <stdlib.h> // free, malloc
#include <string.h> // memcpy, memset
#include <unity.h>
#include "midi-parser.h"

#define SYSEX_BUFFER_SIZE 4
#define MAX_EVENTS 16
#define MAX_EVENT_SIZE 16

enum EventKind {
    EventKind_MESSAGE,
    EventKind_SYSEX_CHUNK,
    EventKind_SYSEX_END
};

struct Event {
    enum EventKind kind;
    uint8_t bytes[MAX_EVENT_SIZE];
    size_t size;
};

struct Recorder {
    struct Event events[MAX_EVENTS];
    size_t numEvents;
};

struct RecordingCallbacks {
    struct sig_MidiParser_Callbacks callbacks;
    struct Recorder* recorder;
};

struct PendingBytes {
    uint8_t bytes[MAX_EVENT_SIZE];
    size_t size;
};

struct sig_MidiParser parser;
uint8_t* sysexBuffer = NULL;
struct Recorder recorder;
struct RecordingCallbacks recordingCallbacks;
struct PendingBytes pending;

static void record(struct sig_MidiParser_Callbacks* callbacks,
    enum EventKind kind, const uint8_t* bytes, size_t size) {
    struct Recorder* self = ((struct RecordingCallbacks*) callbacks)->recorder;
    TEST_ASSERT_LESS_THAN_size_t(MAX_EVENTS, self->numEvents);
    TEST_ASSERT_LESS_OR_EQUAL_size_t(MAX_EVENT_SIZE, size);

    struct Event* event = &self->events[self->numEvents];
    event->kind = kind;
    memcpy(event->bytes, bytes, size);
    event->size = size;
    self->numEvents++;
}

static void recordMessage(struct sig_MidiParser_Callbacks* self,
    const uint8_t* message, size_t size) {
    record(self, EventKind_MESSAGE, message, size);
}

static void recordSysexChunk(struct sig_MidiParser_Callbacks* self,
    const uint8_t* sysexData, size_t size) {
    record(self, EventKind_SYSEX_CHUNK, sysexData, size);
}

static void recordSysexEnd(struct sig_MidiParser_Callbacks* self,
    const uint8_t* sysexData, size_t size) {
    record(self, EventKind_SYSEX_END, sysexData, size);
}

static void feedPendingBytes(void) {
    size_t size = pending.size;
    pending.size = 0;
    sig_MidiParser_feedBytes(&parser, pending.bytes, size);
}

static void recordMessageThenFeed(struct sig_MidiParser_Callbacks* self,
    const uint8_t* message, size_t size) {
    recordMessage(self, message, size);
    feedPendingBytes();
}

static void recordSysexChunkThenFeed(struct sig_MidiParser_Callbacks* self,
    const uint8_t* sysexData, size_t size) {
    recordSysexChunk(self, sysexData, size);
    feedPendingBytes();
}

static void recordSysexEndThenFeed(struct sig_MidiParser_Callbacks* self,
    const uint8_t* sysexData, size_t size) {
    recordSysexEnd(self, sysexData, size);
    feedPendingBytes();
}

static void recordMessageThenReset(struct sig_MidiParser_Callbacks* self,
    const uint8_t* message, size_t size) {
    recordMessage(self, message, size);
    sig_MidiParser_reset(&parser);
}

static void allocateSysexBuffer(size_t size) {
    free(sysexBuffer);
    sysexBuffer = (uint8_t*) malloc(size);
    TEST_ASSERT_NOT_NULL(sysexBuffer);
}

static void initParserWith(sig_MidiParser_MessageCallback onMessage,
    sig_MidiParser_SysexChunkCallback onSysexChunk,
    sig_MidiParser_SysexEndCallback onSysexEnd,
    size_t sysexBufferSize) {
    memset(&recorder, 0, sizeof(recorder));
    pending.size = 0;
    allocateSysexBuffer(sysexBufferSize);
    recordingCallbacks = (struct RecordingCallbacks) {
        {onMessage, onSysexChunk, onSysexEnd}, &recorder
    };
    enum sig_MidiParser_Status status = sig_MidiParser_init(&parser,
        sysexBuffer, sysexBufferSize, &recordingCallbacks.callbacks);
    TEST_ASSERT_EQUAL_INT(sig_MidiParser_Status_SUCCESS, status);
}

static void initParser(size_t sysexBufferSize) {
    initParserWith(recordMessage, recordSysexChunk, recordSysexEnd,
        sysexBufferSize);
}

static void assertEvent(size_t index, enum EventKind kind,
    const uint8_t* bytes, size_t size) {
    TEST_ASSERT_LESS_THAN_size_t(recorder.numEvents, index);

    struct Event* event = &recorder.events[index];
    TEST_ASSERT_EQUAL_INT(kind, event->kind);
    TEST_ASSERT_EQUAL_size_t(size, event->size);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(bytes, event->bytes, size);
}

static void assertEmptyEvent(size_t index, enum EventKind kind) {
    TEST_ASSERT_LESS_THAN_size_t(recorder.numEvents, index);

    struct Event* event = &recorder.events[index];
    TEST_ASSERT_EQUAL_INT(kind, event->kind);
    TEST_ASSERT_EQUAL_size_t(0, event->size);
}

#define FEED(...) do { \
    const uint8_t bytes[] = {__VA_ARGS__}; \
    sig_MidiParser_feedBytes(&parser, bytes, sizeof(bytes)); \
} while (0)

#define FEED_FROM_NEXT_CALLBACK(...) do { \
    uint8_t bytes[] = {__VA_ARGS__}; \
    memcpy(pending.bytes, bytes, sizeof(bytes)); \
    pending.size = sizeof(bytes); \
} while (0)

#define ASSERT_EVENT(index, kind, ...) do { \
    uint8_t expected[] = {__VA_ARGS__}; \
    assertEvent((index), (kind), expected, sizeof(expected)); \
} while (0)

void setUp(void) {
    initParser(SYSEX_BUFFER_SIZE);
}

void tearDown(void) {
    free(sysexBuffer);
    sysexBuffer = NULL;
}

void test_sig_MidiParser_noteOn(void) {
    FEED(0x90, 0x3C, 0x40);

    TEST_ASSERT_EQUAL_size_t(1, recorder.numEvents);
    ASSERT_EVENT(0, EventKind_MESSAGE, 0x90, 0x3C, 0x40);
}

void test_sig_MidiParser_runningStatus(void) {
    FEED(0x90, 0x3C, 0x40, 0x3E, 0x41);

    TEST_ASSERT_EQUAL_size_t(2, recorder.numEvents);
    ASSERT_EVENT(0, EventKind_MESSAGE, 0x90, 0x3C, 0x40);
    ASSERT_EVENT(1, EventKind_MESSAGE, 0x90, 0x3E, 0x41);
}

void test_sig_MidiParser_runningStatusTwoByteMessages(void) {
    FEED(0xC3, 0x01, 0x02);

    TEST_ASSERT_EQUAL_size_t(2, recorder.numEvents);
    ASSERT_EVENT(0, EventKind_MESSAGE, 0xC3, 0x01);
    ASSERT_EVENT(1, EventKind_MESSAGE, 0xC3, 0x02);
}

void test_sig_MidiParser_realtimeWithinMessage(void) {
    FEED(0x90, 0x3C, 0xF8, 0x40, 0x3E, 0xFA, 0x41);

    TEST_ASSERT_EQUAL_size_t(4, recorder.numEvents);
    ASSERT_EVENT(0, EventKind_MESSAGE, 0xF8);
    ASSERT_EVENT(1, EventKind_MESSAGE, 0x90, 0x3C, 0x40);
    ASSERT_EVENT(2, EventKind_MESSAGE, 0xFA);
    ASSERT_EVENT(3, EventKind_MESSAGE, 0x90, 0x3E, 0x41);
}

void test_sig_MidiParser_tuneRequestCancelsRunningStatus(void) {
    FEED(0x90, 0x3C, 0x40, 0xF6, 0x3E, 0x41);

    TEST_ASSERT_EQUAL_size_t(2, recorder.numEvents);
    ASSERT_EVENT(0, EventKind_MESSAGE, 0x90, 0x3C, 0x40);
    ASSERT_EVENT(1, EventKind_MESSAGE, 0xF6);
}

void test_sig_MidiParser_sysexCancelsRunningStatus(void) {
    FEED(0x90, 0x3C, 0x40, 0xF0, 0x7E, 0xF7, 0x3E, 0x41);

    TEST_ASSERT_EQUAL_size_t(2, recorder.numEvents);
    ASSERT_EVENT(0, EventKind_MESSAGE, 0x90, 0x3C, 0x40);
    ASSERT_EVENT(1, EventKind_SYSEX_END, 0xF0, 0x7E, 0xF7);
}

void test_sig_MidiParser_sysexDiscardsPartialMessage(void) {
    FEED(0x90, 0x3C, 0xF0, 0x01, 0xF7, 0x40);

    TEST_ASSERT_EQUAL_size_t(1, recorder.numEvents);
    ASSERT_EVENT(0, EventKind_SYSEX_END, 0xF0, 0x01, 0xF7);
}

void test_sig_MidiParser_orphanDataBytesIgnored(void) {
    FEED(0x3C, 0x40, 0x90, 0x3C, 0x40);

    TEST_ASSERT_EQUAL_size_t(1, recorder.numEvents);
    ASSERT_EVENT(0, EventKind_MESSAGE, 0x90, 0x3C, 0x40);
}

void test_sig_MidiParser_sysexChunks(void) {
    FEED(0xF0, 0x01, 0x02, 0x03, 0x04, 0x05, 0xF7);

    TEST_ASSERT_EQUAL_size_t(2, recorder.numEvents);
    ASSERT_EVENT(0, EventKind_SYSEX_CHUNK, 0xF0, 0x01, 0x02, 0x03);
    ASSERT_EVENT(1, EventKind_SYSEX_END, 0x04, 0x05, 0xF7);
}

void test_sig_MidiParser_sysexEndOfExclusiveAloneInFinalChunk(void) {
    FEED(0xF0, 0x01, 0x02, 0x03, 0xF7);

    TEST_ASSERT_EQUAL_size_t(2, recorder.numEvents);
    ASSERT_EVENT(0, EventKind_SYSEX_CHUNK, 0xF0, 0x01, 0x02, 0x03);
    ASSERT_EVENT(1, EventKind_SYSEX_END, 0xF7);
}

void test_sig_MidiParser_sysexBufferOfOneByte(void) {
    initParser(1);

    FEED(0xF0, 0x01, 0xF7);

    TEST_ASSERT_EQUAL_size_t(3, recorder.numEvents);
    ASSERT_EVENT(0, EventKind_SYSEX_CHUNK, 0xF0);
    ASSERT_EVENT(1, EventKind_SYSEX_CHUNK, 0x01);
    ASSERT_EVENT(2, EventKind_SYSEX_END, 0xF7);
}

void test_sig_MidiParser_realtimeWithinSysex(void) {
    FEED(0xF0, 0x01, 0xF8, 0x02, 0xF7);

    TEST_ASSERT_EQUAL_size_t(2, recorder.numEvents);
    ASSERT_EVENT(0, EventKind_MESSAGE, 0xF8);
    ASSERT_EVENT(1, EventKind_SYSEX_END, 0xF0, 0x01, 0x02, 0xF7);
}

void test_sig_MidiParser_realtimeAcrossSysexChunks(void) {
    FEED(0xF0, 0x01, 0x02, 0xF8, 0x03, 0x04, 0xFE, 0x05, 0x06, 0x07, 0xF8,
        0xF7);

    TEST_ASSERT_EQUAL_size_t(6, recorder.numEvents);
    ASSERT_EVENT(0, EventKind_MESSAGE, 0xF8);
    ASSERT_EVENT(1, EventKind_SYSEX_CHUNK, 0xF0, 0x01, 0x02, 0x03);
    ASSERT_EVENT(2, EventKind_MESSAGE, 0xFE);
    ASSERT_EVENT(3, EventKind_SYSEX_CHUNK, 0x04, 0x05, 0x06, 0x07);
    ASSERT_EVENT(4, EventKind_MESSAGE, 0xF8);
    ASSERT_EVENT(5, EventKind_SYSEX_END, 0xF7);
}

void test_sig_MidiParser_undefinedRealtimeWithinSysex(void) {
    FEED(0xF0, 0x01, 0xF9, 0x02, 0xFD, 0xF7);

    TEST_ASSERT_EQUAL_size_t(1, recorder.numEvents);
    ASSERT_EVENT(0, EventKind_SYSEX_END, 0xF0, 0x01, 0x02, 0xF7);
}

void test_sig_MidiParser_systemResetWithinSysex(void) {
    FEED(0xF0, 0x01, 0xFF, 0x02, 0xF7);

    TEST_ASSERT_EQUAL_size_t(2, recorder.numEvents);
    ASSERT_EVENT(0, EventKind_MESSAGE, 0xFF);
    ASSERT_EVENT(1, EventKind_SYSEX_END, 0xF0, 0x01, 0x02, 0xF7);
}

void test_sig_MidiParser_systemResetClearsRunningStatus(void) {
    FEED(0x90, 0x3C, 0x40, 0xFF, 0x3D, 0x41);

    TEST_ASSERT_EQUAL_size_t(2, recorder.numEvents);
    ASSERT_EVENT(0, EventKind_MESSAGE, 0x90, 0x3C, 0x40);
    ASSERT_EVENT(1, EventKind_MESSAGE, 0xFF);
}

void test_sig_MidiParser_systemResetDiscardsPartialMessage(void) {
    FEED(0x90, 0x3C, 0xFF, 0x40);

    TEST_ASSERT_EQUAL_size_t(1, recorder.numEvents);
    ASSERT_EVENT(0, EventKind_MESSAGE, 0xFF);
}

void test_sig_MidiParser_statusByteEndsSysex(void) {
    FEED(0xF0, 0x01, 0x02, 0x90, 0x3C, 0x40);

    TEST_ASSERT_EQUAL_size_t(2, recorder.numEvents);
    ASSERT_EVENT(0, EventKind_SYSEX_END, 0xF0, 0x01, 0x02);
    ASSERT_EVENT(1, EventKind_MESSAGE, 0x90, 0x3C, 0x40);
}

void test_sig_MidiParser_mtcQuarterFrame(void) {
    FEED(0xF1, 0x35);

    TEST_ASSERT_EQUAL_size_t(1, recorder.numEvents);
    ASSERT_EVENT(0, EventKind_MESSAGE, 0xF1, 0x35);
}

void test_sig_MidiParser_songPositionPointer(void) {
    FEED(0xF2, 0x10, 0x20);

    TEST_ASSERT_EQUAL_size_t(1, recorder.numEvents);
    ASSERT_EVENT(0, EventKind_MESSAGE, 0xF2, 0x10, 0x20);
}

void test_sig_MidiParser_songSelectCancelsRunningStatus(void) {
    FEED(0xC0, 0x05, 0xF3, 0x07, 0x08);

    TEST_ASSERT_EQUAL_size_t(2, recorder.numEvents);
    ASSERT_EVENT(0, EventKind_MESSAGE, 0xC0, 0x05);
    ASSERT_EVENT(1, EventKind_MESSAGE, 0xF3, 0x07);
}

void test_sig_MidiParser_systemCommonIsNotRunningStatus(void) {
    FEED(0xF2, 0x10, 0x20, 0x11, 0x21);

    TEST_ASSERT_EQUAL_size_t(1, recorder.numEvents);
    ASSERT_EVENT(0, EventKind_MESSAGE, 0xF2, 0x10, 0x20);
}

void test_sig_MidiParser_messageCallbackCanFeedParser(void) {
    initParserWith(recordMessageThenFeed, recordSysexChunk, recordSysexEnd,
        SYSEX_BUFFER_SIZE);
    FEED_FROM_NEXT_CALLBACK(0xB0, 0x07);

    FEED(0x90, 0x3C, 0x40, 0x64);

    TEST_ASSERT_EQUAL_size_t(2, recorder.numEvents);
    ASSERT_EVENT(0, EventKind_MESSAGE, 0x90, 0x3C, 0x40);
    ASSERT_EVENT(1, EventKind_MESSAGE, 0xB0, 0x07, 0x64);
}

void test_sig_MidiParser_tuneRequestCallbackCanFeedParser(void) {
    initParserWith(recordMessageThenFeed, recordSysexChunk, recordSysexEnd,
        SYSEX_BUFFER_SIZE);
    FEED_FROM_NEXT_CALLBACK(0x90, 0x3C);

    FEED(0xF6, 0x40);

    TEST_ASSERT_EQUAL_size_t(2, recorder.numEvents);
    ASSERT_EVENT(0, EventKind_MESSAGE, 0xF6);
    ASSERT_EVENT(1, EventKind_MESSAGE, 0x90, 0x3C, 0x40);
}

void test_sig_MidiParser_sysexChunkCallbackCanFeedParser(void) {
    initParserWith(recordMessage, recordSysexChunkThenFeed, recordSysexEnd, 2);
    FEED_FROM_NEXT_CALLBACK(0x7F);

    FEED(0xF0, 0x01, 0x02, 0xF7);

    TEST_ASSERT_EQUAL_size_t(3, recorder.numEvents);
    ASSERT_EVENT(0, EventKind_SYSEX_CHUNK, 0xF0, 0x01);
    ASSERT_EVENT(1, EventKind_SYSEX_CHUNK, 0x7F, 0x02);
    ASSERT_EVENT(2, EventKind_SYSEX_END, 0xF7);
}

void test_sig_MidiParser_statusByteAfterFullSysexChunk(void) {
    FEED(0xF0, 0x01, 0x02, 0x03, 0x90, 0x3C, 0x40);

    TEST_ASSERT_EQUAL_size_t(3, recorder.numEvents);
    ASSERT_EVENT(0, EventKind_SYSEX_CHUNK, 0xF0, 0x01, 0x02, 0x03);
    assertEmptyEvent(1, EventKind_SYSEX_END);
    ASSERT_EVENT(2, EventKind_MESSAGE, 0x90, 0x3C, 0x40);
}

void test_sig_MidiParser_undefinedStatusBytesIgnored(void) {
    FEED(0xF4, 0xF5, 0xF9, 0xFD);

    TEST_ASSERT_EQUAL_size_t(0, recorder.numEvents);
}

void test_sig_MidiParser_undefinedRealtimeWithinMessage(void) {
    FEED(0x90, 0x3C, 0xF9, 0x40, 0xFD, 0x3E, 0x41);

    TEST_ASSERT_EQUAL_size_t(2, recorder.numEvents);
    ASSERT_EVENT(0, EventKind_MESSAGE, 0x90, 0x3C, 0x40);
    ASSERT_EVENT(1, EventKind_MESSAGE, 0x90, 0x3E, 0x41);
}

void test_sig_MidiParser_undefinedSystemCommonCancelsRunningStatus(void) {
    FEED(0x90, 0x3C, 0x40, 0xF4, 0x3E, 0x41);

    TEST_ASSERT_EQUAL_size_t(1, recorder.numEvents);
    ASSERT_EVENT(0, EventKind_MESSAGE, 0x90, 0x3C, 0x40);
}

void test_sig_MidiParser_strayEndOfExclusiveCancelsRunningStatus(void) {
    FEED(0x90, 0x3C, 0x40, 0xF7, 0x3E, 0x41);

    TEST_ASSERT_EQUAL_size_t(1, recorder.numEvents);
    ASSERT_EVENT(0, EventKind_MESSAGE, 0x90, 0x3C, 0x40);
}

void test_sig_MidiParser_resetEndsSysex(void) {
    FEED(0xF0, 0x01, 0x02, 0x03, 0x04, 0x05);

    sig_MidiParser_reset(&parser);

    TEST_ASSERT_EQUAL_size_t(2, recorder.numEvents);
    ASSERT_EVENT(0, EventKind_SYSEX_CHUNK, 0xF0, 0x01, 0x02, 0x03);
    ASSERT_EVENT(1, EventKind_SYSEX_END, 0x04, 0x05);
}

void test_sig_MidiParser_initRejectsNullSysexBuffer(void) {
    enum sig_MidiParser_Status status = sig_MidiParser_init(&parser,
        NULL, SYSEX_BUFFER_SIZE, &recordingCallbacks.callbacks);

    TEST_ASSERT_EQUAL_INT(sig_MidiParser_Status_NULL_BUFFER, status);
}

void test_sig_MidiParser_isNoteOn(void) {
    uint8_t noteOn[] = {0x91, 0x3C, 0x40};
    uint8_t zeroVelocity[] = {0x91, 0x3C, 0x00};
    uint8_t noteOff[] = {0x81, 0x3C, 0x40};

    TEST_ASSERT_TRUE(sig_MidiParser_isNoteOn(noteOn, sizeof(noteOn)));
    TEST_ASSERT_FALSE(sig_MidiParser_isNoteOn(zeroVelocity,
        sizeof(zeroVelocity)));
    TEST_ASSERT_FALSE(sig_MidiParser_isNoteOn(noteOff, sizeof(noteOff)));
}

void test_sig_MidiParser_isNoteOnRequiresThreeBytes(void) {
    uint8_t status[] = {0x90};

    TEST_ASSERT_FALSE(sig_MidiParser_isNoteOn(status, sizeof(status)));
}

void test_sig_MidiParser_isNoteOff(void) {
    uint8_t noteOff[] = {0x81, 0x3C, 0x40};
    uint8_t zeroVelocity[] = {0x91, 0x3C, 0x00};
    uint8_t noteOn[] = {0x91, 0x3C, 0x40};

    TEST_ASSERT_TRUE(sig_MidiParser_isNoteOff(noteOff, sizeof(noteOff)));
    TEST_ASSERT_TRUE(sig_MidiParser_isNoteOff(zeroVelocity,
        sizeof(zeroVelocity)));
    TEST_ASSERT_FALSE(sig_MidiParser_isNoteOff(noteOn, sizeof(noteOn)));
}

void test_sig_MidiParser_isNoteOffRequiresThreeBytes(void) {
    uint8_t status[] = {0x80};

    TEST_ASSERT_FALSE(sig_MidiParser_isNoteOff(status, sizeof(status)));
}

void test_sig_MidiParser_channelMessageSizes(void) {
    FEED(0x80, 0x3C, 0x40, 0xA0, 0x3C, 0x10, 0xD0, 0x11, 0xE0, 0x00, 0x40);

    TEST_ASSERT_EQUAL_size_t(4, recorder.numEvents);
    ASSERT_EVENT(0, EventKind_MESSAGE, 0x80, 0x3C, 0x40);
    ASSERT_EVENT(1, EventKind_MESSAGE, 0xA0, 0x3C, 0x10);
    ASSERT_EVENT(2, EventKind_MESSAGE, 0xD0, 0x11);
    ASSERT_EVENT(3, EventKind_MESSAGE, 0xE0, 0x00, 0x40);
}

void test_sig_MidiParser_statusByteDiscardsPartialMessage(void) {
    FEED(0x90, 0x3C, 0x80, 0x3C, 0x40);

    TEST_ASSERT_EQUAL_size_t(1, recorder.numEvents);
    ASSERT_EVENT(0, EventKind_MESSAGE, 0x80, 0x3C, 0x40);
}

void test_sig_MidiParser_realtimeWithinSystemCommon(void) {
    FEED(0xF2, 0x10, 0xF8, 0x20);

    TEST_ASSERT_EQUAL_size_t(2, recorder.numEvents);
    ASSERT_EVENT(0, EventKind_MESSAGE, 0xF8);
    ASSERT_EVENT(1, EventKind_MESSAGE, 0xF2, 0x10, 0x20);
}

void test_sig_MidiParser_sysexStartEndsSysex(void) {
    FEED(0xF0, 0x01, 0xF0, 0x02, 0xF7);

    TEST_ASSERT_EQUAL_size_t(2, recorder.numEvents);
    ASSERT_EVENT(0, EventKind_SYSEX_END, 0xF0, 0x01);
    ASSERT_EVENT(1, EventKind_SYSEX_END, 0xF0, 0x02, 0xF7);
}

void test_sig_MidiParser_tuneRequestEndsSysex(void) {
    FEED(0xF0, 0x01, 0xF6);

    TEST_ASSERT_EQUAL_size_t(2, recorder.numEvents);
    ASSERT_EVENT(0, EventKind_SYSEX_END, 0xF0, 0x01);
    ASSERT_EVENT(1, EventKind_MESSAGE, 0xF6);
}

void test_sig_MidiParser_undefinedSystemCommonEndsSysex(void) {
    FEED(0xF0, 0x01, 0xF4, 0xF0, 0x02, 0xF5);

    TEST_ASSERT_EQUAL_size_t(2, recorder.numEvents);
    ASSERT_EVENT(0, EventKind_SYSEX_END, 0xF0, 0x01);
    ASSERT_EVENT(1, EventKind_SYSEX_END, 0xF0, 0x02);
}

void test_sig_MidiParser_resetClearsRunningStatus(void) {
    FEED(0x90, 0x3C, 0x40);

    sig_MidiParser_reset(&parser);
    FEED(0x3E, 0x41);

    TEST_ASSERT_EQUAL_size_t(1, recorder.numEvents);
    ASSERT_EVENT(0, EventKind_MESSAGE, 0x90, 0x3C, 0x40);
}

void test_sig_MidiParser_resetDiscardsPartialMessage(void) {
    FEED(0x90, 0x3C);

    sig_MidiParser_reset(&parser);
    FEED(0x40);

    TEST_ASSERT_EQUAL_size_t(0, recorder.numEvents);
}

void test_sig_MidiParser_sysexEndCallbackCanFeedParser(void) {
    initParserWith(recordMessage, recordSysexChunk, recordSysexEndThenFeed,
        SYSEX_BUFFER_SIZE);
    FEED_FROM_NEXT_CALLBACK(0x90, 0x3C);

    FEED(0xF0, 0x01, 0xF7, 0x40);

    TEST_ASSERT_EQUAL_size_t(2, recorder.numEvents);
    ASSERT_EVENT(0, EventKind_SYSEX_END, 0xF0, 0x01, 0xF7);
    ASSERT_EVENT(1, EventKind_MESSAGE, 0x90, 0x3C, 0x40);
}

void test_sig_MidiParser_callbackCanResetParser(void) {
    initParserWith(recordMessageThenReset, recordSysexChunk, recordSysexEnd,
        SYSEX_BUFFER_SIZE);

    FEED(0x90, 0x3C, 0x40, 0x3E, 0x41);

    TEST_ASSERT_EQUAL_size_t(1, recorder.numEvents);
    ASSERT_EVENT(0, EventKind_MESSAGE, 0x90, 0x3C, 0x40);
}

void test_sig_MidiParser_initRejectsEmptySysexBuffer(void) {
    enum sig_MidiParser_Status status = sig_MidiParser_init(&parser,
        sysexBuffer, 0, &recordingCallbacks.callbacks);

    TEST_ASSERT_EQUAL_INT(sig_MidiParser_Status_BUFFER_TOO_SMALL, status);
}

void test_sig_MidiParser_initRejectsNullCallback(void) {
    struct sig_MidiParser_Callbacks incompleteCallbacks[] = {
        {NULL, recordSysexChunk, recordSysexEnd},
        {recordMessage, NULL, recordSysexEnd},
        {recordMessage, recordSysexChunk, NULL}
    };

    for (size_t i = 0; i < sizeof(incompleteCallbacks) /
        sizeof(incompleteCallbacks[0]); i++) {
        enum sig_MidiParser_Status status = sig_MidiParser_init(&parser,
            sysexBuffer, SYSEX_BUFFER_SIZE, &incompleteCallbacks[i]);
        TEST_ASSERT_EQUAL_INT(sig_MidiParser_Status_NULL_CALLBACK, status);
    }
}

void test_sig_MidiParser_initAcceptsNullCallbacks(void) {
    enum sig_MidiParser_Status status = sig_MidiParser_init(&parser,
        sysexBuffer, SYSEX_BUFFER_SIZE, NULL);

    FEED(0x90, 0x3C, 0x40, 0xF8, 0xF0, 0x01, 0x02, 0x03, 0x04, 0xF7);

    TEST_ASSERT_EQUAL_INT(sig_MidiParser_Status_SUCCESS, status);
}

int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_sig_MidiParser_noteOn);
    RUN_TEST(test_sig_MidiParser_runningStatus);
    RUN_TEST(test_sig_MidiParser_runningStatusTwoByteMessages);
    RUN_TEST(test_sig_MidiParser_realtimeWithinMessage);
    RUN_TEST(test_sig_MidiParser_tuneRequestCancelsRunningStatus);
    RUN_TEST(test_sig_MidiParser_sysexCancelsRunningStatus);
    RUN_TEST(test_sig_MidiParser_sysexDiscardsPartialMessage);
    RUN_TEST(test_sig_MidiParser_orphanDataBytesIgnored);
    RUN_TEST(test_sig_MidiParser_sysexChunks);
    RUN_TEST(test_sig_MidiParser_sysexEndOfExclusiveAloneInFinalChunk);
    RUN_TEST(test_sig_MidiParser_sysexBufferOfOneByte);
    RUN_TEST(test_sig_MidiParser_realtimeWithinSysex);
    RUN_TEST(test_sig_MidiParser_realtimeAcrossSysexChunks);
    RUN_TEST(test_sig_MidiParser_undefinedRealtimeWithinSysex);
    RUN_TEST(test_sig_MidiParser_systemResetWithinSysex);
    RUN_TEST(test_sig_MidiParser_systemResetClearsRunningStatus);
    RUN_TEST(test_sig_MidiParser_systemResetDiscardsPartialMessage);
    RUN_TEST(test_sig_MidiParser_statusByteEndsSysex);
    RUN_TEST(test_sig_MidiParser_mtcQuarterFrame);
    RUN_TEST(test_sig_MidiParser_songPositionPointer);
    RUN_TEST(test_sig_MidiParser_songSelectCancelsRunningStatus);
    RUN_TEST(test_sig_MidiParser_systemCommonIsNotRunningStatus);
    RUN_TEST(test_sig_MidiParser_messageCallbackCanFeedParser);
    RUN_TEST(test_sig_MidiParser_tuneRequestCallbackCanFeedParser);
    RUN_TEST(test_sig_MidiParser_sysexChunkCallbackCanFeedParser);
    RUN_TEST(test_sig_MidiParser_statusByteAfterFullSysexChunk);
    RUN_TEST(test_sig_MidiParser_undefinedStatusBytesIgnored);
    RUN_TEST(test_sig_MidiParser_undefinedRealtimeWithinMessage);
    RUN_TEST(test_sig_MidiParser_undefinedSystemCommonCancelsRunningStatus);
    RUN_TEST(test_sig_MidiParser_strayEndOfExclusiveCancelsRunningStatus);
    RUN_TEST(test_sig_MidiParser_resetEndsSysex);
    RUN_TEST(test_sig_MidiParser_initRejectsNullSysexBuffer);
    RUN_TEST(test_sig_MidiParser_isNoteOn);
    RUN_TEST(test_sig_MidiParser_isNoteOnRequiresThreeBytes);
    RUN_TEST(test_sig_MidiParser_isNoteOff);
    RUN_TEST(test_sig_MidiParser_isNoteOffRequiresThreeBytes);
    RUN_TEST(test_sig_MidiParser_channelMessageSizes);
    RUN_TEST(test_sig_MidiParser_statusByteDiscardsPartialMessage);
    RUN_TEST(test_sig_MidiParser_realtimeWithinSystemCommon);
    RUN_TEST(test_sig_MidiParser_sysexStartEndsSysex);
    RUN_TEST(test_sig_MidiParser_tuneRequestEndsSysex);
    RUN_TEST(test_sig_MidiParser_undefinedSystemCommonEndsSysex);
    RUN_TEST(test_sig_MidiParser_resetClearsRunningStatus);
    RUN_TEST(test_sig_MidiParser_resetDiscardsPartialMessage);
    RUN_TEST(test_sig_MidiParser_sysexEndCallbackCanFeedParser);
    RUN_TEST(test_sig_MidiParser_callbackCanResetParser);
    RUN_TEST(test_sig_MidiParser_initRejectsEmptySysexBuffer);
    RUN_TEST(test_sig_MidiParser_initAcceptsNullCallbacks);
    RUN_TEST(test_sig_MidiParser_initRejectsNullCallback);

    return UNITY_END();
}
