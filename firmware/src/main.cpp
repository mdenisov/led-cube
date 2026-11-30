// Временная проверка датчика и сна rev 1.2: в отладке печатает события и ускорение.
// Заменяется полноценной прошивкой в задаче 9 плана.

#include <Arduino.h>
#include <FastLED.h>

#include "board.h"
#include "debug.h"
#include "motion.h"
#include "osccal.h"
#include "power.h"
#include "settings.h"

static CRGB leds[54];

static void lightUp()
{
    power::ledsOn();
    fill_solid(leds, 54, CRGB(40, 40, 40));
    FastLED.show();
}

void setup()
{
    osccal::runIfRequested();
    settings::begin();
    DBG_BEGIN();
    power::begin();
    FastLED.addLeds<WS2812B, PIN_DIN, GRB>(leds, 54);
    FastLED.setBrightness(LED_BRIGHTNESS);
    FastLED.setMaxPowerInVoltsAndMilliamps(5, LED_MAX_MA);
    DBG("датчик: ");
    DBGLN(motion::begin());
    lightUp();
}

void loop()
{
    uint8_t ev = motion::poll();
    if (ev != motion::None)
    {
        DBG("события: ");
        DBGLN(ev, BIN);
    }
    if (ev & motion::Inactivity)
    {
        DBGLN("сон");
#ifdef CUBE_DEBUG
        Serial.flush();
#endif
        DBGLN(power::sleepUntilMotion() ? "проснулся" : "не уснул");
        lightUp();
    }

    static uint32_t t = 0;
    if (millis() - t >= 200)
    {
        t = millis();
        cube::Vec3 up;
        if (motion::readUp(up))
        {
            DBG(up.x);
            DBG(' ');
            DBG(up.y);
            DBG(' ');
            DBGLN(up.z);
        }
    }
}
