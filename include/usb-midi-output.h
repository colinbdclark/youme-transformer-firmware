// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstddef> // size_t
#include <cstdint> // uint8_t
#include "utils/callback.hpp"

struct USBMidiOutput {
    utils::Callback<size_t(const uint8_t* bytes, size_t size)> writeStream;
    utils::Callback<bool(const uint8_t packet[4])> writePacket;
    utils::Callback<bool()> isConnected = utils::bind<alwaysConnected>();
    utils::Callback<void()> flush = {};

    static bool alwaysConnected() {
        return true;
    }
};
