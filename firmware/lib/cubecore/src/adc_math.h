#ifndef CUBE_ADC_MATH_H
#define CUBE_ADC_MATH_H

#include <stdint.h>

namespace cube
{

// avccMillivolts пересчитывает замер внутреннего источника 1,1 В (опора AVCC) в напряжение AVCC.
uint16_t avccMillivolts(uint16_t adcBandgap);

// vbatMillivolts пересчитывает замер ADC6 (делитель 1:2) в напряжение аккумулятора.
uint16_t vbatMillivolts(uint16_t adc6, uint16_t avccMv);

} // namespace cube

#endif
