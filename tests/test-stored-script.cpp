// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#include <cstddef> // size_t
#include <cstdint> // uint8_t
#include <cstring> // memcpy, memset, strlen
#include <optional> // optional
#include <string_view> // string_view
#include <unity.h>
#include "mock-flash-driver.hpp"
#include "script-partition.h"
#include "stored-script.h"
#include "tread.hpp"

using ScriptStorage = Tread::LeveledStorage<Tread::MockFlashDriver, 0, 16>;

static_assert(StoredScript::MAX_RECORD_SIZE == ScriptStorage::maxDataSize);

Tread::MockFlashDriver flash;
ScriptStorage storage;
StoredScript storedScript;

static Tread::Status readStorage(uint8_t* data, size_t maxSize,
    size_t* bytesRead) {
    return storage.read(data, maxSize, bytesRead);
}

static void store(const uint8_t* record, size_t size) {
    TEST_ASSERT_TRUE(storage.write(record, size) == Tread::Status::Success);
}

static void storeScript(const char* source) {
    static uint8_t record[StoredScript::MAX_RECORD_SIZE];
    size_t length = strlen(source);
    record[0] = StoredScript::FORMAT_VERSION;
    memcpy(record + 1, source, length);
    store(record, length + 1);
}

void setUp(void) {
    flash.init();
    TEST_ASSERT_TRUE(storage.init(&flash) == Tread::Status::Success);
    storedScript.init(ScriptPartition{readStorage});
}

void tearDown(void) {}

void test_StoredScript_readsSourceOfStoredScript(void) {
    storeScript("var a = 1;");

    std::optional<std::string_view> source = storedScript.readSource();

    TEST_ASSERT_TRUE(source.has_value());
    TEST_ASSERT_EQUAL_size_t(10, source->size());
    TEST_ASSERT_EQUAL_STRING("var a = 1;", source->data());
}

void test_StoredScript_findsNoScriptInErasedFlash(void) {
    TEST_ASSERT_FALSE(storedScript.readSource().has_value());
}

void test_StoredScript_findsNoScriptInRecordWithoutSource(void) {
    const uint8_t record[] = {StoredScript::FORMAT_VERSION};
    store(record, sizeof(record));

    TEST_ASSERT_FALSE(storedScript.readSource().has_value());
}

void test_StoredScript_findsNoScriptInRecordOfAnotherVersion(void) {
    const uint8_t record[] = {StoredScript::FORMAT_VERSION + 1, 'a', ';'};
    store(record, sizeof(record));

    TEST_ASSERT_FALSE(storedScript.readSource().has_value());
}

void test_StoredScript_endsSourceWithNul(void) {
    storeScript("var longer = 1;");
    TEST_ASSERT_TRUE(storedScript.readSource().has_value());
    storeScript("var a;");

    std::optional<std::string_view> source = storedScript.readSource();

    TEST_ASSERT_TRUE(source.has_value());
    TEST_ASSERT_EQUAL_STRING("var a;", source->data());
}

void test_StoredScript_readsSourceOfLargestRecord(void) {
    static char largest[StoredScript::MAX_RECORD_SIZE];
    memset(largest, ';', sizeof(largest) - 1);
    largest[sizeof(largest) - 1] = 0;
    storeScript(largest);

    std::optional<std::string_view> source = storedScript.readSource();

    TEST_ASSERT_TRUE(source.has_value());
    TEST_ASSERT_EQUAL_size_t(StoredScript::MAX_RECORD_SIZE - 1,
        source->size());
    TEST_ASSERT_EQUAL_STRING(largest, source->data());
}

int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_StoredScript_readsSourceOfStoredScript);
    RUN_TEST(test_StoredScript_findsNoScriptInErasedFlash);
    RUN_TEST(test_StoredScript_findsNoScriptInRecordWithoutSource);
    RUN_TEST(test_StoredScript_findsNoScriptInRecordOfAnotherVersion);
    RUN_TEST(test_StoredScript_endsSourceWithNul);
    RUN_TEST(test_StoredScript_readsSourceOfLargestRecord);

    return UNITY_END();
}
