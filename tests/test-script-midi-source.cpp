// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#include <cstdint> // uint8_t
#include <cstring> // memset
#include <unity.h>
#include "fake-midi-output.h"
#include "midi-merger.h"
#include "script-midi-source.h"

#define SYSEX_CHUNK_SIZE 4

MidiMerger outputs[2];
ScriptMidiSource<SYSEX_CHUNK_SIZE> scriptSource;

void setUp(void) {
    memset(fakes, 0, sizeof(fakes));
    outputs[0] = MidiMerger{{utils::bind<writeFirstFake>()}};
    outputs[1] = MidiMerger{{utils::bind<writeSecondFake>()}};
    scriptSource.init(1, &outputs[0]);
}

void tearDown(void) {}

void test_ScriptMidiSource_writesMessagesOnlyToItsOutput(void) {
    const uint8_t bytes[] = {0x90, 0x3C, 0x40, 0x3E, 0x40, 0xF8};

    scriptSource.write(bytes, sizeof(bytes));

    ASSERT_OUTPUT(0, 0x90, 0x3C, 0x40, 0x90, 0x3E, 0x40, 0xF8);
    TEST_ASSERT_EQUAL_size_t(0, fakes[1].size);
}

int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_ScriptMidiSource_writesMessagesOnlyToItsOutput);

    return UNITY_END();
}
