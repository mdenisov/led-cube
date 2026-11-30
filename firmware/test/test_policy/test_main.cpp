#include <unity.h>

#include "adc_math.h"
#include "osccal_search.h"
#include "policy.h"

using namespace cube;

void setUp() {}
void tearDown() {}

// kBases — начала отсчёта: обычное и перед переполнением millis().
static const uint32_t kBases[2] = {0, 0xFFFFFF00UL};

static PowerPolicy activeAt(uint32_t t)
{
    PowerPolicy p;
    p.onWake(t);
    return p;
}

void test_fade_in()
{
    for (uint8_t b = 0; b < 2; b++)
    {
        uint32_t t = kBases[b];
        PowerPolicy p = activeAt(t);
        TEST_ASSERT_EQUAL(PowerState::Active, p.state());
        TEST_ASSERT_EQUAL_UINT8(0, p.brightnessScale(t));
        TEST_ASSERT_UINT8_WITHIN(10, 128, p.brightnessScale(t + 500));
        TEST_ASSERT_EQUAL_UINT8(255, p.brightnessScale(t + 1000));
        TEST_ASSERT_EQUAL_UINT8(255, p.brightnessScale(t + 60000));
        // dt·255 не должно переполняться при долгой работе без сна.
        // 16843010 · 255 = 2^32 + 254 — без защиты яркость падает в 0 через ~4,7 ч.
        TEST_ASSERT_EQUAL_UINT8(255, p.brightnessScale(t + 16843010UL));
        TEST_ASSERT_EQUAL_UINT8(255, p.brightnessScale(t + 0xFFFFFF00UL));
    }
}

void test_fade_out_to_sleep()
{
    for (uint8_t b = 0; b < 2; b++)
    {
        uint32_t t = kBases[b] + 2000;
        PowerPolicy p = activeAt(kBases[b]);
        p.onInactivity(t);
        TEST_ASSERT_EQUAL(PowerState::FadingOut, p.state());
        TEST_ASSERT_UINT8_WITHIN(10, 128, p.brightnessScale(t + 750));
        p.tick(t + 1499);
        TEST_ASSERT_EQUAL(PowerState::FadingOut, p.state());
        p.tick(t + 1500);
        TEST_ASSERT_EQUAL(PowerState::Sleep, p.state());
    }
}

void test_activity_cancels_fade()
{
    for (uint8_t b = 0; b < 2; b++)
    {
        uint32_t t = kBases[b] + 2000;
        PowerPolicy p = activeAt(kBases[b]);
        p.onInactivity(t);
        p.onActivity(t + 750);
        TEST_ASSERT_EQUAL(PowerState::Active, p.state());
        uint8_t mid = p.brightnessScale(t + 750);
        TEST_ASSERT_UINT8_WITHIN(10, 128, mid);
        TEST_ASSERT_GREATER_THAN_UINT8(mid, p.brightnessScale(t + 1250));
        TEST_ASSERT_EQUAL_UINT8(255, p.brightnessScale(t + 1750));
        p.tick(t + 5000);
        TEST_ASSERT_EQUAL(PowerState::Active, p.state());
    }
}

void test_activity_when_active_is_noop()
{
    PowerPolicy p = activeAt(0);
    p.onActivity(300);
    TEST_ASSERT_UINT8_WITHIN(10, 128, p.brightnessScale(500));
}

void test_low_battery_needs_3()
{
    PowerPolicy p = activeAt(0);
    p.onBatterySample(3300, 10);
    p.onBatterySample(3300, 20);
    p.onBatterySample(3300, 30);
    TEST_ASSERT_EQUAL(PowerState::Active, p.state());
    p.onBatterySample(3299, 40);
    p.onBatterySample(3299, 50);
    p.onBatterySample(3400, 60);
    p.onBatterySample(3299, 70);
    p.onBatterySample(3299, 80);
    TEST_ASSERT_EQUAL(PowerState::Active, p.state());
    p.onBatterySample(3299, 90);
    TEST_ASSERT_EQUAL(PowerState::LowBattery, p.state());
}

void test_wake_resets_low_counter()
{
    PowerPolicy p = activeAt(0);
    p.onBatterySample(3000, 10);
    p.onBatterySample(3000, 20);
    p.onWake(30);
    p.onBatterySample(3000, 40);
    TEST_ASSERT_EQUAL(PowerState::Active, p.state());
}

void test_low_flash_then_sleep()
{
    for (uint8_t b = 0; b < 2; b++)
    {
        uint32_t t = kBases[b] + 100;
        PowerPolicy p = activeAt(kBases[b]);
        p.onBatterySample(3000, t);
        p.onBatterySample(3000, t);
        p.onBatterySample(3000, t);
        TEST_ASSERT_EQUAL(PowerState::LowBattery, p.state());
        TEST_ASSERT_TRUE(p.lowFlashOn(t));
        TEST_ASSERT_FALSE(p.lowFlashOn(t + 300));
        TEST_ASSERT_TRUE(p.lowFlashOn(t + 500));
        p.tick(t + 1499);
        TEST_ASSERT_EQUAL(PowerState::LowBattery, p.state());
        p.tick(t + 1500);
        TEST_ASSERT_EQUAL(PowerState::Sleep, p.state());
    }
}

void test_fall_overlay_and_tap_block()
{
    for (uint8_t b = 0; b < 2; b++)
    {
        uint32_t t = kBases[b] + 1000;
        FallTracker f;
        TEST_ASSERT_FALSE(f.overlayActive(0));
        TEST_ASSERT_TRUE(f.tapAllowed(0));
        TEST_ASSERT_FALSE(f.inFall(0));
        f.onFreeFall(t);
        TEST_ASSERT_TRUE(f.overlayActive(t + 1499));
        TEST_ASSERT_FALSE(f.overlayActive(t + 1500));
        TEST_ASSERT_FALSE(f.tapAllowed(t + 499));
        TEST_ASSERT_TRUE(f.tapAllowed(t + 500));
        TEST_ASSERT_TRUE(f.inFall(t + 199));
        TEST_ASSERT_FALSE(f.inFall(t + 200));
    }
}

void test_deferred_save()
{
    for (uint8_t b = 0; b < 2; b++)
    {
        uint32_t t = kBases[b] + 1000;
        DeferredSave s;
        uint8_t v = 0;
        TEST_ASSERT_FALSE(s.due(t, v));
        s.request(3, t);
        TEST_ASSERT_FALSE(s.due(t + 4999, v));
        TEST_ASSERT_TRUE(s.due(t + 5000, v));
        TEST_ASSERT_EQUAL_UINT8(3, v);
        TEST_ASSERT_FALSE(s.due(t + 9000, v));
        s.request(4, t);
        s.request(5, t + 2000);
        TEST_ASSERT_FALSE(s.due(t + 6999, v));
        TEST_ASSERT_TRUE(s.due(t + 7000, v));
        TEST_ASSERT_EQUAL_UINT8(5, v);
    }
}

void test_deferred_flush()
{
    DeferredSave s;
    uint8_t v = 0;
    TEST_ASSERT_FALSE(s.flush(v));
    s.request(7, 100);
    TEST_ASSERT_TRUE(s.flush(v));
    TEST_ASSERT_EQUAL_UINT8(7, v);
    TEST_ASSERT_FALSE(s.flush(v));
}

void test_valid_effect()
{
    TEST_ASSERT_EQUAL_UINT8(0, validEffect(0, 17));
    TEST_ASSERT_EQUAL_UINT8(16, validEffect(16, 17));
    TEST_ASSERT_EQUAL_UINT8(0, validEffect(17, 17));
    TEST_ASSERT_EQUAL_UINT8(0, validEffect(255, 17));
}

void test_adc_math()
{
    TEST_ASSERT_EQUAL_UINT16(3300, avccMillivolts(341));
    TEST_ASSERT_EQUAL_UINT16(0, avccMillivolts(0));
    TEST_ASSERT_EQUAL_UINT16(4103, vbatMillivolts(636, 3300));
    TEST_ASSERT_EQUAL_UINT16(6600, vbatMillivolts(1023, 3300));
}

static uint16_t linearMeasure(uint8_t o) { return (uint16_t)(5000 + 30 * o); }

void test_osccal_search()
{
    TEST_ASSERT_EQUAL_UINT8(56, searchOsccal(0, 127, 6667, linearMeasure));
    TEST_ASSERT_EQUAL_UINT8(55, searchOsccal(0, 127, 6655, linearMeasure));
    TEST_ASSERT_EQUAL_UINT8(0, searchOsccal(0, 127, 1000, linearMeasure));
    TEST_ASSERT_EQUAL_UINT8(127, searchOsccal(0, 127, 60000, linearMeasure));
}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(test_fade_in);
    RUN_TEST(test_fade_out_to_sleep);
    RUN_TEST(test_activity_cancels_fade);
    RUN_TEST(test_activity_when_active_is_noop);
    RUN_TEST(test_low_battery_needs_3);
    RUN_TEST(test_wake_resets_low_counter);
    RUN_TEST(test_low_flash_then_sleep);
    RUN_TEST(test_fall_overlay_and_tap_block);
    RUN_TEST(test_deferred_save);
    RUN_TEST(test_deferred_flush);
    RUN_TEST(test_valid_effect);
    RUN_TEST(test_adc_math);
    RUN_TEST(test_osccal_search);
    return UNITY_END();
}
