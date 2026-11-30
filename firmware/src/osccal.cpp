#include "osccal.h"

#include <Arduino.h>
#include <osccal_search.h>

#include "settings.h"

namespace osccal
{

namespace
{

// у 0x55 в формате 8N1 спады идут ровно через 2 бита, в том числе на границе байтов.
const uint16_t kTarget = (uint16_t)(F_CPU * 8UL / 9600UL);
const uint16_t kListenMs = 2000;
const uint8_t kMaxOsccal = 127;

// kMaxOverflows — сколько переполнений Timer1 (по 8 мс) ждать очередного фронта.
const uint8_t kMaxOverflows = 2;

bool rxLow()
{
    return !(PIND & _BV(PD0));
}

// waitLevel ждёт уровня на RX; false — таймаут.
bool waitLevel(bool low)
{
    uint8_t overflows = 0;
    TIFR1 = _BV(TOV1);
    while (rxLow() != low)
    {
        if (TIFR1 & _BV(TOV1))
        {
            TIFR1 = _BV(TOV1);
            if (++overflows > kMaxOverflows)
            {
                return false;
            }
        }
    }
    return true;
}

// waitFall ждёт спада на RX и возвращает время по Timer1.
bool waitFall(uint16_t& at)
{
    if (!waitLevel(false) || !waitLevel(true))
    {
        return false;
    }
    at = TCNT1;
    return true;
}

bool near(uint16_t v, uint16_t target)
{
    uint16_t tol = target * 15 / 100;
    return v > target - tol && v < target + tol;
}

// measureBits возвращает длительность 8 бит в тактах или 0, если поток не похож на 0x55.
//
// Интервалы сверяются друг с другом, а не с номиналом: при поиске OSCCAL частота
// уходит далеко от 8 МГц, и замер должен оставаться монотонным.
uint16_t measureBits()
{
    uint16_t first;
    if (!waitFall(first))
    {
        return 0;
    }
    uint16_t prev = first;
    uint16_t ref = 0;
    for (uint8_t i = 0; i < 4; i++)
    {
        uint16_t now;
        if (!waitFall(now))
        {
            return 0;
        }
        uint16_t d = (uint16_t)(now - prev);
        if (ref == 0)
        {
            ref = d;
        }
        else if (!near(d, ref))
        {
            return 0;
        }
        prev = now;
    }
    return (uint16_t)(prev - first);
}

// measureAt выставляет OSCCAL и возвращает медиану трёх замеров.
uint16_t measureAt(uint8_t value)
{
    OSCCAL = value;
    // после смены OSCCAL генератору нужно время устояться; 1 мс при любой частоте RC.
    for (volatile uint16_t i = 0; i < 2000; i++)
    {
    }
    uint16_t a = measureBits();
    uint16_t b = measureBits();
    uint16_t c = measureBits();
    if (a > b)
    {
        uint16_t t = a;
        a = b;
        b = t;
    }
    if (b > c)
    {
        b = c;
    }
    return a > b ? a : b;
}

void txByte(uint8_t b)
{
    while (!(UCSR0A & _BV(UDRE0)))
    {
    }
    UDR0 = b;
}

// reply отправляет "OSCCAL=<n>\n" напрямую через USART: Serial в релизе не нужен, его буферы занимают RAM.
void reply(uint8_t value)
{
    UBRR0 = (uint16_t)(F_CPU / 16 / 9600 - 1);
    UCSR0A = 0;
    UCSR0C = _BV(UCSZ01) | _BV(UCSZ00);
    UCSR0B = _BV(TXEN0);
    const char* p = "OSCCAL=";
    while (*p)
    {
        txByte((uint8_t)*p++);
    }
    char digits[3];
    uint8_t n = 0;
    do
    {
        digits[n++] = (char)('0' + value % 10);
        value /= 10;
    } while (value != 0);
    while (n > 0)
    {
        txByte((uint8_t)digits[--n]);
    }
    txByte('\n');
    // ждём, пока уйдёт последний байт, и отдаём вывод обратно.
    UCSR0A = _BV(TXC0);
    while (!(UCSR0A & _BV(TXC0)))
    {
    }
    UCSR0B = 0;
}

} // namespace

bool runIfRequested()
{
    // RX с подтяжкой: висящий без адаптера вход не должен давать ложных фронтов.
    DDRD &= (uint8_t)~_BV(PD0);
    PORTD |= _BV(PD0);

    uint8_t tccr1a = TCCR1A;
    uint8_t tccr1b = TCCR1B;
    TCCR1A = 0;
    TCCR1B = _BV(CS10);

    bool found = false;
    uint32_t t0 = millis();
    // прерывания здесь не запрещаем: иначе millis() отстаёт и ожидание растягивается в разы,
    // а джиттер от прерывания Timer0 (единицы мкс) много меньше допуска ±15 %.
    while (!found && millis() - t0 < kListenMs)
    {
        // поток считается настоящим, только если 3 замера подряд правдоподобны.
        found = near(measureBits(), kTarget) && near(measureBits(), kTarget) && near(measureBits(), kTarget);
    }

    uint8_t result = OSCCAL;
    if (found)
    {
        uint8_t sreg = SREG;
        cli();
        result = cube::searchOsccal(0, kMaxOsccal, kTarget, measureAt);
        OSCCAL = result;
        SREG = sreg;
        settings::saveOsccal(result);
    }

    TCCR1A = tccr1a;
    TCCR1B = tccr1b;
    if (!found)
    {
        return false;
    }

    // ждём конца потока от хоста, иначе ответ смешается с приёмом.
    uint32_t quiet = millis();
    while (millis() - quiet < 50)
    {
        if (rxLow())
        {
            quiet = millis();
        }
    }
    reply(result);
    return true;
}

} // namespace osccal
