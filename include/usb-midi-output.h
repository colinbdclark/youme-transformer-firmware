// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstddef> // size_t
#include <cstdint> // uint8_t

struct USBMidiOutput {
    size_t (*writeStream)(const uint8_t* bytes, size_t size);
    bool (*writePacket)(const uint8_t packet[4]);
    bool (*isConnected)() = alwaysConnected;
    void (*flush)() = skipFlush;

    static bool alwaysConnected() {
        return true;
    }

    static void skipFlush() {}
};
