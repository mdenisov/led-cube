// Временная проверка платформы rev 1.2: все светодиоды тускло-белые, в отладке — напряжение АКБ.
// Заменяется полноценной прошивкой в задаче 9 плана.

#include <Arduino.h>
#include <FastLED.h>

#include "board.h"
#include "debug.h"
#include "power.h"
#include "settings.h"

static CRGB leds[54];

void setup()
{
    settings::begin();
    DBG_BEGIN();
    power::begin();
    power::ledsOn();

    FastLED.addLeds<WS2812B, PIN_DIN, GRB>(leds, 54);
    FastLED.setBrightness(LED_BRIGHTNESS);
    FastLED.setMaxPowerInVoltsAndMilliamps(5, LED_MAX_MA);
    fill_solid(leds, 54, CRGB(40, 40, 40));
    FastLED.show();
}

void loop()
{
    static uint32_t t = 0;
    if (millis() - t >= 1000)
    {
        t = millis();
        DBG("vbat, мВ: ");
        DBGLN(power::readVbatMv());
    }
}
