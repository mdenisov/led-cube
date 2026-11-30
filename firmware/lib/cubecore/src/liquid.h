#ifndef CUBE_LIQUID_H
#define CUBE_LIQUID_H

#include <stdint.h>

#include "geometry.h"
#include "vec3.h"

namespace cube
{

// normalizeUp приводит вектор «вверх» к длине 256; слишком короткий заменяется на (0, 0, 256).
Vec3 normalizeUp(Vec3 up);

// heights считает высоту каждого светодиода вдоль нормированного вектора «вверх».
void heights(const Geometry& g, Vec3 up, int16_t h[kLeds]);

// Slosh — инерция поверхности жидкости: пружина с демпфером, один шаг на кадр 20 мс.
class Slosh
{
public:
    void reset(Vec3 up);
    void step(Vec3 target);
    Vec3 value() const;

private:
    int32_t _p[3]; // положение, Q8
    int32_t _v[3]; // скорость, Q8
};

// liquidFill заполняет нижнюю половину куба: 255 — глубоко, 128 — поверхность, 0 — сухо.
void liquidFill(const Geometry& g, Vec3 up, uint8_t fill[kLeds]);

} // namespace cube

#endif
