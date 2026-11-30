#ifndef ADXL345_H
#define ADXL345_H

#include <stdint.h>
#include <vec3.h>

// Минимальный драйвер ADXL345 по I2C (SDO на GND — адрес 0x53): только доступ к регистрам.
namespace adxl
{

const uint8_t REG_DEVID = 0x00;
const uint8_t REG_THRESH_TAP = 0x1D;
const uint8_t REG_DUR = 0x21;
const uint8_t REG_LATENT = 0x22;
const uint8_t REG_WINDOW = 0x23;
const uint8_t REG_THRESH_ACT = 0x24;
const uint8_t REG_THRESH_INACT = 0x25;
const uint8_t REG_TIME_INACT = 0x26;
const uint8_t REG_ACT_INACT_CTL = 0x27;
const uint8_t REG_THRESH_FF = 0x28;
const uint8_t REG_TIME_FF = 0x29;
const uint8_t REG_TAP_AXES = 0x2A;
const uint8_t REG_BW_RATE = 0x2C;
const uint8_t REG_POWER_CTL = 0x2D;
const uint8_t REG_INT_ENABLE = 0x2E;
const uint8_t REG_INT_MAP = 0x2F;
const uint8_t REG_INT_SOURCE = 0x30;
const uint8_t REG_DATA_FORMAT = 0x31;
const uint8_t REG_DATAX0 = 0x32;

const uint8_t INT_DOUBLE_TAP = 0x20;
const uint8_t INT_ACTIVITY = 0x10;
const uint8_t INT_INACTIVITY = 0x08;
const uint8_t INT_FREE_FALL = 0x04;

const uint8_t DEVID = 0xE5;

// begin запускает I2C с таймаутом и проверяет, что датчик отвечает.
bool begin();

void write(uint8_t reg, uint8_t v);

// read возвращает значение регистра или 0 при ошибке шины.
uint8_t read(uint8_t reg);

// readXYZ читает ускорение одной транзакцией; false — ошибка шины.
bool readXYZ(cube::Vec3& out);

} // namespace adxl

#endif
