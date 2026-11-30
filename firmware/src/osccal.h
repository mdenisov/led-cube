#ifndef OSCCAL_CAL_H
#define OSCCAL_CAL_H

// Калибровка внутреннего RC-генератора по UART: хост шлёт поток 0x55 на 9600 бод.
namespace osccal
{

// runIfRequested ждёт до 2 с поток 0x55 на RX; если он пришёл — калибрует OSCCAL,
// сохраняет в EEPROM, отвечает "OSCCAL=<n>\n" и возвращает true.
//
// Вызывать первым в setup(), до Serial.
bool runIfRequested();

} // namespace osccal

#endif
