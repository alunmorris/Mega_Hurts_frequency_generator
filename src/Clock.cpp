#include "Clock.h"

#include <ch32v20x.h>
#include <FreqPlan.h>

namespace clock {

#ifdef USE_HSE_CRYSTAL

namespace {

constexpr uint32_t kCrystalHz = HSE_VALUE;  // set by the build, see platformio.ini
constexpr uint32_t kTargetHz = (uint32_t)fp::kTimerClockHz;

// The PLL multiplies the crystal by a whole number, 2 to 16
constexpr uint32_t kPllMultiplier = kTargetHz / kCrystalHz;
static_assert(kTargetHz % kCrystalHz == 0, "the crystal must divide the planner clock (fp::kTimerClockHz) exactly");
static_assert(kPllMultiplier >= 2 && kPllMultiplier <= 16, "the PLL multiplier must be between 2 and 16");

// RCC_CFGR0 PLL multiplier field: bits 21:18 hold (multiplier - 2)
constexpr uint32_t kPllMultiplierShift = 18;
constexpr uint32_t kPllMultiplierOffset = 2;

// A crystal takes a millisecond or two to start. Each poll of a register takes
// well under a microsecond even on the 8 MHz internal clock, so this allows
// tens of milliseconds, far longer than the SDK's own 4096 polls.
constexpr uint32_t kStartupPolls = 200000;

bool waitFor(volatile uint32_t* reg, uint32_t mask, uint32_t value) {
  for (uint32_t i = 0; i < kStartupPolls; i++) {
    if ((*reg & mask) == value) return true;
  }
  return false;
}

}  // namespace

void begin() {
  RCC->CTLR |= RCC_HSEON;
  if (!waitFor(&RCC->CTLR, RCC_HSERDY, RCC_HSERDY)) {
    RCC->CTLR &= ~RCC_HSEON;  // no crystal: stay on the internal oscillator
    return;
  }

  // Bus clocks as the SDK sets them: HCLK = system clock, PCLK2 = HCLK, PCLK1 = HCLK / 2
  RCC->CFGR0 |= RCC_HPRE_DIV1 | RCC_PPRE2_DIV1 | RCC_PPRE1_DIV2;

  // PLL input is the crystal, undivided
  RCC->CFGR0 &= ~(RCC_PLLSRC | RCC_PLLXTPRE | RCC_PLLMULL);
  RCC->CFGR0 |= RCC_PLLSRC_HSE | RCC_PLLXTPRE_HSE | ((kPllMultiplier - kPllMultiplierOffset) << kPllMultiplierShift);

  RCC->CTLR |= RCC_PLLON;
  if (!waitFor(&RCC->CTLR, RCC_PLLRDY, RCC_PLLRDY)) {
    RCC->CTLR &= ~RCC_PLLON;
    return;
  }

  // Switch the system clock to the PLL and wait until it has taken effect
  RCC->CFGR0 = (RCC->CFGR0 & ~RCC_SW) | RCC_SW_PLL;
  waitFor(&RCC->CFGR0, RCC_SWS, RCC_SWS_PLL);

  SystemCoreClockUpdate();
}

bool usesCrystal() { return true; }

#else  // internal oscillator

void begin() {}

bool usesCrystal() { return false; }

#endif

}  // namespace clock
