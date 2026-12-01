// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstdint> // uint8_t
#include <unity.h>
#include "signaletic-midi-parser.h"

#define SYSEX_CHUNK_SIZE 4

uint8_t sysexBuffer[SYSEX_CHUNK_SIZE];
sig_MidiParser parser;

inline void initParser(sig_MidiParser_Callbacks* receiver) {
    enum sig_MidiParser_Status status = sig_MidiParser_init(&parser,
        sysexBuffer, sizeof(sysexBuffer), receiver);
    TEST_ASSERT_EQUAL_INT(sig_MidiParser_Status_SUCCESS, status);
}

#define FEED(...) do { \
    const uint8_t bytes[] = {__VA_ARGS__}; \
    sig_MidiParser_feedBytes(&parser, bytes, sizeof(bytes)); \
} while (0)
