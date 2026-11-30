#ifndef CUBE_RNG_H
#define CUBE_RNG_H

#include <stdint.h>

namespace cube
{

// Rng — генератор xorshift16; состояние s не должно быть нулём.
struct Rng
{
    uint16_t s;

    uint8_t next()
    {
        s ^= s << 7;
        s ^= s >> 9;
        s ^= s << 8;
        return (uint8_t)(s >> 8);
    }

    // below возвращает число в [0, n).
    uint8_t below(uint8_t n)
    {
        return (uint8_t)(((uint16_t)next() * n) >> 8);
    }
};

} // namespace cube

#endif
