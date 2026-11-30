#ifndef CUBE_GEOMETRY_H
#define CUBE_GEOMETRY_H

#include <stdint.h>

#include "vec3.h"

namespace cube
{

const uint8_t kFaces = 6;
const uint8_t kSide = 3;
const uint8_t kLeds = 54;

// ledIndex возвращает номер светодиода в цепочке по грани и координатам внутри грани.
uint8_t ledIndex(uint8_t face, uint8_t x, uint8_t y);

// Geometry хранит 3D-координаты светодиодов и соседей по поверхности куба.
//
// Координаты в удвоенных единицах шага: центр грани — 3·n, пиксели на смещениях −2, 0, +2.
class Geometry
{
public:
    // init считает координаты и соседей; вызывать один раз при старте.
    void init();

    Vec3 pos(uint8_t led) const;

    // neighbors возвращает ровно 4 соседних светодиода (в грани и через ребро).
    const uint8_t* neighbors(uint8_t led) const;

    uint8_t face(uint8_t led) const;

    // normal возвращает внешнюю нормаль грани (±1 по одной оси).
    Vec3 normal(uint8_t face) const;

private:
    int8_t _pos[kLeds][3];
    uint8_t _nb[kLeds][4];
};

} // namespace cube

#endif
