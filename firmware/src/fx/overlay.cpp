#include "overlay.h"

namespace fx
{

namespace
{

// kSparkleChance — вероятность вспышки светодиода за кадр, из 256.
const uint8_t kSparkleChance = 80;

// kDimScale — во сколько приглушить эффект под вспышками (из 256).
const uint8_t kDimScale = 64;

} // namespace

void drawFallSparkle(Frame& f)
{
    for (uint8_t i = 0; i < cube::kLeds; i++)
    {
        if (f.rng->next() < kSparkleChance)
        {
            f.leds[i] = CRGB::White;
        }
        else
        {
            f.leds[i].nscale8(kDimScale);
        }
    }
}

void drawLowBattery(Frame& f, bool on)
{
    fill_solid(f.leds, cube::kLeds, on ? CRGB(CRGB::Red) : CRGB(CRGB::Black));
}

void drawSensorError(Frame& f, bool on)
{
    drawLowBattery(f, on);
}

} // namespace fx
