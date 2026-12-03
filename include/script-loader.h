// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstddef> // size_t
#include <cstdint> // uint8_t
#include <cstring> // memcpy
#include <optional> // optional, nullopt
#include "midi-stream.h"
#include "script-partition-writer.h"
#include "script-protocol.h"
#include "script-runner.h"
#include "script-startup.h"
#include "seven-bit-packing.h"
#include "stored-script.h"
#include "tread.hpp"
#include "utils/result.hpp"

struct ScriptLoader {
    static constexpr size_t MAX_SOURCE_SIZE = StoredScript::MAX_RECORD_SIZE - 1;
    static constexpr size_t NUMBER_SIZE = 4;
    static constexpr size_t REPLY_SIZE = ScriptProtocol::HEADER_SIZE + 1 +
        SevenBitPacking::packedSize(1) + 1;

    StoredScript* storedScript = nullptr;
    ScriptPartitionWriter partition = {};
    ScriptRunner runner = {};
    ScriptStartup* startup = nullptr;
    MidiStream replies = {};
    std::optional<size_t> sourceLength;
    size_t numReceived = 0;
    uint8_t payload[ScriptProtocol::MAX_PAYLOAD_SIZE] = {};
    uint8_t requestBytes[ScriptProtocol::MAX_MESSAGE_SIZE] = {};
    size_t numRequestBytes = 0;
    bool isRequestTooLong = false;

    ScriptLoader() = default;
    ScriptLoader(const ScriptLoader&) = delete;

    void init(StoredScript& script, ScriptPartitionWriter scriptPartition,
        ScriptRunner scriptRunner, ScriptStartup& scriptStartup,
        MidiStream replyStream) {
        storedScript = &script;
        partition = scriptPartition;
        runner = scriptRunner;
        startup = &scriptStartup;
        replies = replyStream;
        sourceLength = std::nullopt;
        numReceived = 0;
        numRequestBytes = 0;
        isRequestTooLong = false;
    }

    void receiveSysex(const uint8_t* bytes, size_t size) {
        for (size_t i = 0; i < size; i++) {
            addRequestByte(bytes[i]);
        }
    }

    void addRequestByte(uint8_t byte) {
        if (byte == ScriptProtocol::START_OF_EXCLUSIVE) {
            numRequestBytes = 0;
            isRequestTooLong = false;
        }

        if (isRequestTooLong) {
            return;
        }

        if (numRequestBytes == ScriptProtocol::MAX_MESSAGE_SIZE) {
            isRequestTooLong = true;
            return;
        }

        requestBytes[numRequestBytes++] = byte;
        if (byte == ScriptProtocol::END_OF_EXCLUSIVE) {
            receive(requestBytes, numRequestBytes);
            numRequestBytes = 0;
        }
    }

    void receive(const uint8_t* message, size_t size) {
        utils::Result<ScriptProtocol::Message, ScriptProtocol::ReadStatus>
            request = ScriptProtocol::readMessage(message, size, payload);
        if (request.value) {
            reply(request.value->command, respond(request));
        }
    }

    [[nodiscard]] ScriptProtocol::Status respond(const utils::Result<
        ScriptProtocol::Message, ScriptProtocol::ReadStatus>& request) {
        if (request.status != ScriptProtocol::ReadStatus::Ok) {
            return ScriptProtocol::UNSUPPORTED;
        }

        const ScriptProtocol::Message& message = *request.value;
        switch (message.command) {
            case ScriptProtocol::BEGIN:
                return begin(message.payloadSize);
            case ScriptProtocol::DATA:
                return addData(message.payloadSize);
            case ScriptProtocol::END:
                return end(message.payloadSize);
        }

        return ScriptProtocol::UNSUPPORTED;
    }

    [[nodiscard]] ScriptProtocol::Status begin(size_t size) {
        if (size != NUMBER_SIZE) {
            return ScriptProtocol::UNSUPPORTED;
        }

        size_t length = ScriptProtocol::readUint32(payload);
        if (length > MAX_SOURCE_SIZE) {
            sourceLength = std::nullopt;
            return ScriptProtocol::TOO_LARGE;
        }

        sourceLength = length;
        numReceived = 0;
        storedScript->record[0] = StoredScript::FORMAT_VERSION;
        return ScriptProtocol::SUCCESS;
    }

    [[nodiscard]] ScriptProtocol::Status addData(size_t size) {
        if (!sourceLength || numReceived + size > *sourceLength) {
            return ScriptProtocol::OUT_OF_ORDER;
        }

        memcpy(storedScript->record + 1 + numReceived, payload, size);
        numReceived += size;
        return ScriptProtocol::SUCCESS;
    }

    [[nodiscard]] ScriptProtocol::Status end(size_t size) {
        if (size != NUMBER_SIZE) {
            return ScriptProtocol::UNSUPPORTED;
        }

        if (!sourceLength || numReceived != *sourceLength) {
            return ScriptProtocol::OUT_OF_ORDER;
        }

        size_t length = *sourceLength;
        sourceLength = std::nullopt;
        if (Tread::calculateCRC32(storedScript->record + 1, length) !=
            ScriptProtocol::readUint32(payload)) {
            return ScriptProtocol::CHECKSUM_MISMATCH;
        }

        if (length == 0) {
            return storeEmptyScript();
        }

        return runAndStoreScript(length);
    }

    [[nodiscard]] ScriptProtocol::Status storeEmptyScript() {
        if (partition.write(storedScript->record, 1) !=
            Tread::Status::Success) {
            return ScriptProtocol::WRITE_FAILED;
        }

        (void) startup->run(Tread::Status::Success);
        return ScriptProtocol::SUCCESS;
    }

    [[nodiscard]] ScriptProtocol::Status runAndStoreScript(size_t length) {
        uint8_t* record = storedScript->record;
        record[1 + length] = 0;
        if (!runner.run((const char*) record + 1, length,
            ScriptStartup::STORED_SCRIPT_NAME)) {
            (void) startup->run(Tread::Status::Success);
            return ScriptProtocol::LOAD_FAILED;
        }

        if (partition.write(record, 1 + length) !=
            Tread::Status::Success) {
            return ScriptProtocol::WRITE_FAILED;
        }

        return ScriptProtocol::SUCCESS;
    }

    void reply(uint8_t command, ScriptProtocol::Status status) {
        const uint8_t replyPayload[] = {status};
        uint8_t message[REPLY_SIZE];
        size_t size = ScriptProtocol::buildMessage(command, replyPayload,
            sizeof(replyPayload), message);
        replies.write(message, size);
    }
};
