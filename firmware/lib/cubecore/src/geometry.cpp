#include "geometry.h"

#include "cube_pgm.h"

namespace cube
{

namespace
{

// kMatrix — номер светодиода по [грань][y][x], разводка плат rev 1.1/1.2.
const uint8_t kMatrix[kFaces][kSide][kSide] PROGMEM = {
    {{2, 1, 0}, {5, 4, 3}, {8, 7, 6}},
    {{11, 10, 9}, {14, 13, 12}, {17, 16, 15}},
    {{20, 19, 18}, {23, 22, 21}, {26, 25, 24}},
    {{29, 28, 27}, {32, 31, 30}, {35, 34, 33}},
    {{38, 37, 36}, {41, 40, 39}, {44, 43, 42}},
    {{53, 52, 51}, {50, 49, 48}, {47, 46, 45}},
};

// kFaceAxes — оси грани в системе ADXL345: нормаль n, направление роста x (a) и y (b).
// Ориентация граней — из whichSideUp() rev 1.1, развёртка — из шапки main.cpp.
// Повороты матриц внутри граней проверяются на плате режимом ориентации.
const int8_t kFaceAxes[kFaces][3][3] PROGMEM = {
    {{0, 0, -1}, {0, -1, 0}, {1, 0, 0}},
    {{1, 0, 0}, {0, -1, 0}, {0, 0, 1}},
    {{0, -1, 0}, {-1, 0, 0}, {0, 0, 1}},
    {{-1, 0, 0}, {0, 1, 0}, {0, 0, 1}},
    {{0, 1, 0}, {1, 0, 0}, {0, 0, 1}},
    {{0, 0, 1}, {1, 0, 0}, {0, -1, 0}},
};

int8_t axis(uint8_t face, uint8_t vec, uint8_t comp)
{
    return (int8_t)pgm_read_byte(&kFaceAxes[face][vec][comp]);
}

} // namespace

uint8_t ledIndex(uint8_t face, uint8_t x, uint8_t y)
{
    return pgm_read_byte(&kMatrix[face][y][x]);
}

void Geometry::init()
{
    for (uint8_t f = 0; f < kFaces; f++)
    {
        for (uint8_t y = 0; y < kSide; y++)
        {
            for (uint8_t x = 0; x < kSide; x++)
            {
                uint8_t i = ledIndex(f, x, y);
                int8_t dx = (int8_t)(2 * x - 2);
                int8_t dy = (int8_t)(2 * y - 2);
                for (uint8_t c = 0; c < 3; c++)
                {
                    _pos[i][c] = (int8_t)(3 * axis(f, 0, c) + dx * axis(f, 1, c) + dy * axis(f, 2, c));
                }
            }
        }
    }

    // соседи — светодиоды на расстоянии не больше одного шага (в квадрате ≤ 4).
    for (uint8_t i = 0; i < kLeds; i++)
    {
        uint8_t n = 0;
        for (uint8_t j = 0; j < kLeds && n < 4; j++)
        {
            if (i == j)
            {
                continue;
            }
            int16_t d = 0;
            for (uint8_t c = 0; c < 3; c++)
            {
                int16_t k = (int16_t)(_pos[i][c] - _pos[j][c]);
                d = (int16_t)(d + k * k);
            }
            if (d <= 4)
            {
                _nb[i][n++] = j;
            }
        }
    }
}

Vec3 Geometry::pos(uint8_t led) const
{
    Vec3 v = {_pos[led][0], _pos[led][1], _pos[led][2]};
    return v;
}

const uint8_t* Geometry::neighbors(uint8_t led) const
{
    return _nb[led];
}

uint8_t Geometry::face(uint8_t led) const
{
    return led / (kSide * kSide);
}

Vec3 Geometry::normal(uint8_t face) const
{
    Vec3 v = {axis(face, 0, 0), axis(face, 0, 1), axis(face, 0, 2)};
    return v;
}

} // namespace cube
