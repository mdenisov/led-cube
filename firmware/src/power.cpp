#include "power.h"

#include <Arduino.h>
#include <adc_math.h>

#include "board.h"

namespace power
{

namespace
{

const uint8_t kSamples = 8;

// readAdc читает канал АЦП с опорой AVCC; mux — значение младших битов ADMUX.
uint16_t readAdc(uint8_t mux)
{
    ADMUX = _BV(REFS0) | mux;
    // первое преобразование после смены канала (особенно на 1,1 В) — неточное, отбрасываем.
    delay(2);
    ADCSRA |= _BV(ADSC);
    while (ADCSRA & _BV(ADSC))
    {
    }
    uint16_t sum = 0;
    for (uint8_t i = 0; i < kSamples; i++)
    {
        ADCSRA |= _BV(ADSC);
        while (ADCSRA & _BV(ADSC))
        {
        }
        sum += ADC;
    }
    return sum / kSamples;
}

} // namespace

void begin()
{
    digitalWrite(PIN_DIN, LOW);
    pinMode(PIN_DIN, OUTPUT);
    digitalWrite(PIN_LED_EN, LOW);
    pinMode(PIN_LED_EN, OUTPUT);
}

void ledsOn()
{
    digitalWrite(PIN_LED_EN, HIGH);
    delay(1);
}

void ledsOff()
{
    digitalWrite(PIN_DIN, LOW);
    digitalWrite(PIN_LED_EN, LOW);
}

uint16_t readVbatMv()
{
    // 0b1110 — внутренний источник 1,1 В.
    uint16_t bandgap = readAdc(0b1110);
    uint16_t vbat = readAdc(ADC_VBAT_CH);
    return cube::vbatMillivolts(vbat, cube::avccMillivolts(bandgap));
}

bool sleepUntilMotion()
{
    // реализуется в задаче 6.
    return false;
}

void sleepForever()
{
}

} // namespace power
