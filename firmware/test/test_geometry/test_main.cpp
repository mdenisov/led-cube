#include <unity.h>

#include "geometry.h"
#include "rng.h"

using namespace cube;

static Geometry geo;

void setUp() { geo.init(); }
void tearDown() {}

static bool isNeighbor(uint8_t a, uint8_t b)
{
    const uint8_t* nb = geo.neighbors(a);
    for (uint8_t k = 0; k < 4; k++)
    {
        if (nb[k] == b)
        {
            return true;
        }
    }
    return false;
}

static bool sameVec(Vec3 a, Vec3 b) { return a.x == b.x && a.y == b.y && a.z == b.z; }

static int16_t absi(int16_t v) { return v < 0 ? -v : v; }

void test_led_index_is_bijection()
{
    uint8_t seen[kLeds] = {0};
    for (uint8_t f = 0; f < kFaces; f++)
        for (uint8_t y = 0; y < kSide; y++)
            for (uint8_t x = 0; x < kSide; x++)
            {
                uint8_t i = ledIndex(f, x, y);
                TEST_ASSERT_LESS_THAN_UINT8(kLeds, i);
                seen[i]++;
            }
    for (uint8_t i = 0; i < kLeds; i++)
    {
        TEST_ASSERT_EQUAL_UINT8(1, seen[i]);
    }
    TEST_ASSERT_EQUAL_UINT8(11, ledIndex(1, 0, 0));
    TEST_ASSERT_EQUAL_UINT8(53, ledIndex(5, 0, 0));
    TEST_ASSERT_EQUAL_UINT8(45, ledIndex(5, 2, 2));
}

void test_positions_unique_and_on_surface()
{
    for (uint8_t i = 0; i < kLeds; i++)
    {
        Vec3 p = geo.pos(i);
        int16_t c[3] = {p.x, p.y, p.z};
        uint8_t onFace = 0;
        for (uint8_t k = 0; k < 3; k++)
        {
            if (absi(c[k]) == 3)
            {
                onFace++;
            }
            else
            {
                TEST_ASSERT_TRUE(c[k] == -2 || c[k] == 0 || c[k] == 2);
            }
        }
        TEST_ASSERT_EQUAL_UINT8(1, onFace);
        for (uint8_t j = 0; j < i; j++)
        {
            TEST_ASSERT_FALSE(sameVec(p, geo.pos(j)));
        }
    }
}

void test_face_center_is_3n()
{
    for (uint8_t f = 0; f < kFaces; f++)
    {
        Vec3 n = geo.normal(f);
        Vec3 c = geo.pos(ledIndex(f, 1, 1));
        TEST_ASSERT_EQUAL_INT16(3 * n.x, c.x);
        TEST_ASSERT_EQUAL_INT16(3 * n.y, c.y);
        TEST_ASSERT_EQUAL_INT16(3 * n.z, c.z);
        TEST_ASSERT_EQUAL_UINT8(f, geo.face(ledIndex(f, 1, 1)));
    }
}

void test_four_symmetric_neighbors()
{
    for (uint8_t i = 0; i < kLeds; i++)
    {
        const uint8_t* nb = geo.neighbors(i);
        for (uint8_t k = 0; k < 4; k++)
        {
            TEST_ASSERT_LESS_THAN_UINT8(kLeds, nb[k]);
            TEST_ASSERT_NOT_EQUAL(i, nb[k]);
            TEST_ASSERT_TRUE(isNeighbor(nb[k], i));
            for (uint8_t m = 0; m < k; m++)
            {
                TEST_ASSERT_NOT_EQUAL(nb[m], nb[k]);
            }
        }
    }
}

void test_net_edges()
{
    for (uint8_t y = 0; y < kSide; y++)
    {
        for (uint8_t f = 2; f <= 4; f++)
        {
            TEST_ASSERT_TRUE(isNeighbor(ledIndex(f - 1, 2, y), ledIndex(f, 0, y)));
        }
        TEST_ASSERT_TRUE(isNeighbor(ledIndex(4, 2, y), ledIndex(1, 0, y)));
    }
    for (uint8_t x = 0; x < kSide; x++)
    {
        TEST_ASSERT_TRUE(isNeighbor(ledIndex(0, x, 2), ledIndex(1, x, 0)));
        TEST_ASSERT_TRUE(isNeighbor(ledIndex(4, x, 2), ledIndex(5, x, 0)));
    }
}

void test_rng_below_in_range()
{
    Rng rng = {0xACE1};
    bool hit[7] = {false};
    for (uint16_t i = 0; i < 1000; i++)
    {
        uint8_t v = rng.below(7);
        TEST_ASSERT_LESS_THAN_UINT8(7, v);
        hit[v] = true;
    }
    for (uint8_t v = 0; v < 7; v++)
    {
        TEST_ASSERT_TRUE(hit[v]);
    }
}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(test_led_index_is_bijection);
    RUN_TEST(test_positions_unique_and_on_surface);
    RUN_TEST(test_face_center_is_3n);
    RUN_TEST(test_four_symmetric_neighbors);
    RUN_TEST(test_net_edges);
    RUN_TEST(test_rng_below_in_range);
    return UNITY_END();
}
