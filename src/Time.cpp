#include "Time.h"

#include <ch32v20x.h>

namespace timebase {

namespace {

constexpr uint32_t kUsPerSecond = 1000000;
constexpr uint32_t kMsPerSecond = 1000;
constexpr uint32_t kNsPerUs = 1000;

// SysTick control register bits (same use as the SDK's Delay_Us)
constexpr uint32_t kSysTickEnable = 1u << 0;
constexpr uint32_t kSysTickClockHclk = 1u << 2;  // count HCLK cycles, not HCLK/8
constexpr uint32_t kSysTickClear = 1u << 4;      // zero the counter
constexpr uint32_t kSysTickCountUp = 1u << 5;

// Set by begin() from the real system clock
uint32_t cyclesPerUs = 1;
uint32_t cyclesPerMs = 1;

uint32_t lastCycles = 0;
uint32_t remainder = 0;  // cycles not yet making a whole millisecond
uint32_t ms = 0;

}  // namespace

// Low 32 bits of the counter: wraps every ~30 s at 144 MHz, which unsigned
// subtraction copes with as long as millis() is called more often than that.
uint32_t cycles() { return (uint32_t)SysTick->CNT; }

uint32_t cyclesPerMillisecond() { return cyclesPerMs; }

void begin() {
  cyclesPerUs = SystemCoreClock / kUsPerSecond;
  cyclesPerMs = SystemCoreClock / kMsPerSecond;

  // Free-running up counter. The compare value is set to its maximum so it is never reached.
  SysTick->CMP = ~0ULL;
  SysTick->CTLR = kSysTickClear;
  SysTick->CTLR = kSysTickCountUp | kSysTickClockHclk | kSysTickEnable;
  lastCycles = cycles();
}

uint32_t millis() {
  const uint32_t now = cycles();
  remainder += now - lastCycles;
  lastCycles = now;
  ms += remainder / cyclesPerMs;
  remainder %= cyclesPerMs;
  return ms;
}

void delayCycles(uint32_t n) {
  const uint32_t start = cycles();
  while ((uint32_t)(cycles() - start) < n) {
  }
}

// Rounded up, so a delay is never shorter than asked
void delayNs(uint32_t ns) { delayCycles((ns * cyclesPerUs + kNsPerUs - 1) / kNsPerUs); }
void delayUs(uint32_t us) { delayCycles(us * cyclesPerUs); }
void delayMs(uint32_t n) {
  while (n--) delayCycles(cyclesPerMs);
}

}  // namespace timebase
