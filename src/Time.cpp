#include "Time.h"

#include <ch32v20x.h>

namespace timebase {

namespace {

uint32_t cyclesPerUs = 120;
uint32_t cyclesPerMs = 120000;
uint32_t lastCycles = 0;
uint32_t remainder = 0;
uint32_t ms = 0;

// Low 32 bits of the counter: wraps every ~30 s, which unsigned maths copes with.
inline uint32_t cycles() { return (uint32_t)SysTick->CNT; }

}  // namespace

void begin() {
  cyclesPerUs = SystemCoreClock / 1000000;
  cyclesPerMs = SystemCoreClock / 1000;
  // Same bit use as the SDK's Delay_Us: bit4 clears the counter, bit5 counts
  // up, bit2 selects HCLK, bit0 enables. The compare value is never reached.
  SysTick->CMP = ~0ULL;
  SysTick->CTLR = (1 << 4);
  SysTick->CTLR = (1 << 5) | (1 << 2) | (1 << 0);
  lastCycles = cycles();
}

uint32_t millis() {
  uint32_t now = cycles();
  remainder += now - lastCycles;
  lastCycles = now;
  ms += remainder / cyclesPerMs;
  remainder %= cyclesPerMs;
  return ms;
}

void delayCycles(uint32_t n) {
  uint32_t start = cycles();
  while ((uint32_t)(cycles() - start) < n) {
  }
}

void delayNs(uint32_t ns) { delayCycles((ns * cyclesPerUs + 999) / 1000); }
void delayUs(uint32_t us) { delayCycles(us * cyclesPerUs); }
void delayMs(uint32_t n) {
  while (n--) delayCycles(cyclesPerMs);
}

}  // namespace timebase
