#include "Input.h"

#include <ch32v20x.h>

#include "Time.h"
#include "config.h"

namespace input {

namespace {

// The encoder timer counts through the full 16-bit range and wraps
constexpr uint16_t kEncoderCounterMax = 0xFFFF;

// TIM2 input filter: the CHCTLR1 fields IC1F (bits 7:4) and IC2F (bits 15:12),
// set to their longest setting to reject contact bounce.
constexpr uint32_t kFilterMax = 0xF;
constexpr uint32_t kIc1FilterShift = 4;
constexpr uint32_t kIc2FilterShift = 12;

// ---- Encoder --------------------------------------------------------------
int32_t freqAcc = 0;
int32_t dutyAcc = 0;
uint16_t lastCount = 0;
int subCounts = 0;          // quadrature edges not yet making a whole detent
uint32_t lastDetentMs = 0;

// 0 for a slow turn up to ENC_SPEED_LEVELS - 1 for the fastest spin: the first
// ENC_GAP_MS threshold that the time between clicks is longer than.
int speedLevel(uint32_t gapMs) {
  for (int level = 0; level < ENC_SPEED_LEVELS - 1; level++) {
    if (gapMs > ENC_GAP_MS[level]) return level;
  }
  return ENC_SPEED_LEVELS - 1;
}

void pollEncoder() {
  uint16_t count = TIM_GetCounter(TIM2);
  int16_t delta = (int16_t)(count - lastCount);  // wraps correctly at 16 bits
  lastCount = count;
  subCounts += delta;

  int detents = subCounts / ENC_COUNTS_PER_DETENT;
  if (detents == 0) return;
  subCounts -= detents * ENC_COUNTS_PER_DETENT;
  if (ENC_REVERSE) detents = -detents;

  // Several clicks since the last poll (the display blocks for a while) means
  // a fast turn, so divide the elapsed time between them.
  uint32_t now = timebase::millis();
  uint32_t clicks = detents < 0 ? -detents : detents;
  int level = speedLevel((now - lastDetentMs) / clicks);
  lastDetentMs = now;

  freqAcc += detents * ENC_FREQ_MULT[level];
  dutyAcc += detents * ENC_DUTY_MULT[level];
}

// ---- Buttons ----------------------------------------------------------------
struct ButtonState {
  uint16_t pin;
  bool raw;        // last raw reading, true = down
  bool stable;     // debounced state
  bool press;      // latched press event
  uint32_t changedAt;
};

ButtonState buttons[BTN_COUNT] = {
    {PIN_BTN_PUSH, false, false, false, 0},
    {PIN_BTN_RATIO, false, false, false, 0},
    {PIN_BTN_BACK, false, false, false, 0},
};

void pollButtons() {
  uint32_t now = timebase::millis();
  for (auto& b : buttons) {
    bool down = GPIO_ReadInputDataBit(GPIOA, b.pin) == Bit_RESET;
    if (down != b.raw) {
      b.raw = down;
      b.changedAt = now;
    } else if (down != b.stable && now - b.changedAt >= BUTTON_DEBOUNCE_MS) {
      b.stable = down;
      if (down) b.press = true;
    }
  }
}

int take(int32_t& acc) {
  int v = (int)acc;
  acc = 0;
  return v;
}

}  // namespace

void begin() {
  RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_AFIO, ENABLE);
  RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM2, ENABLE);

  GPIO_InitTypeDef pins = {};
  pins.GPIO_Pin = PIN_ENC_A | PIN_ENC_B | PIN_BTN_PUSH | PIN_BTN_RATIO | PIN_BTN_BACK;
  pins.GPIO_Mode = GPIO_Mode_IPU;  // input with pull-up, switches go to GND
  pins.GPIO_Speed = GPIO_Speed_50MHz;
  GPIO_Init(GPIOA, &pins);

  TIM_TimeBaseInitTypeDef base;
  TIM_TimeBaseStructInit(&base);
  base.TIM_Period = kEncoderCounterMax;
  base.TIM_Prescaler = 0;
  TIM_TimeBaseInit(TIM2, &base);
  TIM_EncoderInterfaceConfig(TIM2, TIM_EncoderMode_TI12, TIM_ICPolarity_Rising, TIM_ICPolarity_Rising);
  TIM2->CHCTLR1 |= (kFilterMax << kIc1FilterShift) | (kFilterMax << kIc2FilterShift);
  TIM_SetCounter(TIM2, 0);
  TIM_Cmd(TIM2, ENABLE);
}

void poll() {
  pollEncoder();
  pollButtons();
}

bool pressed(Button b) {
  bool p = buttons[b].press;
  buttons[b].press = false;
  return p;
}

int takeFreqSteps() { return take(freqAcc); }
int takeDutySteps() { return take(dutyAcc); }

void flushEncoder() {
  take(freqAcc);
  take(dutyAcc);
}

}  // namespace input
