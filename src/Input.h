// Rotary encoder (TIM2 hardware quadrature decoder, with speed-based
// acceleration) and debounced push buttons.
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
