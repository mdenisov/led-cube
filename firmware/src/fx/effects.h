#ifndef FX_EFFECTS_H
#define FX_EFFECTS_H

#include <FastLED.h>
#include <geometry.h>
#include <rng.h>
#include <vec3.h>

namespace fx
{

// Frame — всё, что эффекту нужно для отрисовки кадра.
struct Frame
{
    CRGB* leds; // cube::kLeds штук
    const cube::Geometry* geo;
    cube::Vec3 up; // ускорение, 1 g ≈ 256; в покое направлено вверх
    uint32_t now;
    cube::Rng* rng;
};

uint8_t count();

// select переключает эффект и сбрасывает его состояние; id вне диапазона — эффект 0.
void select(uint8_t id);

uint8_t current();

// intervalMs возвращает период кадра текущего эффекта.
uint16_t intervalMs();

void render(Frame& f);

} // namespace fx

#endif
