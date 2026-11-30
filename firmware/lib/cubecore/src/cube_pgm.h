#ifndef CUBE_PGM_H
#define CUBE_PGM_H

// Доступ к таблицам во флеше: на AVR — PROGMEM, на хосте — обычная память.
#ifdef __AVR__
#include <avr/pgmspace.h>
#else
#include <stdint.h>
#ifndef PROGMEM
#define PROGMEM
#endif
#ifndef pgm_read_byte
#define pgm_read_byte(p) (*(const uint8_t*)(p))
#endif
#endif

#endif
