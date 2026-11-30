#include <unity.h>

#include "geometry.h"
#include "liquid.h"
#include "rng.h"

using namespace cube;

static Geometry geo;

void setUp() { geo.init(); }
void tearDown() {}

static void assertSameFill(Vec3 a, Vec3 b)
{
    uint8_t fa[kLeds];
    uint8_t fb[kLeds];
    liquidFill(geo, a, fa);
    liquidFill(geo, b, fb);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(fb, fa, kLeds);
}

void test_flat_up_z()
{
    uint8_t fill[kLeds];
    Vec3 up = {0, 0, 256};
    liquidFill(geo, up, fill);
    for (uint8_t i = 0; i < kLeds; i++)
    {
        int16_t z = geo.pos(i).z;
        if (z <= -2)
            TEST_ASSERT_EQUAL_UINT8(255, fill[i]);
        else if (z == 0)
            TEST_ASSERT_EQUAL_UINT8(128, fill[i]);
        else
            TEST_ASSERT_EQUAL_UINT8(0, fill[i]);
    }
}

void test_up_x()
{
    uint8_t fill[kLeds];
    Vec3 up = {256, 0, 0};
    liquidFill(geo, up, fill);
    for (uint8_t i = 0; i < kLeds; i++)
    {
        int16_t x = geo.pos(i).x;
        if (x <= -2)
            TEST_ASSERT_EQUAL_UINT8(255, fill[i]);
        if (x >= 2)
            TEST_ASSERT_EQUAL_UINT8(0, fill[i]);
    }
}

void test_half_volume()
{
    Rng rng = {0xACE1};
    uint8_t done = 0;
    while (done < 20)
    {
        Vec3 up = {(int16_t)(rng.below(201) * 2 - 200), (int16_t)(rng.below(201) * 2 - 200),
                   (int16_t)(rng.below(201) * 2 - 200)};
        int32_t len2 = (int32_t)up.x * up.x + (int32_t)up.y * up.y + (int32_t)up.z * up.z;
        if (len2 < 64 * 64)
        {
            continue;
        }
        uint8_t fill[kLeds];
        liquidFill(geo, up, fill);
        uint8_t wet = 0;
        uint8_t wetOrSurface = 0;
        for (uint8_t i = 0; i < kLeds; i++)
        {
            wet += fill[i] > 128;
            wetOrSurface += fill[i] >= 128;
        }
        TEST_ASSERT_LESS_OR_EQUAL_UINT8(27, wet);
        TEST_ASSERT_GREATER_OR_EQUAL_UINT8(27, wetOrSurface);
        done++;
    }
}

void test_zero_up_is_safe()
{
    Vec3 ref = {0, 0, 256};
    Vec3 zero = {0, 0, 0};
    Vec3 tiny = {3, -2, 1};
    assertSameFill(zero, ref);
    assertSameFill(tiny, ref);
}

void test_unnormalized_up()
{
    Vec3 ref = {0, 0, 256};
    Vec3 small = {0, 0, 64};
    Vec3 big = {0, 0, 1000};
    assertSameFill(small, ref);
    assertSameFill(big, ref);
}

void test_slosh_converges()
{
    Slosh s;
    Vec3 start = {0, 0, 256};
    Vec3 target = {256, 0, 0};
    s.reset(start);
    for (uint8_t i = 0; i < 150; i++)
    {
        s.step(target);
    }
    Vec3 v = s.value();
    TEST_ASSERT_INT16_WITHIN(8, 256, v.x);
    TEST_ASSERT_INT16_WITHIN(8, 0, v.y);
    TEST_ASSERT_INT16_WITHIN(8, 0, v.z);
}

void test_slosh_overshoots()
{
    Slosh s;
    Vec3 start = {0, 0, 256};
    Vec3 target = {256, 0, 0};
    s.reset(start);
    bool over = false;
    for (uint8_t i = 0; i < 150; i++)
    {
        s.step(target);
        over = over || s.value().x > 256;
    }
    TEST_ASSERT_TRUE(over);
}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(test_flat_up_z);
    RUN_TEST(test_up_x);
    RUN_TEST(test_half_volume);
    RUN_TEST(test_zero_up_is_safe);
    RUN_TEST(test_unnormalized_up);
    RUN_TEST(test_slosh_converges);
    RUN_TEST(test_slosh_overshoots);
    return UNITY_END();
}
