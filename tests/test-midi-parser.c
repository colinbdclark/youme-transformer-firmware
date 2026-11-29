#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <unity.h>
#include "midi-parser.h"

#define MESSAGE_BUFFER_SIZE 3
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

struct sig_MidiParser parser;
uint8_t messageBuffer[MESSAGE_BUFFER_SIZE];
uint8_t sysexBuffer[MAX_EVENT_SIZE];
struct Recorder recorder;

static void record(void* userData, enum EventKind kind,
    uint8_t* bytes, size_t size) {
    struct Recorder* self = (struct Recorder*) userData;
    TEST_ASSERT_LESS_THAN_size_t(MAX_EVENTS, self->numEvents);
    TEST_ASSERT_LESS_OR_EQUAL_size_t(MAX_EVENT_SIZE, size);

    struct Event* event = &self->events[self->numEvents];
    event->kind = kind;
    memcpy(event->bytes, bytes, size);
    event->size = size;
    self->numEvents++;
}

static void recordMessage(uint8_t* message, size_t size, void* userData) {
    record(userData, EventKind_MESSAGE, message, size);
}

static void recordSysexChunk(uint8_t* sysexData, size_t size,
    void* userData) {
    record(userData, EventKind_SYSEX_CHUNK, sysexData, size);
}

static void recordSysexEnd(uint8_t* sysexData, size_t size,
    void* userData) {
    record(userData, EventKind_SYSEX_END, sysexData, size);
}

static void initParser(size_t sysexBufferSize) {
    memset(&recorder, 0, sizeof(recorder));
    enum sig_MidiParser_Status status = sig_MidiParser_init(&parser,
        messageBuffer, MESSAGE_BUFFER_SIZE,
        sysexBuffer, sysexBufferSize,
        recordMessage, recordSysexChunk, recordSysexEnd,
        &recorder);
    TEST_ASSERT_EQUAL_INT(sig_MidiParser_Status_SUCCESS, status);
}

static void assertEvent(size_t index, enum EventKind kind,
    uint8_t* bytes, size_t size) {
    TEST_ASSERT_LESS_THAN_size_t(recorder.numEvents, index);

    struct Event* event = &recorder.events[index];
    TEST_ASSERT_EQUAL_INT(kind, event->kind);
    TEST_ASSERT_EQUAL_size_t(size, event->size);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(bytes, event->bytes, size);
}

#define FEED(...) do { \
    uint8_t bytes[] = {__VA_ARGS__}; \
    sig_MidiParser_feedBytes(&parser, bytes, sizeof(bytes)); \
} while (0)

#define ASSERT_EVENT(index, kind, ...) do { \
    uint8_t expected[] = {__VA_ARGS__}; \
    assertEvent((index), (kind), expected, sizeof(expected)); \
} while (0)

void setUp(void) {
    initParser(SYSEX_BUFFER_SIZE);
}

void tearDown(void) {}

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

void test_sig_MidiParser_statusByteEndsSysex(void) {
    FEED(0xF0, 0x01, 0x02, 0x90, 0x3C, 0x40);

    TEST_ASSERT_EQUAL_size_t(2, recorder.numEvents);
    ASSERT_EVENT(0, EventKind_SYSEX_END, 0xF0, 0x01, 0x02);
    ASSERT_EVENT(1, EventKind_MESSAGE, 0x90, 0x3C, 0x40);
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
    RUN_TEST(test_sig_MidiParser_statusByteEndsSysex);

    return UNITY_END();
}
