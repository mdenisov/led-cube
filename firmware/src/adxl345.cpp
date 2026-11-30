#include "adxl345.h"

#include <Wire.h>

namespace adxl
{

namespace
{

const uint8_t kAddress = 0x53;

// kTimeoutUs — таймаут I2C: зависшая шина сбрасывается, а не блокирует loop().
const uint32_t kTimeoutUs = 3000;

bool select(uint8_t reg)
{
    Wire.beginTransmission(kAddress);
    Wire.write(reg);
    return Wire.endTransmission(false) == 0;
}

} // namespace

bool begin()
{
    Wire.begin();
    Wire.setClock(400000);
    Wire.setWireTimeout(kTimeoutUs, true);
    return read(REG_DEVID) == DEVID;
}

void write(uint8_t reg, uint8_t v)
{
    Wire.beginTransmission(kAddress);
    Wire.write(reg);
    Wire.write(v);
    Wire.endTransmission();
}

uint8_t read(uint8_t reg)
{
    if (!select(reg) || Wire.requestFrom(kAddress, (uint8_t)1) != 1)
    {
        return 0;
    }
    return (uint8_t)Wire.read();
}

bool readXYZ(cube::Vec3& out)
{
    if (!select(REG_DATAX0) || Wire.requestFrom(kAddress, (uint8_t)6) != 6)
    {
        return false;
    }
    int16_t v[3];
    for (uint8_t i = 0; i < 3; i++)
    {
        uint8_t lo = (uint8_t)Wire.read();
        uint8_t hi = (uint8_t)Wire.read();
        v[i] = (int16_t)((uint16_t)hi << 8 | lo);
    }
    out.x = v[0];
    out.y = v[1];
    out.z = v[2];
    return true;
}

} // namespace adxl
