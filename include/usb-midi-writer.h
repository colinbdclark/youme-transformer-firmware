// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstddef> // size_t
#include <cstdint> // uint8_t
#include "usb-midi-output.h"

struct USBMidiWriter {
    // The header byte of a USB MIDI 1.0 event packet that contains a single byte on cable 0.
    static constexpr uint8_t SINGLE_BYTE_PACKET_HEADER = 0x0F;

    USBMidiOutput output;

    static bool isRealtime(uint8_t byte) {
        return byte >= 0xF8;
    }

    static size_t countNonRealtimeBytes(const uint8_t* bytes, size_t size) {
        size_t count = 0;
        while (count < size && !isRealtime(bytes[count])) {
            count++;
        }

        return count;
    }

    /**
     * Writes MIDI bytes to a USB MIDI output.
     *
     * TinyUSB erroneously writes a realtime byte during an in-progress SysEx stream
     * into a SysEx packet. To avoid this, realtime bytes are sent in their own packets.
     *
     * @return the number of bytes, from the start of bytes, that were written
     */
    size_t write(const uint8_t* bytes, size_t size) {
        if (!output.isConnected()) {
            // The output isn't connected, so discard the bytes.
            // Without discarding, they would remain queued until the output is connected.
            return size;
        }

        size_t numWritten = 0;

        while (numWritten < size) {
            const uint8_t* unwritten = bytes + numWritten;
            size_t numUnwritten = size - numWritten;

            if (isRealtime(unwritten[0])) {
                if (!writeRealtimePacket(unwritten[0])) {
                    break;
                }

                numWritten++;
                continue;
            }

            size_t runSize = countNonRealtimeBytes(unwritten, numUnwritten);
            size_t runWritten = output.writeStream(unwritten, runSize);
            numWritten += runWritten;

            if (runWritten < runSize) {
                break;
            }
        }

        output.flush();

        return numWritten;
    }

    [[nodiscard]] bool writeRealtimePacket(uint8_t byte) {
        const uint8_t packet[4] = {SINGLE_BYTE_PACKET_HEADER, byte, 0, 0};
        return output.writePacket(packet);
    }
};
