// Square wave on PA7 from TIM3 channel 2 in PWM mode.
#pragma once
#include <FreqPlan.h>

namespace output {

void begin();                       // pin idles low
void apply(const fp::Plan& plan);   // start, or change the running output
void stop();                        // back to idle low
bool running();

}  // namespace output
