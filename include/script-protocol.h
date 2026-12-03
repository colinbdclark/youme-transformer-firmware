// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstddef> // size_t
#include <cstdint> // uint8_t, uint32_t
#include <cstring> // memcmp, memcpy
#include <optional> // optional, nullopt
#include "seven-bit-packing.h"
#include "utils/result.hpp"

struct ScriptProtocol {
    static constexpr uint8_t START_OF_EXCLUSIVE = 0xF0;
    static constexpr uint8_t END_OF_EXCLUSIVE = 0xF7;
    static constexpr uint8_t DEVICE_ID[] = {0x7D, 0x59, 0x4D};
    static constexpr uint8_t VERSION = 0x01;
    static constexpr size_t MAX_PAYLOAD_SIZE = 256;
    static constexpr size_t HEADER_SIZE = 1 + sizeof(DEVICE_ID) + 1;
    static constexpr size_t MAX_MESSAGE_SIZE = HEADER_SIZE + 1 +
        SevenBitPacking::packedSize(MAX_PAYLOAD_SIZE) + 1;

    enum Command : uint8_t {
        BEGIN = 0x01,
        DATA = 0x02,
        END = 0x03
    };

    enum Status : uint8_t {
        SUCCESS = 0x00,
        UNSUPPORTED = 0x01,
        OUT_OF_ORDER = 0x02,
        TOO_LARGE = 0x03,
        CHECKSUM_MISMATCH = 0x04,
        LOAD_FAILED = 0x05,
        WRITE_FAILED = 0x06
    };

    enum class ReadStatus {
        Ok,
        NotForThisDevice,
        Incomplete,
        UnsupportedVersion,
        InvalidPayload
    };

    struct Message {
        uint8_t command;
        size_t payloadSize;
    };

    static size_t buildMessage(uint8_t command, const uint8_t* payload,
        size_t size, uint8_t* message) {
        message[0] = START_OF_EXCLUSIVE;
        memcpy(message + 1, DEVICE_ID, sizeof(DEVICE_ID));
        message[HEADER_SIZE - 1] = VERSION;
        message[HEADER_SIZE] = command;
        size_t packedSize = SevenBitPacking::pack(payload, size,
            message + HEADER_SIZE + 1);
        message[HEADER_SIZE + 1 + packedSize] = END_OF_EXCLUSIVE;
        return HEADER_SIZE + packedSize + 2;
    }

    // The payload buffer must have room for MAX_PAYLOAD_SIZE bytes.
    static utils::Result<Message, ReadStatus> readMessage(
        const uint8_t* message, size_t size, uint8_t* payload) {
        if (size < HEADER_SIZE + 2 || message[size - 1] != END_OF_EXCLUSIVE) {
            return {std::nullopt, ReadStatus::Incomplete};
        }

        if (!isForThisDevice(message)) {
            return {std::nullopt, ReadStatus::NotForThisDevice};
        }

        uint8_t command = message[HEADER_SIZE];
        if (message[HEADER_SIZE - 1] != VERSION) {
            return {Message{command, 0}, ReadStatus::UnsupportedVersion};
        }

        std::optional<size_t> payloadSize = SevenBitPacking::unpack(
            message + HEADER_SIZE + 1, size - HEADER_SIZE - 2, payload,
            MAX_PAYLOAD_SIZE).value;
        if (!payloadSize) {
            return {Message{command, 0}, ReadStatus::InvalidPayload};
        }

        return {Message{command, *payloadSize}, ReadStatus::Ok};
    }

    static void writeUint32(uint32_t value, uint8_t* bytes) {
        for (size_t i = 0; i < 4; i++) {
            bytes[i] = (uint8_t) (value >> (8 * i));
        }
    }

    static uint32_t readUint32(const uint8_t* bytes) {
        uint32_t value = 0;
        for (size_t i = 0; i < 4; i++) {
            value |= (uint32_t) bytes[i] << (8 * i);
        }

        return value;
    }

    static bool isForThisDevice(const uint8_t* message) {
        return message[0] == START_OF_EXCLUSIVE &&
            memcmp(message + 1, DEVICE_ID, sizeof(DEVICE_ID)) == 0;
    }
};
