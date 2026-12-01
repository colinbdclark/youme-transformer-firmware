// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#include <cstdint> // uint8_t
#include <unity.h>
#include "usb-midi-packet.h"

#define ASSERT_MIDI_SIZE(expected, ...) do { \
    const uint8_t packet[4] = {__VA_ARGS__}; \
    TEST_ASSERT_EQUAL_size_t((expected), USBMidiPacket::midiSize(packet)); \
} while (0)

void setUp(void) {}

void tearDown(void) {}

void test_USBMidiPacket_channelMessage(void) {
    ASSERT_MIDI_SIZE(3, 0x09, 0x90, 0x3C, 0x40);
}

void test_USBMidiPacket_sysexPackets(void) {
    ASSERT_MIDI_SIZE(3, 0x04, 0xF0, 0x01, 0x02);
    ASSERT_MIDI_SIZE(3, 0x04, 0x03, 0x04, 0x05);
    ASSERT_MIDI_SIZE(1, 0x05, 0xF7, 0x00, 0x00);
    ASSERT_MIDI_SIZE(2, 0x06, 0x06, 0xF7, 0x00);
    ASSERT_MIDI_SIZE(3, 0x07, 0x06, 0x07, 0xF7);
}

void test_USBMidiPacket_reservedPacket(void) {
    ASSERT_MIDI_SIZE(0, 0x00, 0x00, 0x00, 0x00);
    ASSERT_MIDI_SIZE(0, 0x01, 0x12, 0x34, 0x56);
}

void test_USBMidiPacket_cable(void) {
    const uint8_t packet[4] = {0x29, 0x90, 0x3C, 0x40};

    TEST_ASSERT_EQUAL_UINT8(2, USBMidiPacket::cable(packet));
}

void test_USBMidiPacket_twoByteChannelMessage(void) {
    ASSERT_MIDI_SIZE(2, 0x0C, 0xC0, 0x05, 0x00);
}

void test_USBMidiPacket_systemCommonMessages(void) {
    ASSERT_MIDI_SIZE(2, 0x02, 0xF1, 0x35, 0x00);
    ASSERT_MIDI_SIZE(3, 0x03, 0xF2, 0x10, 0x20);
    ASSERT_MIDI_SIZE(1, 0x05, 0xF6, 0x00, 0x00);
}

void test_USBMidiPacket_realtimeMessages(void) {
    ASSERT_MIDI_SIZE(1, 0x0F, 0xF8, 0x00, 0x00);
    ASSERT_MIDI_SIZE(1, 0x05, 0xFA, 0x00, 0x00);
}

void test_USBMidiPacket_usesStatusForWrongCodeIndex(void) {
    ASSERT_MIDI_SIZE(3, 0x00, 0x90, 0x3C, 0x40);
    ASSERT_MIDI_SIZE(2, 0x09, 0xC0, 0x05, 0x00);
}

int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_USBMidiPacket_channelMessage);
    RUN_TEST(test_USBMidiPacket_sysexPackets);
    RUN_TEST(test_USBMidiPacket_reservedPacket);
    RUN_TEST(test_USBMidiPacket_cable);
    RUN_TEST(test_USBMidiPacket_twoByteChannelMessage);
    RUN_TEST(test_USBMidiPacket_systemCommonMessages);
    RUN_TEST(test_USBMidiPacket_realtimeMessages);
    RUN_TEST(test_USBMidiPacket_usesStatusForWrongCodeIndex);

    return UNITY_END();
}
