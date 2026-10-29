#include "Output.h"

#include <ch32v20x.h>

#include "config.h"

namespace output {

namespace {

bool active = false;
uint32_t activeCounts = 0;  // (psc+1)*(arr+1) of the running configuration

// A period this long (in timer clocks) takes a noticeable time to reach its next
// update event, so a change is forced through at once instead of waiting for it.
constexpr double kSlowPeriodSeconds = 0.05;
constexpr uint32_t kSlowCounts = (uint32_t)(fp::kTimerClockHz * kSlowPeriodSeconds);

void setPinMode(GPIOMode_TypeDef mode) {
  GPIO_InitTypeDef pin = {};
  pin.GPIO_Pin = PIN_OUT;
  pin.GPIO_Mode = mode;
  pin.GPIO_Speed = GPIO_Speed_50MHz;
  GPIO_Init(GPIOA, &pin);
}

void idleLow() {
  GPIO_ResetBits(GPIOA, PIN_OUT);
  setPinMode(GPIO_Mode_Out_PP);
}

}  // namespace

void begin() {
  RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_AFIO, ENABLE);
  RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM3, ENABLE);
  idleLow();
  active = false;
}

void apply(const fp::Plan& plan) {
  const uint32_t counts = ((uint32_t)plan.psc + 1) * ((uint32_t)plan.arr + 1);

  if (!active) {
    TIM_TimeBaseInitTypeDef base;
    TIM_TimeBaseStructInit(&base);
    base.TIM_Period = plan.arr;
    base.TIM_Prescaler = plan.psc;
    base.TIM_CounterMode = TIM_CounterMode_Up;
    TIM_TimeBaseInit(TIM3, &base);

    TIM_OCInitTypeDef oc;
    TIM_OCStructInit(&oc);
    oc.TIM_OCMode = TIM_OCMode_PWM1;  // high while counter < compare
    oc.TIM_OutputState = TIM_OutputState_Enable;
    oc.TIM_OCPolarity = TIM_OCPolarity_High;
    oc.TIM_Pulse = plan.ccr;
    TIM_OC1Init(TIM3, &oc);
    // Period, prescaler and compare all change together at the next update
    TIM_OC1PreloadConfig(TIM3, TIM_OCPreload_Enable);
    TIM_ARRPreloadConfig(TIM3, ENABLE);

    setPinMode(GPIO_Mode_AF_PP);  // hand the pin to the timer
    TIM_Cmd(TIM3, ENABLE);
    active = true;
  } else {
    // The three registers are written one after another. If an update event
    // landed between two writes, one period would run on a mix of old and new
    // values (a glitch). Holding update events off while writing makes the
    // change land as a whole at the next one.
    TIM_UpdateDisableConfig(TIM3, ENABLE);
    TIM_PrescalerConfig(TIM3, plan.psc, TIM_PSCReloadMode_Update);
    TIM_SetAutoreload(TIM3, plan.arr);
    TIM_SetCompare1(TIM3, plan.ccr);
    TIM_UpdateDisableConfig(TIM3, DISABLE);
    if (activeCounts > kSlowCounts) TIM_GenerateEvent(TIM3, TIM_EventSource_Update);
  }
  activeCounts = counts;
}

void stop() {
  if (!active) return;
  TIM_Cmd(TIM3, DISABLE);
  idleLow();
  active = false;
}

bool running() { return active; }

}  // namespace output
