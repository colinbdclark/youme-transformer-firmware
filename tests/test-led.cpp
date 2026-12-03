// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#include <cstddef> // size_t
#include <cstdint> // uint8_t, uint64_t
#include <unity.h>
#include "led.h"
#include "output-pins.h"

struct FakePins {
    bool isConfigured;
    uint8_t configuredPin;
    uint8_t writtenPin;
    bool isHigh;
    size_t numWrites;
};

FakePins fakePins;
LED led;

static void configureFakePin(uint8_t pin) {
    fakePins.isConfigured = true;
    fakePins.configuredPin = pin;
}

static void writeFakePin(uint8_t pin, bool isHigh) {
    fakePins.writtenPin = pin;
    fakePins.isHigh = isHigh;
    fakePins.numWrites++;
}

void setUp(void) {
    fakePins = FakePins{};
    led.init(25, OutputPins{utils::bind<configureFakePin>(), utils::bind<writeFakePin>()});
}

void tearDown(void) {}

void test_LED_start_configuresItsPinAndTurnsItOff(void) {
    led.start();

    TEST_ASSERT_TRUE(fakePins.isConfigured);
    TEST_ASSERT_EQUAL_UINT8(25, fakePins.configuredPin);
    TEST_ASSERT_EQUAL_UINT8(25, fakePins.writtenPin);
    TEST_ASSERT_FALSE(fakePins.isHigh);
}

void test_LED_on_lightsItsPinAndOffDarkensIt(void) {
    led.start();

    led.on();
    TEST_ASSERT_TRUE(fakePins.isHigh);
    led.off();

    TEST_ASSERT_FALSE(fakePins.isHigh);
}

void test_LED_writesItsPinOnlyWhenItChanges(void) {
    led.start();

    led.on();
    led.on();
    led.off();
    led.off();

    TEST_ASSERT_EQUAL_size_t(3, fakePins.numWrites);
}

void test_LED_blink_switchesEveryQuarterSecond(void) {
    led.start();
    led.blink();

    led.tick(0);
    TEST_ASSERT_TRUE(fakePins.isHigh);
    led.tick(249999);
    TEST_ASSERT_TRUE(fakePins.isHigh);
    led.tick(250000);
    TEST_ASSERT_FALSE(fakePins.isHigh);
    led.tick(499999);
    TEST_ASSERT_FALSE(fakePins.isHigh);
    led.tick(500000);

    TEST_ASSERT_TRUE(fakePins.isHigh);
}

void test_LED_on_stopsBlinking(void) {
    led.start();
    led.blink();
    led.tick(0);

    led.on();
    led.tick(250000);

    TEST_ASSERT_TRUE(fakePins.isHigh);
}

void test_LED_off_stopsBlinking(void) {
    led.start();
    led.blink();
    led.tick(250000);

    led.off();
    led.tick(500000);

    TEST_ASSERT_FALSE(fakePins.isHigh);
}

int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_LED_start_configuresItsPinAndTurnsItOff);
    RUN_TEST(test_LED_on_lightsItsPinAndOffDarkensIt);
    RUN_TEST(test_LED_writesItsPinOnlyWhenItChanges);
    RUN_TEST(test_LED_blink_switchesEveryQuarterSecond);
    RUN_TEST(test_LED_on_stopsBlinking);
    RUN_TEST(test_LED_off_stopsBlinking);

    return UNITY_END();
}
