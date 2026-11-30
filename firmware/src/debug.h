#ifndef DEBUG_H
#define DEBUG_H

#include <Arduino.h>

// Отладочный вывод в Serial 9600 — только в сборке с CUBE_DEBUG.
#ifdef CUBE_DEBUG
#define DBG_BEGIN() Serial.begin(9600)
#define DBG(...) Serial.print(__VA_ARGS__)
#define DBGLN(...) Serial.println(__VA_ARGS__)
#else
#define DBG_BEGIN()
#define DBG(...)
#define DBGLN(...)
#endif

#endif
