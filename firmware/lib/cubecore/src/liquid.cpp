#include "liquid.h"

namespace cube
{

namespace
{

// жёсткость и демпфирование Slosh в долях 1/256: ζ ≈ 0,35, период ≈ 25 кадров.
const int32_t kSpring = 16;
const int32_t kDamping = 45;
const uint16_t kMinUpLength = 16;

uint16_t isqrt32(uint32_t v)
{
    uint32_t r = 0;
    uint32_t bit = 1UL << 30;
    while (bit > v)
    {
        bit >>= 2;
    }
    while (bit != 0)
    {
        if (v >= r + bit)
        {
            v -= r + bit;
            r = (r >> 1) + bit;
        }
        else
        {
            r >>= 1;
        }
        bit >>= 2;
    }
    return (uint16_t)r;
}

} // namespace

Vec3 normalizeUp(Vec3 up)
{
    uint32_t len2 = (uint32_t)((int32_t)up.x * up.x) + (uint32_t)((int32_t)up.y * up.y) +
                    (uint32_t)((int32_t)up.z * up.z);
    uint16_t len = isqrt32(len2);
    if (len < kMinUpLength)
    {
        Vec3 def = {0, 0, 256};
        return def;
    }
    Vec3 n = {(int16_t)((int32_t)up.x * 256 / len), (int16_t)((int32_t)up.y * 256 / len),
              (int16_t)((int32_t)up.z * 256 / len)};
    return n;
}

void heights(const Geometry& g, Vec3 up, int16_t h[kLeds])
{
    Vec3 u = normalizeUp(up);
    for (uint8_t i = 0; i < kLeds; i++)
    {
        Vec3 p = g.pos(i);
        h[i] = (int16_t)((int32_t)p.x * u.x + (int32_t)p.y * u.y + (int32_t)p.z * u.z);
    }
}

void Slosh::reset(Vec3 up)
{
    int16_t c[3] = {up.x, up.y, up.z};
    for (uint8_t k = 0; k < 3; k++)
    {
        _p[k] = (int32_t)c[k] * 256;
        _v[k] = 0;
    }
}

void Slosh::step(Vec3 target)
{
    int16_t t[3] = {target.x, target.y, target.z};
    for (uint8_t k = 0; k < 3; k++)
    {
        int32_t acc = (((int32_t)t[k] * 256 - _p[k]) * kSpring - _v[k] * kDamping) / 256;
        _v[k] += acc;
        _p[k] += _v[k];
    }
}

Vec3 Slosh::value() const
{
    Vec3 v = {(int16_t)(_p[0] / 256), (int16_t)(_p[1] / 256), (int16_t)(_p[2] / 256)};
    return v;
}

void liquidFill(const Geometry& g, Vec3 up, uint8_t fill[kLeds])
{
    int16_t h[kLeds];
    heights(g, up, h);

    // уровень — медиана высот: ниже него ровно половина светодиодов.
    int16_t s[kLeds];
    for (uint8_t i = 0; i < kLeds; i++)
    {
        int16_t v = h[i];
        uint8_t j = i;
        while (j > 0 && s[j - 1] > v)
        {
            s[j] = s[j - 1];
            j--;
        }
        s[j] = v;
    }
    int16_t level = (int16_t)(((int32_t)s[kLeds / 2 - 1] + s[kLeds / 2]) / 2);

    for (uint8_t i = 0; i < kLeds; i++)
    {
        int32_t f = 128 + ((int32_t)level - h[i]) / 2;
        fill[i] = (uint8_t)(f < 0 ? 0 : (f > 255 ? 255 : f));
    }
}

} // namespace cube
