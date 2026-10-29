// SH1106 128x64 OLED on bit-banged I2C, through U8g2's C interface.
#pragma once
#include "u8g2.h"

namespace display {

u8g2_t* begin();

}  // namespace display
