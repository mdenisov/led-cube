// LED Cube rev 1.2: эффекты, жесты, сон и контроль батареи.

#include <Arduino.h>
#include <FastLED.h>
#include <geometry.h>
#include <policy.h>
#include <rng.h>

#include "board.h"
#include "debug.h"
#include "fx/effects.h"
#include "fx/overlay.h"
#include "motion.h"
#include "osccal.h"
#include "power.h"
#include "settings.h"

namespace
{

const uint16_t kTickMs = 20;
const uint16_t kOverlayFrameMs = 40;
const uint16_t kBatteryPeriodMs = 10000;
const uint32_t kNoSensorSleepMs = 60000;
const uint8_t kBatteryStartSamples = 3;

// kUpFilterShift — сглаживание g: новое значение входит с весом 1/4.
const uint8_t kUpFilterShift = 2;

const cube::Vec3 kDefaultUp = {0, 0, 256};

CRGB leds[cube::kLeds];
cube::Geometry geo;
cube::Rng rng = {0xACE1};
cube::PowerPolicy policy;
cube::FallTracker fall;
cube::DeferredSave save;

bool sensorOk = false;
cube::Vec3 up = kDefaultUp;
uint32_t startedAt = 0;
uint32_t tickAt = 0;
uint32_t frameAt = 0;
uint32_t overlayAt = 0;
uint32_t batteryAt = 0;

void sampleBattery(uint8_t n)
{
    for (uint8_t i = 0; i < n; i++)
    {
        uint16_t mv = power::readVbatMv();
        DBG(F("батарея, мВ: "));
        DBGLN(mv);
        policy.onBatterySample(mv, millis());
    }
}

void wake()
{
    power::ledsOn();
    uint32_t now = millis();
    policy.onWake(now);
    sampleBattery(kBatteryStartSamples);
    batteryAt = now;
    frameAt = now - fx::intervalMs();
}

void flashSensorError(fx::Frame& f)
{
    FastLED.setBrightness(LED_BRIGHTNESS);
    for (uint8_t i = 0; i < 4; i++)
    {
        fx::drawSensorError(f, i % 2 == 0);
        FastLED.show();
        delay(200);
    }
}

void readUp(uint32_t now)
{
    if (!sensorOk || fall.inFall(now))
    {
        return;
    }
    cube::Vec3 raw;
    if (!motion::readUp(raw))
    {
        return;
    }
    up.x = (int16_t)(up.x + ((raw.x - up.x) >> kUpFilterShift));
    up.y = (int16_t)(up.y + ((raw.y - up.y) >> kUpFilterShift));
    up.z = (int16_t)(up.z + ((raw.z - up.z) >> kUpFilterShift));
}

void handleEvents(uint32_t now)
{
    if (!sensorOk)
    {
        return;
    }
    uint8_t ev = motion::poll();
    if (ev & motion::FreeFall)
    {
        DBGLN(F("падение"));
        fall.onFreeFall(now);
    }
    if ((ev & motion::DoubleTap) && fall.tapAllowed(now) && policy.state() == cube::PowerState::Active)
    {
        uint8_t next = (uint8_t)((fx::current() + 1) % fx::count());
        DBG(F("эффект: "));
        DBGLN(next);
        fx::select(next);
        save.request(next, now);
    }
    if (ev & motion::Inactivity)
    {
        DBGLN(F("покой, гаснем"));
        policy.onInactivity(now);
    }
    if (ev & motion::Activity)
    {
        policy.onActivity(now);
    }
}

void draw(fx::Frame& f)
{
    uint32_t now = f.now;
    if (policy.state() == cube::PowerState::LowBattery)
    {
        fx::drawLowBattery(f, policy.lowFlashOn(now));
    }
    else if (fall.overlayActive(now))
    {
        // эффект на время мерцания замирает, вспышки гаснут сами за счёт приглушения.
        if (now - overlayAt >= kOverlayFrameMs)
        {
            overlayAt = now;
            fx::drawFallSparkle(f);
        }
    }
    else if (now - frameAt >= fx::intervalMs())
    {
        frameAt = now;
        fx::render(f);
    }
    FastLED.setBrightness(scale8(LED_BRIGHTNESS, policy.brightnessScale(now)));
    FastLED.show();
}

void flushSave()
{
    uint8_t v;
    if (save.flush(v))
    {
        settings::saveEffect(v);
    }
}

void goToSleep()
{
    flushSave();
    FastLED.clear(true);
    if (!sensorOk)
    {
        DBGLN(F("сон до сброса"));
#ifdef CUBE_DEBUG
        Serial.flush();
#endif
        power::sleepForever();
    }
    DBGLN(F("сон"));
#ifdef CUBE_DEBUG
    Serial.flush();
#endif
    if (power::sleepUntilMotion())
    {
        DBGLN(F("проснулся"));
    }
    else
    {
        DBGLN(F("не уснул: датчик уже сообщил о движении"));
    }
    // в обоих случаях светодиоды уже выключены — просыпаемся заново.
    wake();
}

} // namespace

void setup()
{
    osccal::runIfRequested();
    settings::begin();
    DBG_BEGIN();
    if (!settings::hasOsccal())
    {
        DBGLN(F("OSCCAL не откалиброван, заводское значение"));
    }

    power::begin();
    geo.init();
    power::ledsOn();
    FastLED.addLeds<WS2812B, PIN_DIN, GRB>(leds, cube::kLeds);
    FastLED.setMaxPowerInVoltsAndMilliamps(5, LED_MAX_MA);

    sensorOk = motion::begin();
    DBG(F("датчик: "));
    DBGLN(sensorOk ? F("ok") : F("нет ответа"));

    uint16_t seed = (uint16_t)(power::readVbatMv() ^ micros());
    rng.s = seed != 0 ? seed : 0xACE1;

    fx::Frame f = {leds, &geo, up, millis(), &rng};
    if (!sensorOk)
    {
        flashSensorError(f);
    }

    fx::select(settings::effect(fx::count()));
    startedAt = millis();
    wake();
}

void loop()
{
    uint32_t now = millis();
    if (now - tickAt < kTickMs)
    {
        return;
    }
    tickAt = now;

    handleEvents(now);
    readUp(now);

    if (now - batteryAt >= kBatteryPeriodMs)
    {
        batteryAt = now;
        sampleBattery(1);
    }
    if (!sensorOk && now - startedAt >= kNoSensorSleepMs)
    {
        policy.onInactivity(now);
    }
    policy.tick(now);

    fx::Frame f = {leds, &geo, sensorOk ? up : kDefaultUp, now, &rng};
    draw(f);

    uint8_t v;
    if (save.due(now, v))
    {
        DBGLN(F("эффект сохранён"));
        settings::saveEffect(v);
    }

    if (policy.state() == cube::PowerState::Sleep)
    {
        goToSleep();
    }
}
