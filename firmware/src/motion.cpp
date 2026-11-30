#include "motion.h"

#include <Arduino.h>

#include "adxl345.h"
#include "board.h"

namespace motion
{

namespace
{

// режим измерения выключается на время перенастройки, чтобы не ловить ложные события.
void standby()
{
    adxl::write(adxl::REG_POWER_CTL, 0x00);
}

void measure()
{
    adxl::write(adxl::REG_POWER_CTL, 0x08);
}

} // namespace

bool begin()
{
    pinMode(PIN_ADXL_INT, INPUT);
    if (!adxl::begin())
    {
        return false;
    }
    configureActive();
    return true;
}

void configureActive()
{
    standby();
    // FULL_RES, ±2 g (1 g ≈ 256), INT активный высокий.
    adxl::write(adxl::REG_DATA_FORMAT, 0x08);
    adxl::write(adxl::REG_BW_RATE, 0x0A);

    // двойной стук по оси Z: 3,1 g, до 9,4 мс, пауза 100 мс, окно 250 мс.
    adxl::write(adxl::REG_THRESH_TAP, 50);
    adxl::write(adxl::REG_DUR, 15);
    adxl::write(adxl::REG_LATENT, 80);
    adxl::write(adxl::REG_WINDOW, 200);
    adxl::write(adxl::REG_TAP_AXES, 0x01);

    // активность 0,25 g, покой 0,19 g дольше 20 с; все оси, AC-режим.
    adxl::write(adxl::REG_THRESH_ACT, 4);
    adxl::write(adxl::REG_THRESH_INACT, 3);
    adxl::write(adxl::REG_TIME_INACT, 20);
    adxl::write(adxl::REG_ACT_INACT_CTL, 0xFF);

    // свободное падение: меньше 0,375 g дольше 100 мс.
    adxl::write(adxl::REG_THRESH_FF, 6);
    adxl::write(adxl::REG_TIME_FF, 20);

    adxl::write(adxl::REG_INT_MAP, 0x00);
    adxl::write(adxl::REG_INT_ENABLE,
                adxl::INT_DOUBLE_TAP | adxl::INT_FREE_FALL | adxl::INT_ACTIVITY | adxl::INT_INACTIVITY);
    adxl::read(adxl::REG_INT_SOURCE);
    measure();
}

void configureSleep()
{
    standby();
    adxl::write(adxl::REG_BW_RATE, 0x17);
    adxl::write(adxl::REG_INT_ENABLE, adxl::INT_ACTIVITY);
    adxl::read(adxl::REG_INT_SOURCE);
    measure();
}

uint8_t poll()
{
    if (!intLineHigh())
    {
        return None;
    }
    uint8_t src = adxl::read(adxl::REG_INT_SOURCE);
    uint8_t ev = None;
    if (src & adxl::INT_DOUBLE_TAP)
    {
        ev |= DoubleTap;
    }
    if (src & adxl::INT_FREE_FALL)
    {
        ev |= FreeFall;
    }
    if (src & adxl::INT_ACTIVITY)
    {
        ev |= Activity;
    }
    if (src & adxl::INT_INACTIVITY)
    {
        ev |= Inactivity;
    }
    return ev;
}

bool readUp(cube::Vec3& up)
{
    return adxl::readXYZ(up);
}

bool intLineHigh()
{
    return digitalRead(PIN_ADXL_INT) == HIGH;
}

} // namespace motion
