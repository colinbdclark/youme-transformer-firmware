// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#include <cstdint> // uint8_t, SIZE_MAX
#include <cstring> // size_t, memcpy, memset
#include <unity.h>
#include "usb-midi-writer.h"

#define MAX_WRITES 8
#define MAX_WRITE_SIZE 16

struct Write {
    bool isPacket;
    uint8_t bytes[MAX_WRITE_SIZE];
    size_t size;
};

struct FakeOutput {
    Write writes[MAX_WRITES];
    size_t numWrites;
    size_t streamSpace;
    bool acceptsPackets;
    bool isConnected;
    size_t numFlushes;
};

FakeOutput fake;

static void recordWrite(bool isPacket, const uint8_t* bytes, size_t size) {
    TEST_ASSERT_LESS_THAN_size_t(MAX_WRITES, fake.numWrites);
    TEST_ASSERT_LESS_OR_EQUAL_size_t(MAX_WRITE_SIZE, size);

    Write* write = &fake.writes[fake.numWrites];
    write->isPacket = isPacket;
    memcpy(write->bytes, bytes, size);
    write->size = size;
    fake.numWrites++;
}

static size_t writeStream(const uint8_t* bytes, size_t size) {
    size_t accepted = size < fake.streamSpace ? size : fake.streamSpace;
    recordWrite(false, bytes, accepted);
    return accepted;
}

static bool writePacket(const uint8_t packet[4]) {
    if (!fake.acceptsPackets) {
        return false;
    }

    recordWrite(true, packet, 4);
    return true;
}

static bool isConnected() {
    return fake.isConnected;
}

static void flush() {
    fake.numFlushes++;
}

USBMidiWriter writer = {{utils::bind<writeStream>(), utils::bind<writePacket>(),
    utils::bind<isConnected>(), utils::bind<flush>()}};

static void assertWrite(size_t index, bool isPacket, const uint8_t* bytes,
    size_t size) {
    TEST_ASSERT_LESS_THAN_size_t(fake.numWrites, index);

    Write* write = &fake.writes[index];
    TEST_ASSERT_EQUAL(isPacket, write->isPacket);
    TEST_ASSERT_EQUAL_size_t(size, write->size);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(bytes, write->bytes, size);
}

#define WRITE(...) [&]() { \
    const uint8_t bytes[] = {__VA_ARGS__}; \
    return writer.write(bytes, sizeof(bytes)); \
}()

#define ASSERT_STREAM_WRITE(index, ...) do { \
    const uint8_t expected[] = {__VA_ARGS__}; \
    assertWrite((index), false, expected, sizeof(expected)); \
} while (0)

#define ASSERT_PACKET_WRITE(index, ...) do { \
    const uint8_t expected[] = {__VA_ARGS__}; \
    assertWrite((index), true, expected, sizeof(expected)); \
} while (0)

void setUp(void) {
    memset(&fake, 0, sizeof(fake));
    fake.streamSpace = SIZE_MAX;
    fake.acceptsPackets = true;
    fake.isConnected = true;
}

void tearDown(void) {}

void test_USBMidiWriter_writesMessageToStream(void) {
    size_t numWritten = WRITE(0x90, 0x3C, 0x40);

    TEST_ASSERT_EQUAL_size_t(3, numWritten);
    TEST_ASSERT_EQUAL_size_t(1, fake.numWrites);
    ASSERT_STREAM_WRITE(0, 0x90, 0x3C, 0x40);
}

void test_USBMidiWriter_writesRealtimeBytesAsPackets(void) {
    size_t numWritten = WRITE(0xF8, 0xFE);

    TEST_ASSERT_EQUAL_size_t(2, numWritten);
    TEST_ASSERT_EQUAL_size_t(2, fake.numWrites);
    ASSERT_PACKET_WRITE(0, 0x0F, 0xF8, 0x00, 0x00);
    ASSERT_PACKET_WRITE(1, 0x0F, 0xFE, 0x00, 0x00);
}

void test_USBMidiWriter_writesRealtimeByteWithinSysexAsPacket(void) {
    size_t numWritten = WRITE(0xF0, 0x01, 0xF8, 0x02, 0xF7);

    TEST_ASSERT_EQUAL_size_t(5, numWritten);
    TEST_ASSERT_EQUAL_size_t(3, fake.numWrites);
    ASSERT_STREAM_WRITE(0, 0xF0, 0x01);
    ASSERT_PACKET_WRITE(1, 0x0F, 0xF8, 0x00, 0x00);
    ASSERT_STREAM_WRITE(2, 0x02, 0xF7);
}

void test_USBMidiWriter_stopsWhenStreamIsFull(void) {
    fake.streamSpace = 1;

    size_t numWritten = WRITE(0xF0, 0x01, 0xF8, 0x02);

    TEST_ASSERT_EQUAL_size_t(1, numWritten);
    TEST_ASSERT_EQUAL_size_t(1, fake.numWrites);
    ASSERT_STREAM_WRITE(0, 0xF0);
}

void test_USBMidiWriter_stopsWhenPacketIsRejected(void) {
    fake.acceptsPackets = false;

    size_t numWritten = WRITE(0xF8, 0x90, 0x3C, 0x40);

    TEST_ASSERT_EQUAL_size_t(0, numWritten);
    TEST_ASSERT_EQUAL_size_t(0, fake.numWrites);
}

void test_USBMidiWriter_discardsBytesWhenNotConnected(void) {
    fake.isConnected = false;

    size_t numWritten = WRITE(0x90, 0x3C, 0x40, 0xF8);

    TEST_ASSERT_EQUAL_size_t(4, numWritten);
    TEST_ASSERT_EQUAL_size_t(0, fake.numWrites);
}

void test_USBMidiWriter_flushesAfterWriting(void) {
    WRITE(0x90, 0x3C, 0x40);

    TEST_ASSERT_EQUAL_size_t(1, fake.numFlushes);
}

void test_USBMidiWriter_defaultsToConnectedWithoutFlush(void) {
    USBMidiWriter writerWithDefaults = {{utils::bind<writeStream>(),
        utils::bind<writePacket>()}};
    const uint8_t bytes[] = {0x90, 0x3C, 0x40};

    size_t numWritten = writerWithDefaults.write(bytes, sizeof(bytes));

    TEST_ASSERT_EQUAL_size_t(sizeof(bytes), numWritten);
    ASSERT_STREAM_WRITE(0, 0x90, 0x3C, 0x40);
}

int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_USBMidiWriter_writesMessageToStream);
    RUN_TEST(test_USBMidiWriter_writesRealtimeBytesAsPackets);
    RUN_TEST(test_USBMidiWriter_writesRealtimeByteWithinSysexAsPacket);
    RUN_TEST(test_USBMidiWriter_stopsWhenStreamIsFull);
    RUN_TEST(test_USBMidiWriter_stopsWhenPacketIsRejected);
    RUN_TEST(test_USBMidiWriter_discardsBytesWhenNotConnected);
    RUN_TEST(test_USBMidiWriter_flushesAfterWriting);
    RUN_TEST(test_USBMidiWriter_defaultsToConnectedWithoutFlush);

    return UNITY_END();
}
