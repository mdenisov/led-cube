#ifndef POWER_H
#define POWER_H

#include <stdint.h>

namespace power
{

// begin настраивает выводы питания светодиодов; светодиоды выключены.
void begin();

// ledsOn включает питание светодиодов и буфера DIN.
void ledsOn();

// ledsOff выключает питание светодиодов; DIN предварительно в LOW, чтобы не питать буфер через вход.
void ledsOff();

// readVbatMv измеряет напряжение аккумулятора с поправкой на реальное AVCC.
uint16_t readVbatMv();

// sleepUntilMotion усыпляет МК до движения кубика.
//
// false — не уснул: линия прерывания датчика уже активна, иначе пробуждения не будет.
bool sleepUntilMotion();

// sleepForever усыпляет МК без пробуждения (выйти можно только сбросом питания).
void sleepForever();

} // namespace power

#endif
