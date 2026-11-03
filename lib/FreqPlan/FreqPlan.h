// Pure maths for the CH32V203 frequency generator: turns a requested frequency
// and duty into timer register values the hardware can actually produce. No
// hardware dependencies so it can be unit-tested on the host.
//
// One 16-bit timer in PWM mode generates the wave:
//   frequency = clock / ((PSC + 1) * (ARR + 1))
//   duty      = CCR / (ARR + 1)
#pragma once
#include <stdint.h>

namespace fp {

// System clock. 120 MHz divides evenly into 1, 2, 3, 4, 5, 6, 8 and 10 MHz.
constexpr double kTimerClockHz = 120000000.0;
constexpr uint32_t kMinCounts = 4;            // ARR+1 floor: limits the top frequency (25/50/75% duty there)
constexpr double kMinHz = 1.0;
constexpr double kMaxHz = kTimerClockHz / kMinCounts;  // 30 MHz; the pin edges get poor this high, check on a scope

struct Plan {
  double freq;     // actual output frequency, Hz
  double duty;     // actual high fraction, 0..1
  uint16_t psc;    // prescaler register value (divide by psc+1)
  uint16_t arr;    // auto-reload register value (period is arr+1 counts)
  uint16_t ccr;    // compare register value (high for ccr counts)
};

// Nearest producible plan for a requested frequency and duty (0..1).
Plan makePlan(double freq, double duty);

// Move `units` frequency steps (sign = direction) within [lo, hi]. One unit is
// three significant digits; the result is always a different, valid frequency
// unless already at the limit. `duty` is the duty the user wants kept.
Plan stepFreq(const Plan& cur, double duty, int units, double lo, double hi);

// Move the duty by `units`, each 1% of the period (at least one count).
Plan stepDuty(const Plan& cur, int units);

// Round the frequency to the nearest whole number in the unit it is shown in:
// whole Hz below 1 kHz, whole kHz below 1 MHz, whole MHz from there up.
// `duty` is the duty the user wants kept. The firmware no longer calls this (PUSH
// now switches screens instead of rounding); it is kept, with its tests.
Plan roundToWholeUnit(const Plan& cur, double duty);

}  // namespace fp
