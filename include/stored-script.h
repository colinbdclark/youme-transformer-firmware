// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstddef> // size_t
#include <cstdint> // uint8_t
#include <optional> // nullopt
#include <string_view> // string_view
#include "script-partition-reader.h"
#include "tread.hpp"
#include "utils/result.hpp"

struct StoredScript {
    static constexpr uint8_t FORMAT_VERSION = 1;
    static constexpr size_t MAX_RECORD_SIZE = 32 * 1024 - sizeof(Tread::RecordHeader);

    ScriptPartitionReader partition = {};
    // The buffer is one byte larger because Micro QuickJS's parser needs a NUL byte at the end.
    uint8_t record[MAX_RECORD_SIZE + 1] = {};

    StoredScript() = default;
    StoredScript(const StoredScript&) = delete;

    void init(ScriptPartitionReader scriptPartition) {
        partition = scriptPartition;
    }

    [[nodiscard]] utils::Result<std::string_view, Tread::Status> readSource() {
        size_t size = 0;
        Tread::Status status = partition.read(record, MAX_RECORD_SIZE, &size);
        if (status != Tread::Status::Success || size < 2 ||
            record[0] != FORMAT_VERSION) {
            return {std::nullopt, status};
        }

        record[size] = 0;
        return {std::string_view(reinterpret_cast<const char*>(record + 1),
            size - 1), status};
    }

    bool hasDamagedNewerScript() const {
        return partition.hasDamagedNewerRecord();
    }
};
