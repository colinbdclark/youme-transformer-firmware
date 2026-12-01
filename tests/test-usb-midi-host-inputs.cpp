// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#include <cstddef> // size_t
#include <cstdint> // uint8_t
#include <cstring> // memset
#include <unity.h>
#include "signaletic-midi-parser.h"
#include "fake-midi-output.h"
#include "midi-merger.h"
#include "midi-receiver.h"
#include "midi-source.h"
#include "usb-midi-host-inputs.h"

#define SYSEX_CHUNK_SIZE 4
#define TEST_NUM_DEVICES 2
#define TEST_NUM_CABLES 3

MidiMerger mergerA;
MidiMerger mergerB;
USBMidiHostInputs<TEST_NUM_DEVICES, TEST_NUM_CABLES> hostInputs;
uint8_t sysexBuffers[2][SYSEX_CHUNK_SIZE];
sig_MidiParser parsers[2];

#define FEED(parserIndex, ...) do { \
    const uint8_t bytes[] = {__VA_ARGS__}; \
    sig_MidiParser_feedBytes(&parsers[parserIndex], bytes, sizeof(bytes)); \
} while (0)

void setUp(void) {
    memset(fakes, 0, sizeof(fakes));
    memset(&heard, 0, sizeof(heard));
    mergerA = MidiMerger{{writeFirstFake}};
    mergerB = MidiMerger{{writeSecondFake}};
    hostInputs.init(MidiSource{10, {&mergerA, &mergerB}, hear});

    enum sig_MidiParser_Status statusA = sig_MidiParser_init(&parsers[0],
        sysexBuffers[0], sizeof(sysexBuffers[0]), hostInputs.receivers[0][0]);
    TEST_ASSERT_EQUAL_INT(sig_MidiParser_Status_SUCCESS, statusA);
    enum sig_MidiParser_Status statusB = sig_MidiParser_init(&parsers[1],
        sysexBuffers[1], sizeof(sysexBuffers[1]), hostInputs.receivers[1][2]);
    TEST_ASSERT_EQUAL_INT(sig_MidiParser_Status_SUCCESS, statusB);
}

void tearDown(void) {}

void test_USBMidiHostInputs_routesParsedMidiToConfiguredDestinations(void) {
    FEED(1, 0x90, 0x3C, 0x40);

    ASSERT_OUTPUT(0, 0x90, 0x3C, 0x40);
    ASSERT_OUTPUT(1, 0x90, 0x3C, 0x40);
}

void test_USBMidiHostInputs_routesMidiFromEveryReceiver(void) {
    uint8_t note = 0;
    for (size_t device = 0; device < TEST_NUM_DEVICES; device++) {
        for (size_t cable = 0; cable < TEST_NUM_CABLES; cable++) {
            MidiReceiver* receiver = hostInputs.receivers[device][cable];
            const uint8_t message[] = {0x90, note, 0x40};
            receiver->onMessage(receiver, message, sizeof(message));
            note++;
        }
    }

    ASSERT_OUTPUT(0, 0x90, 0, 0x40, 0x90, 1, 0x40, 0x90, 2, 0x40,
        0x90, 3, 0x40, 0x90, 4, 0x40, 0x90, 5, 0x40);
}

void test_USBMidiHostInputs_treatsEachInputAsADistinctSource(void) {
    FEED(0, 0xF0, 0x01, 0x02, 0x03, 0x04);
    FEED(1, 0x90, 0x3C, 0x40);
    FEED(0, 0xF7);

    ASSERT_OUTPUT(0, 0xF0, 0x01, 0x02, 0x03, 0x04, 0xF7, 0x90, 0x3C, 0x40);
    ASSERT_OUTPUT(1, 0xF0, 0x01, 0x02, 0x03, 0x04, 0xF7, 0x90, 0x3C, 0x40);
}

void test_USBMidiHostInputs_keepsConfiguredMessageCallback(void) {
    FEED(0, 0x90, 0x3C, 0x40);
    FEED(1, 0x80, 0x3C, 0x40);

    ASSERT_HEARD(0x90, 0x3C, 0x40, 0x80, 0x3C, 0x40);
}

int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_USBMidiHostInputs_routesParsedMidiToConfiguredDestinations);
    RUN_TEST(test_USBMidiHostInputs_routesMidiFromEveryReceiver);
    RUN_TEST(test_USBMidiHostInputs_treatsEachInputAsADistinctSource);
    RUN_TEST(test_USBMidiHostInputs_keepsConfiguredMessageCallback);

    return UNITY_END();
}
