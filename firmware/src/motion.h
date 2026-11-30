#ifndef MOTION_H
#define MOTION_H

#include <stdint.h>
#include <vec3.h>

// События движения от ADXL345 и вектор ускорения.
namespace motion
{

enum Event : uint8_t
{
    None = 0,
    DoubleTap = 1,
    FreeFall = 2,
    Activity = 4,
    Inactivity = 8,
};

// begin находит датчик и настраивает активный режим; false — датчик не отвечает.
bool begin();

// configureActive — 100 Гц, стук, падение, активность и покой.
void configureActive();

// configureSleep — экономичный режим 12,5 Гц, прерывание только по активности.
void configureSleep();

// poll возвращает маску Event, если линия INT1 активна; события защёлкнуты в датчике и не теряются.
uint8_t poll();

// readUp читает ускорение (1 g ≈ 256); в покое это вектор «вверх».
bool readUp(cube::Vec3& up);

bool intLineHigh();

} // namespace motion

#endif
