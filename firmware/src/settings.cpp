#include "settings.h"

#include <EEPROM.h>
#include <policy.h>

namespace settings
{

namespace
{

// раскладка EEPROM.
const int kAddrMagic = 0;
const int kAddrOsccal = 1;
const int kAddrEffect = 2;

const uint8_t kMagic = 0xC2;
const uint8_t kNoOsccal = 0xFF;

} // namespace

void begin()
{
    if (EEPROM.read(kAddrMagic) != kMagic)
    {
        // OSCCAL не трогаем: калибровка могла пройти до первой записи разметки.
        EEPROM.update(kAddrEffect, 0);
        EEPROM.update(kAddrMagic, kMagic);
    }
    if (hasOsccal())
    {
        OSCCAL = EEPROM.read(kAddrOsccal);
    }
}

uint8_t effect(uint8_t count)
{
    return cube::validEffect(EEPROM.read(kAddrEffect), count);
}

void saveEffect(uint8_t e)
{
    EEPROM.update(kAddrEffect, e);
}

void saveOsccal(uint8_t v)
{
    EEPROM.update(kAddrOsccal, v);
}

bool hasOsccal()
{
    return EEPROM.read(kAddrOsccal) != kNoOsccal;
}

} // namespace settings
