// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstdint> // uint8_t, uint32_t
#include <cstring> // size_t, memset

template <size_t LOG_BUFFER_SIZE>
struct MIDILogger {
    uint8_t midiLog[LOG_BUFFER_SIZE] = {0};
    size_t midiLogWriteIdx = 0;

    void init() {
        midiLogWriteIdx = 0;
        memset(midiLog, 0, LOG_BUFFER_SIZE);
    }

    void write(uint8_t* buffer, uint32_t numBytes) {
        if (midiLogWriteIdx + numBytes > LOG_BUFFER_SIZE) {
            return;
        }

        for (uint32_t i = 0; i < numBytes; ++i) {
            midiLog[midiLogWriteIdx++] = buffer[i];
        }
    }
};
