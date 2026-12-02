// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstddef> // size_t
#include <cstring> // memcpy, memmove
#include "terminal.h"

struct Console {
    static constexpr size_t BACKLOG_SIZE = 1024;

    Terminal terminal = {};
    char backlog[BACKLOG_SIZE] = {};
    size_t backlogLength = 0;

    Console() = default;
    Console(const Console&) = delete;

    void init(Terminal consoleTerminal) {
        terminal = consoleTerminal;
        backlogLength = 0;
    }

    void write(const char* text, size_t size) {
        if (backlogLength > 0 || !terminal.isConnected()) {
            addToBacklog(text, size);
            return;
        }

        size_t written = terminal.write(text, size);
        addToBacklog(text + written, size - written);
    }

    void tick() {
        if (backlogLength > 0 && terminal.isConnected()) {
            size_t written = terminal.write(backlog, backlogLength);
            memmove(backlog, backlog + written, backlogLength - written);
            backlogLength -= written;
        }
    }

    void addToBacklog(const char* text, size_t size) {
        size_t space = BACKLOG_SIZE - backlogLength;
        size_t length = size < space ? size : space;
        memcpy(backlog + backlogLength, text, length);
        backlogLength += length;
    }
};
