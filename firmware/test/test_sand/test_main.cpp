#include <unity.h>

#include "geometry.h"
#include "rng.h"
#include "sand.h"

using namespace cube;

static Geometry geo;
static const Vec3 kUpZ = {0, 0, 256};

void setUp() { geo.init(); }
void tearDown() {}

static void assertGrains(const Sand& s)
{
    uint8_t seen[kSandGrains + 1] = {0};
    uint8_t total = 0;
    for (uint8_t i = 0; i < kLeds; i++)
    {
        uint8_t id = s.cell(i);
        if (id != 0)
        {
            TEST_ASSERT_LESS_OR_EQUAL_UINT8(kSandGrains, id);
            seen[id]++;
            total++;
        }
    }
    TEST_ASSERT_EQUAL_UINT8(kSandGrains, total);
    for (uint8_t id = 1; id <= kSandGrains; id++)
    {
        TEST_ASSERT_EQUAL_UINT8(1, seen[id]);
    }
}

// settle гоняет шаги до 10 «пустых» шагов подряд; возвращает число шагов до первого из них.
static uint16_t settle(Sand& s, Vec3 up, Rng& rng)
{
    uint16_t steps = 0;
    uint8_t quiet = 0;
    uint16_t firstQuiet = 0;
    while (quiet < 10 && steps < 500)
    {
        bool moved = s.step(geo, up, rng);
        steps++;
        if (moved)
        {
            quiet = 0;
        }
        else
        {
            if (quiet == 0)
            {
                firstQuiet = steps;
            }
            quiet++;
        }
    }
    TEST_ASSERT_EQUAL_UINT8(10, quiet);
    return firstQuiet;
}

void test_init_places_18()
{
    Rng rng = {0x1234};
    Sand s;
    s.init(rng);
    assertGrains(s);
}

void test_grains_conserved()
{
    Rng rng = {0xBEEF};
    Sand s;
    s.init(rng);
    for (uint16_t i = 0; i < 1000; i++)
    {
        Vec3 up = {(int16_t)(rng.next() - 128), (int16_t)(rng.next() - 128), (int16_t)(rng.next() - 128)};
        s.step(geo, up, rng);
    }
    assertGrains(s);
}

void test_settles()
{
    for (uint16_t seed = 1; seed <= 20; seed++)
    {
        Rng rng = {seed};
        Sand s;
        s.init(rng);
        TEST_ASSERT_LESS_OR_EQUAL_UINT16(50, settle(s, kUpZ, rng));
    }
}

void test_settled_no_top_face()
{
    for (uint16_t seed = 1; seed <= 20; seed++)
    {
        Rng rng = {seed};
        Sand s;
        s.init(rng);
        settle(s, kUpZ, rng);
        for (uint8_t i = 0; i < kLeds; i++)
        {
            if (s.cell(i) != 0)
            {
                TEST_ASSERT_LESS_THAN_INT16(2, geo.pos(i).z);
            }
        }
    }
}

void test_top_center_slides()
{
    Rng rng = {0x55AA};
    Sand s;
    s.clear();
    s.place(ledIndex(5, 1, 1), 1);
    for (uint8_t i = 0; i < 20; i++)
    {
        s.step(geo, kUpZ, rng);
    }
    for (uint8_t i = 0; i < kLeds; i++)
    {
        if (s.cell(i) == 1)
        {
            TEST_ASSERT_LESS_OR_EQUAL_INT16(-2, geo.pos(i).z);
            return;
        }
    }
    TEST_FAIL_MESSAGE("песчинка пропала");
}

void test_small_tilt_no_jitter()
{
    Rng rng = {0x0F0F};
    Sand s;
    s.init(rng);
    settle(s, kUpZ, rng);
    Vec3 tilt = {6, 0, 256};
    TEST_ASSERT_FALSE(s.step(geo, tilt, rng));
}

void test_big_tilt_moves()
{
    Rng rng = {0x0F0F};
    Sand s;
    s.init(rng);
    settle(s, kUpZ, rng);
    Vec3 side = {256, 0, 0};
    TEST_ASSERT_TRUE(s.step(geo, side, rng));
}

void test_zero_up_is_safe()
{
    Rng rng = {0x7777};
    Sand s;
    s.init(rng);
    Vec3 zero = {0, 0, 0};
    for (uint8_t i = 0; i < 20; i++)
    {
        s.step(geo, zero, rng);
    }
    assertGrains(s);
}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(test_init_places_18);
    RUN_TEST(test_grains_conserved);
    RUN_TEST(test_settles);
    RUN_TEST(test_settled_no_top_face);
    RUN_TEST(test_top_center_slides);
    RUN_TEST(test_small_tilt_no_jitter);
    RUN_TEST(test_big_tilt_moves);
    RUN_TEST(test_zero_up_is_safe);
    return UNITY_END();
}
