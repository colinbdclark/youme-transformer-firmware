// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstddef> // size_t
#include <cstdint> // uint32_t
#include "tusb.h"

struct USBSerialTerminal {
    static bool isConnected() {
        return tud_cdc_connected();
    }

    static size_t write(const char* text, size_t size) {
        uint32_t written = tud_cdc_write(text, (uint32_t) size);
        tud_cdc_write_flush();
        return written;
    }
};
