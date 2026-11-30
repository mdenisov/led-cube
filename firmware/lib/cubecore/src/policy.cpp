#include "policy.h"

namespace cube
{

void PowerPolicy::onWake(uint32_t now)
{
    _state = PowerState::Active;
    _t0 = now;
    _from = 0;
    _lowCount = 0;
}

void PowerPolicy::onInactivity(uint32_t now)
{
    if (_state != PowerState::Active)
    {
        return;
    }
    _from = brightnessScale(now);
    _t0 = now;
    _state = PowerState::FadingOut;
}

void PowerPolicy::onActivity(uint32_t now)
{
    if (_state != PowerState::FadingOut)
    {
        return;
    }
    _from = brightnessScale(now);
    _t0 = now;
    _state = PowerState::Active;
}

void PowerPolicy::onBatterySample(uint16_t mv, uint32_t now)
{
    if (mv >= kLowMv)
    {
        _lowCount = 0;
        return;
    }
    if (_lowCount < kLowSamples)
    {
        _lowCount++;
    }
    if (_lowCount >= kLowSamples && _state != PowerState::LowBattery && _state != PowerState::Sleep)
    {
        _state = PowerState::LowBattery;
        _t0 = now;
    }
}

void PowerPolicy::tick(uint32_t now)
{
    if (_state == PowerState::FadingOut && brightnessScale(now) == 0)
    {
        _state = PowerState::Sleep;
    }
    else if (_state == PowerState::LowBattery && now - _t0 >= kLowFlashMs)
    {
        _state = PowerState::Sleep;
    }
}

PowerState PowerPolicy::state() const
{
    return _state;
}

uint8_t PowerPolicy::brightnessScale(uint32_t now) const
{
    uint32_t dt = now - _t0;
    // дальше самого длинного перехода время не нужно; ограничение защищает dt·255 от переполнения.
    if (dt > kFadeOutMs)
    {
        dt = kFadeOutMs;
    }
    switch (_state)
    {
    case PowerState::Active:
    {
        uint32_t v = _from + dt * 255 / kFadeInMs;
        return (uint8_t)(v > 255 ? 255 : v);
    }
    case PowerState::FadingOut:
    {
        uint32_t d = dt * 255 / kFadeOutMs;
        return (uint8_t)(d >= _from ? 0 : _from - d);
    }
    case PowerState::LowBattery:
        return 255;
    default:
        return 0;
    }
}

bool PowerPolicy::lowFlashOn(uint32_t now) const
{
    return (now - _t0) % kLowFlashPeriodMs < kLowFlashPeriodMs / 2;
}

void FallTracker::onFreeFall(uint32_t now)
{
    _seen = true;
    _t = now;
}

bool FallTracker::_within(uint32_t now, uint16_t ms) const
{
    return _seen && now - _t < ms;
}

bool FallTracker::overlayActive(uint32_t now) const
{
    return _within(now, kOverlayMs);
}

bool FallTracker::tapAllowed(uint32_t now) const
{
    return !_within(now, kTapBlockMs);
}

bool FallTracker::inFall(uint32_t now) const
{
    return _within(now, kInFallMs);
}

void DeferredSave::request(uint8_t value, uint32_t now)
{
    _pending = true;
    _value = value;
    _t = now;
}

bool DeferredSave::due(uint32_t now, uint8_t& value)
{
    if (!_pending || now - _t < kDelayMs)
    {
        return false;
    }
    return flush(value);
}

bool DeferredSave::flush(uint8_t& value)
{
    if (!_pending)
    {
        return false;
    }
    _pending = false;
    value = _value;
    return true;
}

uint8_t validEffect(uint8_t stored, uint8_t count)
{
    return stored < count ? stored : 0;
}

} // namespace cube
