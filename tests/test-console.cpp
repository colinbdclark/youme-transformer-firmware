// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#include <cstddef> // size_t, SIZE_MAX
#include <cstring> // memcpy, memset, strlen
#include <unity.h>
#include "console.h"
#include "terminal.h"

struct FakeTerminal {
    bool isConnected;
    size_t capacity;
    char text[2048];
    size_t size;
};

FakeTerminal fakeTerminal;
Console console;

static bool isFakeTerminalConnected(void) {
    return fakeTerminal.isConnected;
}

static size_t writeToFakeTerminal(const char* text, size_t size) {
    size_t length = size < fakeTerminal.capacity ? size : fakeTerminal.capacity;
    memcpy(fakeTerminal.text + fakeTerminal.size, text, length);
    fakeTerminal.size += length;
    fakeTerminal.text[fakeTerminal.size] = '\0';
    return length;
}

static void write(const char* text) {
    console.write(text, strlen(text));
}

void setUp(void) {
    fakeTerminal = FakeTerminal{true, SIZE_MAX, {}, 0};
    console.init(Terminal{utils::bind<isFakeTerminalConnected>(), utils::bind<writeToFakeTerminal>()});
}

void tearDown(void) {}

void test_Console_writesToConnectedTerminal(void) {
    write("abc");

    TEST_ASSERT_EQUAL_STRING("abc", fakeTerminal.text);
}

void test_Console_holdsOutputUntilTerminalConnects(void) {
    fakeTerminal.isConnected = false;
    write("stored.js:2:13");
    console.tick();
    TEST_ASSERT_EQUAL_STRING("", fakeTerminal.text);

    fakeTerminal.isConnected = true;
    console.tick();

    TEST_ASSERT_EQUAL_STRING("stored.js:2:13", fakeTerminal.text);
}

void test_Console_keepsEarliestOutputWhenBacklogIsFull(void) {
    static char full[Console::BACKLOG_SIZE + 1];
    memset(full, 'a', Console::BACKLOG_SIZE);
    full[Console::BACKLOG_SIZE] = '\0';
    fakeTerminal.isConnected = false;
    write(full);
    write("b");

    fakeTerminal.isConnected = true;
    console.tick();

    TEST_ASSERT_EQUAL_STRING(full, fakeTerminal.text);
}

void test_Console_holdsWhatTerminalCannotTakeYet(void) {
    fakeTerminal.capacity = 2;

    write("abcde");
    TEST_ASSERT_EQUAL_STRING("ab", fakeTerminal.text);
    console.tick();
    TEST_ASSERT_EQUAL_STRING("abcd", fakeTerminal.text);
    console.tick();

    TEST_ASSERT_EQUAL_STRING("abcde", fakeTerminal.text);
}

void test_Console_writesBacklogBeforeNewOutput(void) {
    fakeTerminal.isConnected = false;
    write("first ");
    fakeTerminal.isConnected = true;

    write("second");
    TEST_ASSERT_EQUAL_STRING("", fakeTerminal.text);
    console.tick();

    TEST_ASSERT_EQUAL_STRING("first second", fakeTerminal.text);
}

int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_Console_writesToConnectedTerminal);
    RUN_TEST(test_Console_holdsOutputUntilTerminalConnects);
    RUN_TEST(test_Console_keepsEarliestOutputWhenBacklogIsFull);
    RUN_TEST(test_Console_holdsWhatTerminalCannotTakeYet);
    RUN_TEST(test_Console_writesBacklogBeforeNewOutput);

    return UNITY_END();
}
