#ifndef CUBE_POLICY_H
#define CUBE_POLICY_H

#include <stdint.h>

namespace cube
{

enum class PowerState : uint8_t
{
    Active,
    FadingOut,
    LowBattery,
    Sleep
};

// PowerPolicy решает, когда гаснуть и засыпать, и считает множитель яркости.
//
// Время — millis(); все интервалы считаются как now - t, поэтому переполнение безопасно.
class PowerPolicy
{
public:
    static const uint16_t kFadeInMs = 1000;
    static const uint16_t kFadeOutMs = 1500;
    static const uint16_t kLowFlashMs = 1500;
    static const uint16_t kLowFlashPeriodMs = 500;
    static const uint16_t kLowMv = 3300;
    static const uint8_t kLowSamples = 3;

    // onWake — старт или пробуждение: Active, яркость растёт с нуля.
    void onWake(uint32_t now);

    // onInactivity — датчик сообщил о покое: Active → FadingOut.
    void onInactivity(uint32_t now);

    // onActivity — движение во время затухания: FadingOut → Active с текущей яркости.
    void onActivity(uint32_t now);

    // onBatterySample — kLowSamples замеров подряд ниже kLowMv переводят в LowBattery.
    void onBatterySample(uint16_t mv, uint32_t now);

    // tick переводит FadingOut и LowBattery в Sleep по истечении времени.
    void tick(uint32_t now);

    PowerState state() const;

    // brightnessScale возвращает множитель яркости 0..255.
    uint8_t brightnessScale(uint32_t now) const;

    // lowFlashOn — фаза вспышек при разряженной батарее.
    bool lowFlashOn(uint32_t now) const;

private:
    PowerState _state = PowerState::Sleep;
    uint32_t _t0 = 0;
    uint8_t _from = 0;
    uint8_t _lowCount = 0;
};

// FallTracker помнит последнее свободное падение.
class FallTracker
{
public:
    static const uint16_t kOverlayMs = 1500;
    static const uint16_t kTapBlockMs = 500;
    static const uint16_t kInFallMs = 200;

    void onFreeFall(uint32_t now);

    // overlayActive — показывать мерцание поверх эффекта.
    bool overlayActive(uint32_t now) const;

    // tapAllowed — false сразу после падения: удар о стол не должен листать эффекты.
    bool tapAllowed(uint32_t now) const;

    // inFall — кубик ещё в воздухе, вектор g не обновлять.
    bool inFall(uint32_t now) const;

private:
    bool _seen = false;
    uint32_t _t = 0;

    bool _within(uint32_t now, uint16_t ms) const;
};

// DeferredSave откладывает запись номера эффекта в EEPROM, пока пользователь листает.
class DeferredSave
{
public:
    static const uint16_t kDelayMs = 5000;

    void request(uint8_t value, uint32_t now);

    // due возвращает true один раз, через kDelayMs после последнего request.
    bool due(uint32_t now, uint8_t& value);

    // flush забирает отложенное значение немедленно (перед сном).
    bool flush(uint8_t& value);

private:
    bool _pending = false;
    uint8_t _value = 0;
    uint32_t _t = 0;
};

// validEffect возвращает сохранённый номер эффекта или 0, если он вне диапазона.
uint8_t validEffect(uint8_t stored, uint8_t count);

} // namespace cube

#endif
