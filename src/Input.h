// Rotary encoder (read in software from pin-change interrupts, with speed-based
// acceleration) and the debounced PUSH button.
#pragma once
#include <stdint.h>

namespace input {

enum Press : uint8_t { PRESS_NONE, PRESS_SHORT, PRESS_LONG };

void begin();
void poll();                  // call every loop: reads the encoder, debounces PUSH
Press takePush();             // the PUSH press since last call: short on release, long once held long enough
int takeFreqSteps();          // signed detents since last call, accelerated for frequency
int takeDutySteps();          // same, with gentler acceleration for duty
void flushEncoder();          // forget any pending rotation

}  // namespace input
