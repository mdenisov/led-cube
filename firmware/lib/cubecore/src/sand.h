#ifndef CUBE_SAND_H
#define CUBE_SAND_H

#include <stdint.h>

#include "geometry.h"
#include "rng.h"
#include "vec3.h"

namespace cube
{

const uint8_t kSandGrains = 18;

// kSandMinDrop — минимальный перепад высоты (при |up| = 256), чтобы песчинка считала соседа ниже.
const int16_t kSandMinDrop = 64;

// Sand — песчинки в ячейках-светодиодах, пересыпаются вниз по поверхности куба.
class Sand
{
public:
    // init раскладывает kSandGrains песчинок по случайным ячейкам, id цветов 1..kSandGrains.
    void init(Rng& rng);

    // step сдвигает каждую песчинку не больше чем на одну ячейку; true — если хоть одна сдвинулась.
    bool step(const Geometry& g, Vec3 up, Rng& rng);

    // cell возвращает 0 для пустой ячейки, иначе id песчинки.
    uint8_t cell(uint8_t led) const;

    void clear();
    void place(uint8_t led, uint8_t id);

private:
    uint8_t _cells[kLeds];

    uint8_t _target(const Geometry& g, const int16_t h[kLeds], uint8_t c, Rng& rng) const;
};

} // namespace cube

#endif
