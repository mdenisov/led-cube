#ifndef FX_TILT_H
#define FX_TILT_H

#include "effects.h"

// Эффекты от наклона; вызываются только из реестра effects.cpp.
namespace fx
{

// resetTilt сбрасывает жидкость и песок: при следующем кадре они начнутся заново.
void resetTilt();

void renderLiquid(Frame& f);
void renderSand(Frame& f);

// renderOrientation — тестовый режим: верхняя грань тускло-белая, (0,0) красный, (2,0) зелёный.
void renderOrientation(Frame& f);

} // namespace fx

#endif
