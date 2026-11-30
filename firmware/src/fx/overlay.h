#ifndef FX_OVERLAY_H
#define FX_OVERLAY_H

#include "effects.h"

// Индикация поверх эффектов или вместо них.
namespace fx
{

// drawFallSparkle — мерцание при свободном падении: эффект приглушён, случайные белые вспышки.
void drawFallSparkle(Frame& f);

// drawLowBattery — разряженная батарея: весь кубик красный (on) или чёрный.
void drawLowBattery(Frame& f, bool on);

// drawSensorError — датчик не отвечает: красные вспышки, ритм задаёт main.
void drawSensorError(Frame& f, bool on);

} // namespace fx

#endif
