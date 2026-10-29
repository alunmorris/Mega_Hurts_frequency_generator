// Rotary encoder (TIM2 hardware quadrature decoder, with speed-based
// acceleration) and debounced push buttons.
#pragma once
#include <stdint.h>

namespace input {

enum Button : uint8_t { BTN_PUSH, BTN_RATIO, BTN_BACK, BTN_COUNT };

void begin();
void poll();                  // call every loop: reads the encoder, debounces buttons
bool pressed(Button b);       // true once per press
int takeFreqSteps();          // signed detents since last call, accelerated for frequency
int takeDutySteps();          // same, with gentler acceleration for duty
void flushEncoder();          // forget any pending rotation

}  // namespace input
