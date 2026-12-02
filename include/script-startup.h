// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstdio> // snprintf
#include <cstring> // strlen
#include <optional> // optional
#include <string_view> // string_view
#include "console.h"
#include "script-runner.h"
#include "stored-script.h"
#include "tread.hpp"

enum class StoredScriptStatus {
    RUNNING,
    ABSENT,
    UNREADABLE,
    FAILED_TO_LOAD
};

struct ScriptStartup {
    static constexpr char STORED_SCRIPT_NAME[] = "stored.js";

    StoredScript* storedScript = nullptr;
    ScriptRunner runner = {};
    Console* console = nullptr;
    std::string_view builtInSource;
    const char* builtInName = "";

    ScriptStartup() = default;
    ScriptStartup(const ScriptStartup&) = delete;

    void init(StoredScript& script, ScriptRunner scriptRunner,
        Console& startupConsole, std::string_view builtInScriptSource,
        const char* builtInScriptName) {
        storedScript = &script;
        runner = scriptRunner;
        console = &startupConsole;
        builtInSource = builtInScriptSource;
        builtInName = builtInScriptName;
    }

    static bool isFailure(StoredScriptStatus status) {
        return status == StoredScriptStatus::UNREADABLE ||
            status == StoredScriptStatus::FAILED_TO_LOAD;
    }

    [[nodiscard]] StoredScriptStatus run(Tread::Status storageStatus) {
        StoredScriptStatus status = runStoredScript(storageStatus);
        if (status != StoredScriptStatus::RUNNING) {
            runner.run(builtInSource.data(), builtInSource.size(),
                builtInName);
        }

        writeFailure(status, storageStatus);
        return status;
    }

    [[nodiscard]] StoredScriptStatus runStoredScript(
        Tread::Status storageStatus) {
        if (storageStatus != Tread::Status::Success) {
            return StoredScriptStatus::UNREADABLE;
        }

        std::optional<std::string_view> source = storedScript->readSource();
        if (!source) {
            return StoredScriptStatus::ABSENT;
        }

        if (!runner.run(source->data(), source->size(), STORED_SCRIPT_NAME)) {
            return StoredScriptStatus::FAILED_TO_LOAD;
        }

        return StoredScriptStatus::RUNNING;
    }

    void writeFailure(StoredScriptStatus status,
        Tread::Status storageStatus) {
        switch (status) {
            case StoredScriptStatus::UNREADABLE: {
                char message[128];
                snprintf(message, sizeof(message), "Couldn't read the script "
                    "partition (status %d). Using the built-in script "
                    "instead.\r\n", (int) storageStatus);
                writeToConsole(message);
                break;
            }
            case StoredScriptStatus::FAILED_TO_LOAD:
                writeToConsole("The stored script failed to load. Using the "
                    "built-in script instead.\r\n");
                break;
            case StoredScriptStatus::RUNNING:
            case StoredScriptStatus::ABSENT:
                break;
        }
    }

    void writeToConsole(const char* text) {
        console->write(text, strlen(text));
    }
};
