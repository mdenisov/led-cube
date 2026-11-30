#ifndef BOARD_H
#define BOARD_H

#include <Arduino.h>

// Выводы и константы платы rev 1.2 (hardware/tools/design.py).

// PIN_LED_EN — HIGH включает питание светодиодов и буфера DIN (LED_VCC).
const uint8_t PIN_LED_EN = PIN_PD4;
const uint8_t PIN_DIN = PIN_PB1;
const uint8_t PIN_ADXL_INT = PIN_PD2;

// ADC_VBAT_CH — канал делителя 470k/470k от аккумулятора.
const uint8_t ADC_VBAT_CH = 6;

const uint8_t LED_BRIGHTNESS = 30;

// LED_MAX_MA — ограничение тока светодиодов; они питаются от VCC ≈ 4,2 В, считаем по 5 В.
const uint16_t LED_MAX_MA = 500;

#endif
