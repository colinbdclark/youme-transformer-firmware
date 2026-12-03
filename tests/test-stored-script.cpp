// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#include <cstddef> // size_t
#include <cstdint> // uint8_t
#include <cstring> // memcpy, memset, strlen
#include <string_view> // string_view
#include <unity.h>
#include "grouped-sector-flash-driver.hpp"
#include "mock-flash-driver.hpp"
#include "script-partition-reader.h"
#include "stored-script.h"
#include "tread.hpp"
#include "utils/result.hpp"

using ScriptFlash = Tread::GroupedSectorFlashDriver<Tread::MockFlashDriver, 8>;
using ScriptStorage = Tread::LeveledStorage<ScriptFlash, 0, 2>;

static_assert(StoredScript::MAX_RECORD_SIZE == ScriptStorage::maxDataSize);

Tread::MockFlashDriver flash;
ScriptFlash scriptFlash;
ScriptStorage storage;
StoredScript storedScript;

static Tread::Status readStorage(uint8_t* data, size_t maxSize,
    size_t* bytesRead) {
    return storage.read(data, maxSize, bytesRead);
}

static bool hasDamagedNewerRecord(void) {
    return storage.state.hasDamagedNewerRecord;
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

static void damageNewestRecord(void) {
    size_t dataAddress = storage.recordAddress(storage.state.activeSector,
        storage.state.activePage) + ScriptStorage::headerSize;
    flash.buffer[dataAddress] ^= 0xFF;
    TEST_ASSERT_TRUE(storage.init(&scriptFlash) == Tread::Status::Success);
}

static Tread::Status failToRead(uint8_t* data, size_t maxSize,
    size_t* bytesRead) {
    (void) data;
    (void) maxSize;
    (void) bytesRead;
    return Tread::Status::ReadError;
}

static void assertNoScript(Tread::Status expected) {
    utils::Result<std::string_view, Tread::Status> source = storedScript.readSource();
    TEST_ASSERT_FALSE(source.value.has_value());
    TEST_ASSERT_TRUE(source.status == expected);
}

void setUp(void) {
    flash.init();
    scriptFlash.init(&flash);
    TEST_ASSERT_TRUE(storage.init(&scriptFlash) == Tread::Status::Success);
    storedScript.init(ScriptPartitionReader{utils::bind<readStorage>(),
        utils::bind<hasDamagedNewerRecord>()});
}

void tearDown(void) {}

void test_StoredScript_readsSourceOfStoredScript(void) {
    storeScript("var a = 1;");

    utils::Result<std::string_view, Tread::Status> source = storedScript.readSource();

    TEST_ASSERT_TRUE(source.status == Tread::Status::Success);
    TEST_ASSERT_TRUE(source.value.has_value());
    TEST_ASSERT_EQUAL_size_t(10, source.value->size());
    TEST_ASSERT_EQUAL_STRING("var a = 1;", source.value->data());
}

void test_StoredScript_findsNoScriptInErasedFlash(void) {
    assertNoScript(Tread::Status::NoData);
}

void test_StoredScript_findsNoScriptInRecordWithoutSource(void) {
    const uint8_t record[] = {StoredScript::FORMAT_VERSION};
    store(record, sizeof(record));

    assertNoScript(Tread::Status::Success);
}

void test_StoredScript_findsNoScriptInRecordOfAnotherVersion(void) {
    const uint8_t record[] = {StoredScript::FORMAT_VERSION + 1, 'a', ';'};
    store(record, sizeof(record));

    assertNoScript(Tread::Status::Success);
}

void test_StoredScript_endsSourceWithNul(void) {
    storeScript("var longer = 1;");
    TEST_ASSERT_TRUE(storedScript.readSource().value.has_value());
    storeScript("var a;");

    utils::Result<std::string_view, Tread::Status> source = storedScript.readSource();

    TEST_ASSERT_TRUE(source.value.has_value());
    TEST_ASSERT_EQUAL_STRING("var a;", source.value->data());
}

void test_StoredScript_readsSourceOfLargestRecord(void) {
    static char largest[StoredScript::MAX_RECORD_SIZE];
    memset(largest, ';', sizeof(largest) - 1);
    largest[sizeof(largest) - 1] = 0;
    storeScript(largest);

    utils::Result<std::string_view, Tread::Status> source = storedScript.readSource();

    TEST_ASSERT_TRUE(source.value.has_value());
    TEST_ASSERT_EQUAL_size_t(StoredScript::MAX_RECORD_SIZE - 1,
        source.value->size());
    TEST_ASSERT_EQUAL_STRING(largest, source.value->data());
}

void test_StoredScript_reportsAFailedRead(void) {
    storedScript.init(ScriptPartitionReader{utils::bind<failToRead>()});

    assertNoScript(Tread::Status::ReadError);
}

void test_StoredScript_hasNoDamagedNewerScriptWhenEveryScriptIsIntact(void) {
    storeScript("var older;");
    storeScript("var newer;");

    TEST_ASSERT_TRUE(storage.init(&scriptFlash) == Tread::Status::Success);

    TEST_ASSERT_FALSE(storedScript.hasDamagedNewerScript());
}

void test_StoredScript_reportsADamagedNewerScript(void) {
    storeScript("var older;");
    storeScript("var newer;");

    damageNewestRecord();

    TEST_ASSERT_TRUE(storedScript.hasDamagedNewerScript());
    utils::Result<std::string_view, Tread::Status> source = storedScript.readSource();
    TEST_ASSERT_TRUE(source.value == "var older;");
}

int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_StoredScript_readsSourceOfStoredScript);
    RUN_TEST(test_StoredScript_findsNoScriptInErasedFlash);
    RUN_TEST(test_StoredScript_findsNoScriptInRecordWithoutSource);
    RUN_TEST(test_StoredScript_findsNoScriptInRecordOfAnotherVersion);
    RUN_TEST(test_StoredScript_endsSourceWithNul);
    RUN_TEST(test_StoredScript_readsSourceOfLargestRecord);
    RUN_TEST(test_StoredScript_reportsAFailedRead);
    RUN_TEST(test_StoredScript_hasNoDamagedNewerScriptWhenEveryScriptIsIntact);
    RUN_TEST(test_StoredScript_reportsADamagedNewerScript);

    return UNITY_END();
}
