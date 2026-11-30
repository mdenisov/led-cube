#ifndef SETTINGS_H
#define SETTINGS_H

#include <stdint.h>

namespace settings
{

// begin проверяет разметку EEPROM и применяет сохранённую калибровку OSCCAL.
//
// Вызывать до Serial и FastLED: от OSCCAL зависят тайминги UART и WS2812.
void begin();

// effect возвращает сохранённый номер эффекта или 0, если он не меньше count.
uint8_t effect(uint8_t count);

void saveEffect(uint8_t e);

void saveOsccal(uint8_t v);

// hasOsccal — калибровка уже выполнялась на этой плате.
bool hasOsccal();

} // namespace settings

#endif
