// Square wave on PA6 from TIM3 channel 1 in PWM mode.
#pragma once
#include <FreqPlan.h>

namespace output {

void begin();                       // pin idles low
void apply(const fp::Plan& plan);   // start, or change the running output
void stop();                        // back to idle low
bool running();

}  // namespace output
