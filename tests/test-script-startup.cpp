// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#include <cstddef> // size_t
#include <cstdint> // uint8_t
#include <cstring> // memcpy, strlen
#include <string_view> // string_view
#include <unity.h>
#include "console.h"
#include "mock-flash-driver.hpp"
#include "script-partition.h"
#include "script-runner.h"
#include "script-startup.h"
#include "stored-script.h"
#include "terminal.h"
#include "tread.hpp"

using ScriptStorage = Tread::LeveledStorage<Tread::MockFlashDriver, 0, 16>;

constexpr char BUILT_IN_SOURCE[] = "var builtIn;";

Tread::MockFlashDriver flash;
ScriptStorage storage;
StoredScript storedScript;
Console console;
ScriptStartup startup;
char consoleText[512];
size_t consoleTextLength;
char runNames[256];
size_t runNamesLength;
char lastRunSource[256];

static void append(char* text, size_t* length, const char* more,
    size_t size) {
    memcpy(text + *length, more, size);
    *length += size;
    text[*length] = '\0';
}

static Tread::Status readStorage(uint8_t* data, size_t maxSize,
    size_t* bytesRead) {
    return storage.read(data, maxSize, bytesRead);
}

static bool isTerminalConnected(void) {
    return true;
}

static size_t writeToTerminal(const char* text, size_t size) {
    append(consoleText, &consoleTextLength, text, size);
    return size;
}

static bool runScript(const char* source, size_t size, const char* name) {
    if (runNamesLength > 0) {
        append(runNames, &runNamesLength, "; ", 2);
    }
    append(runNames, &runNamesLength, name, strlen(name));
    memcpy(lastRunSource, source, size);
    lastRunSource[size] = '\0';
    return !std::string_view(source, size).starts_with("throw");
}

static void storeScript(const char* source) {
    static uint8_t record[StoredScript::MAX_RECORD_SIZE];
    size_t length = strlen(source);
    record[0] = StoredScript::FORMAT_VERSION;
    memcpy(record + 1, source, length);
    TEST_ASSERT_TRUE(storage.write(record, length + 1) ==
        Tread::Status::Success);
}

void setUp(void) {
    flash.init();
    TEST_ASSERT_TRUE(storage.init(&flash) == Tread::Status::Success);
    storedScript.init(ScriptPartition{readStorage});
    consoleTextLength = 0;
    consoleText[0] = '\0';
    runNamesLength = 0;
    runNames[0] = '\0';
    console.init(Terminal{isTerminalConnected, writeToTerminal});
    startup.init(storedScript, ScriptRunner{runScript}, console,
        std::string_view(BUILT_IN_SOURCE, sizeof(BUILT_IN_SOURCE) - 1),
        "built-in.js");
}

void tearDown(void) {}

void test_ScriptStartup_runsStoredScript(void) {
    storeScript("var stored;");

    StoredScriptStatus status = startup.run(Tread::Status::Success);

    TEST_ASSERT_TRUE(status == StoredScriptStatus::RUNNING);
    TEST_ASSERT_EQUAL_STRING("stored.js", runNames);
    TEST_ASSERT_EQUAL_STRING("var stored;", lastRunSource);
    TEST_ASSERT_EQUAL_STRING("", consoleText);
}

void test_ScriptStartup_runsBuiltInScriptWhenNoScriptIsStored(void) {
    StoredScriptStatus status = startup.run(Tread::Status::Success);

    TEST_ASSERT_TRUE(status == StoredScriptStatus::ABSENT);
    TEST_ASSERT_EQUAL_STRING("built-in.js", runNames);
    TEST_ASSERT_EQUAL_STRING(BUILT_IN_SOURCE, lastRunSource);
    TEST_ASSERT_EQUAL_STRING("", consoleText);
}

void test_ScriptStartup_runsBuiltInScriptWhenStoredScriptFailsToLoad(void) {
    storeScript("throw 1;");

    StoredScriptStatus status = startup.run(Tread::Status::Success);

    TEST_ASSERT_TRUE(status == StoredScriptStatus::FAILED_TO_LOAD);
    TEST_ASSERT_EQUAL_STRING("stored.js; built-in.js", runNames);
    TEST_ASSERT_EQUAL_STRING("The stored script failed to load. Using the "
        "built-in script instead.\r\n", consoleText);
}

void test_ScriptStartup_runsBuiltInScriptWhenPartitionIsUnreadable(void) {
    storeScript("var stored;");

    StoredScriptStatus status = startup.run(Tread::Status::ReadError);

    TEST_ASSERT_TRUE(status == StoredScriptStatus::UNREADABLE);
    TEST_ASSERT_EQUAL_STRING("built-in.js", runNames);
    TEST_ASSERT_EQUAL_STRING("Couldn't read the script partition (status 2). "
        "Using the built-in script instead.\r\n", consoleText);
}

void test_ScriptStartup_isFailure_isTrueOnlyForFailures(void) {
    TEST_ASSERT_FALSE(ScriptStartup::isFailure(StoredScriptStatus::RUNNING));
    TEST_ASSERT_FALSE(ScriptStartup::isFailure(StoredScriptStatus::ABSENT));
    TEST_ASSERT_TRUE(ScriptStartup::isFailure(StoredScriptStatus::UNREADABLE));
    TEST_ASSERT_TRUE(
        ScriptStartup::isFailure(StoredScriptStatus::FAILED_TO_LOAD));
}

int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_ScriptStartup_runsStoredScript);
    RUN_TEST(test_ScriptStartup_runsBuiltInScriptWhenNoScriptIsStored);
    RUN_TEST(test_ScriptStartup_runsBuiltInScriptWhenStoredScriptFailsToLoad);
    RUN_TEST(test_ScriptStartup_runsBuiltInScriptWhenPartitionIsUnreadable);
    RUN_TEST(test_ScriptStartup_isFailure_isTrueOnlyForFailures);

    return UNITY_END();
}
