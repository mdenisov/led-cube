#include "osccal_search.h"

namespace cube
{

uint8_t searchOsccal(uint8_t lo, uint8_t hi, uint16_t target, uint16_t (*measure)(uint8_t))
{
    // первый o, при котором measure(o) >= target.
    uint8_t a = lo;
    uint8_t b = hi;
    while (a < b)
    {
        uint8_t m = (uint8_t)(a + (b - a) / 2);
        if (measure(m) >= target)
        {
            b = m;
        }
        else
        {
            a = (uint8_t)(m + 1);
        }
    }

    uint16_t ma = measure(a);
    if (ma < target || a == lo)
    {
        return a;
    }
    uint16_t mb = measure((uint8_t)(a - 1));
    return (uint16_t)(ma - target) <= (uint16_t)(target - mb) ? a : (uint8_t)(a - 1);
}

} // namespace cube
