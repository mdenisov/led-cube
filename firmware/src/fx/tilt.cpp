#include "tilt.h"

#include <liquid.h>
#include <sand.h>

namespace fx
{

namespace
{

cube::Slosh slosh;
cube::Sand sand;
bool started = false;

// faceUp возвращает грань, внешняя нормаль которой ближе всего к «вверх».
uint8_t faceUp(const cube::Geometry& g, cube::Vec3 up)
{
    uint8_t best = 0;
    int16_t bestDot = INT16_MIN;
    for (uint8_t f = 0; f < cube::kFaces; f++)
    {
        cube::Vec3 n = g.normal(f);
        int16_t d = (int16_t)(n.x * up.x + n.y * up.y + n.z * up.z);
        if (d > bestDot)
        {
            bestDot = d;
            best = f;
        }
    }
    return best;
}

} // namespace

void resetTilt()
{
    started = false;
}

void renderLiquid(Frame& f)
{
    if (!started)
    {
        slosh.reset(cube::normalizeUp(f.up));
        started = true;
    }
    slosh.step(cube::normalizeUp(f.up));

    uint8_t fill[cube::kLeds];
    cube::liquidFill(*f.geo, slosh.value(), fill);

    // оттенок плывёт на полный круг примерно за минуту.
    uint8_t hue = (uint8_t)(f.now / 235);
    for (uint8_t i = 0; i < cube::kLeds; i++)
    {
        f.leds[i] = CHSV((uint8_t)(hue + (255 - fill[i]) / 4), 255, fill[i]);
    }
}

void renderSand(Frame& f)
{
    if (!started)
    {
        sand.init(*f.rng);
        started = true;
    }
    sand.step(*f.geo, f.up, *f.rng);

    for (uint8_t i = 0; i < cube::kLeds; i++)
    {
        uint8_t id = sand.cell(i);
        f.leds[i] = id == 0 ? CRGB(CRGB::Black) : CRGB(CHSV((uint8_t)(id * 14), 220, 255));
    }
}

void renderOrientation(Frame& f)
{
    fill_solid(f.leds, cube::kLeds, CRGB::Black);
    uint8_t top = faceUp(*f.geo, f.up);
    for (uint8_t y = 0; y < cube::kSide; y++)
    {
        for (uint8_t x = 0; x < cube::kSide; x++)
        {
            f.leds[cube::ledIndex(top, x, y)] = CRGB(40, 40, 40);
        }
    }
    f.leds[cube::ledIndex(top, 0, 0)] = CRGB::Red;
    f.leds[cube::ledIndex(top, 2, 0)] = CRGB::Green;
}

} // namespace fx
