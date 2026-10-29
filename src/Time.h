// Free-running time base from the 64-bit SysTick counter (counts HCLK cycles).
#pragma once
#include <stdint.h>

namespace timebase {

void begin();
uint32_t millis();           // call at least every ~25 s
void delayCycles(uint32_t cycles);
void delayNs(uint32_t ns);
void delayUs(uint32_t us);
void delayMs(uint32_t ms);

}  // namespace timebase
