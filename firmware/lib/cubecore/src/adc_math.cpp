#include "adc_math.h"

namespace cube
{

uint16_t avccMillivolts(uint16_t adcBandgap)
{
    if (adcBandgap == 0)
    {
        return 0;
    }
    return (uint16_t)(1100UL * 1023 / adcBandgap);
}

uint16_t vbatMillivolts(uint16_t adc6, uint16_t avccMv)
{
    return (uint16_t)((uint32_t)adc6 * avccMv * 2 / 1023);
}

} // namespace cube
