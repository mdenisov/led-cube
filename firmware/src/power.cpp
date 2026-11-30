#include "power.h"

#include <Arduino.h>
#include <adc_math.h>
#include <avr/power.h>
#include <avr/sleep.h>

#include "board.h"
#include "motion.h"

// прерывание нужно только чтобы разбудить МК.
EMPTY_INTERRUPT(PCINT2_vect)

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
    motion::configureSleep();
    ledsOff();

    uint8_t adcsra = ADCSRA;
    ADCSRA = 0;
    power_adc_disable();

    // пробуждение — pin change на PD2 (PCINT18): работает в power-down при любом фронте.
    PCIFR = _BV(PCIF2);
    PCMSK2 |= _BV(PCINT18);
    PCICR |= _BV(PCIE2);

    cli();
    // если датчик уже поднял INT1, фронта не будет — засыпать нельзя.
    bool slept = !motion::intLineHigh();
    if (slept)
    {
        set_sleep_mode(SLEEP_MODE_PWR_DOWN);
        sleep_enable();
        sleep_bod_disable();
        sei();
        sleep_cpu();
        sleep_disable();
    }
    sei();

    PCICR &= (uint8_t)~_BV(PCIE2);
    PCMSK2 &= (uint8_t)~_BV(PCINT18);

    power_adc_enable();
    ADCSRA = adcsra;
    motion::configureActive();
    return slept;
}

void sleepForever()
{
    ledsOff();
    ADCSRA = 0;
    power_all_disable();
    cli();
    set_sleep_mode(SLEEP_MODE_PWR_DOWN);
    sleep_enable();
    sleep_bod_disable();
    sleep_cpu();
}

} // namespace power
