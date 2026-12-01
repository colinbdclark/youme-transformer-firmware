// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstdint> // uint8_t
#include <cstring> // size_t, memcpy
#include <unity.h>

#define FAKE_MIDI_OUTPUT_SIZE 64

struct FakeMidiOutput {
    uint8_t bytes[FAKE_MIDI_OUTPUT_SIZE];
    size_t size;
};

FakeMidiOutput fakes[2];
FakeMidiOutput heard;

inline size_t writeToFake(FakeMidiOutput* fake, const uint8_t* bytes,
    size_t size) {
    TEST_ASSERT_LESS_OR_EQUAL_size_t(FAKE_MIDI_OUTPUT_SIZE, fake->size + size);

    memcpy(fake->bytes + fake->size, bytes, size);
    fake->size += size;
    return size;
}

inline size_t writeFirstFake(const uint8_t* bytes, size_t size) {
    return writeToFake(&fakes[0], bytes, size);
}

inline size_t writeSecondFake(const uint8_t* bytes, size_t size) {
    return writeToFake(&fakes[1], bytes, size);
}

inline void hear(const uint8_t* message, size_t size) {
    writeToFake(&heard, message, size);
}

inline void assertOutput(size_t index, const uint8_t* expected, size_t size) {
    TEST_ASSERT_EQUAL_size_t(size, fakes[index].size);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, fakes[index].bytes, size);
}

#define ASSERT_OUTPUT(index, ...) do { \
    const uint8_t expected[] = {__VA_ARGS__}; \
    assertOutput((index), expected, sizeof(expected)); \
} while (0)

#define ASSERT_HEARD(...) do { \
    const uint8_t expected[] = {__VA_ARGS__}; \
    TEST_ASSERT_EQUAL_size_t(sizeof(expected), heard.size); \
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, heard.bytes, sizeof(expected)); \
} while (0)
