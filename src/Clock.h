// System clock source. The default build runs from the chip's internal
// oscillator, set up by the SDK before main() starts. A build with
// USE_HSE_CRYSTAL defined (see platformio.ini) switches to an external crystal
// of HSE_VALUE Hz, multiplied up to the planner's clock by the PLL.
#pragma once

namespace clock {

// Call first thing in main(). A no-op in the internal-oscillator build. In the
// crystal build it leaves the chip on the internal oscillator if the crystal
// does not start, which the clock check in main() then reports.
void begin();

// True when this build is meant to run from a crystal
bool usesCrystal();

}  // namespace clock
