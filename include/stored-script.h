// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstddef> // size_t
#include <cstdint> // uint8_t
#include <optional> // optional, nullopt
#include <string_view> // string_view
#include "script-partition.h"
#include "tread.hpp"

struct StoredScript {
    static constexpr uint8_t FORMAT_VERSION = 1;
    static constexpr size_t MAX_RECORD_SIZE = 4096 - sizeof(Tread::RecordHeader);

    ScriptPartition partition = {};
    // The buffer is one byte larger because Micro QuickJS's parser needs a NUL byte at the end.
    uint8_t record[MAX_RECORD_SIZE + 1] = {};

    StoredScript() = default;
    StoredScript(const StoredScript&) = delete;

    void init(ScriptPartition scriptPartition) {
        partition = scriptPartition;
    }

    [[nodiscard]] std::optional<std::string_view> readSource() {
        size_t size = 0;
        if (partition.read(record, MAX_RECORD_SIZE, &size) !=
            Tread::Status::Success || size < 2 ||
            record[0] != FORMAT_VERSION) {
            return std::nullopt;
        }

        record[size] = 0;
        return std::string_view(reinterpret_cast<const char*>(record + 1),
            size - 1);
    }
};
