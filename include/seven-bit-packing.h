// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstddef> // size_t
#include <cstdint> // uint8_t
#include <optional> // nullopt
#include "utils/result.hpp"

struct SevenBitPacking {
    static constexpr size_t GROUP_SIZE = 7;

    enum class UnpackStatus {
        Ok,
        EightBitByte,
        GroupWithoutBytes,
        TooLarge
    };

    static constexpr size_t packedSize(size_t size) {
        return size + (size + GROUP_SIZE - 1) / GROUP_SIZE;
    }

    static size_t pack(const uint8_t* data, size_t size, uint8_t* packed) {
        size_t numPacked = 0;
        for (size_t start = 0; start < size; start += GROUP_SIZE) {
            size_t groupSize = size - start < GROUP_SIZE ?
                size - start : GROUP_SIZE;
            uint8_t highBits = 0;
            for (size_t i = 0; i < groupSize; i++) {
                highBits = (uint8_t) (highBits | ((data[start + i] >> 7) << i));
            }

            packed[numPacked++] = highBits;
            for (size_t i = 0; i < groupSize; i++) {
                packed[numPacked++] = data[start + i] & 0x7F;
            }
        }

        return numPacked;
    }

    static utils::Result<size_t, UnpackStatus> unpack(const uint8_t* packed,
        size_t size, uint8_t* data, size_t maxSize) {
        size_t numGroups = (size + GROUP_SIZE) / (GROUP_SIZE + 1);
        if (size % (GROUP_SIZE + 1) == 1) {
            return {std::nullopt, UnpackStatus::GroupWithoutBytes};
        }

        if (size - numGroups > maxSize) {
            return {std::nullopt, UnpackStatus::TooLarge};
        }

        for (size_t i = 0; i < size; i++) {
            if (packed[i] > 0x7F) {
                return {std::nullopt, UnpackStatus::EightBitByte};
            }
        }

        size_t numUnpacked = 0;
        for (size_t start = 0; start < size; start += GROUP_SIZE + 1) {
            uint8_t highBits = packed[start];
            size_t groupSize = size - start - 1 < GROUP_SIZE ?
                size - start - 1 : GROUP_SIZE;
            for (size_t i = 0; i < groupSize; i++) {
                data[numUnpacked++] = (uint8_t) (packed[start + 1 + i] |
                    (((highBits >> i) & 1) << 7));
            }
        }

        return {numUnpacked, UnpackStatus::Ok};
    }
};
