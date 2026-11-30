#ifndef CUBE_OSCCAL_SEARCH_H
#define CUBE_OSCCAL_SEARCH_H

#include <stdint.h>

namespace cube
{

// searchOsccal ищет значение OSCCAL в [lo, hi], при котором measure ближе всего к target.
//
// measure должна монотонно расти с OSCCAL; при недостижимой цели возвращается граница.
uint8_t searchOsccal(uint8_t lo, uint8_t hi, uint16_t target, uint16_t (*measure)(uint8_t));

} // namespace cube

#endif
