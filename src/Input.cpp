#include "Input.h"

#include <ch32v20x.h>

#include "Time.h"
#include "config.h"

namespace input {

namespace {

// ---- Encoder --------------------------------------------------------------
// Read in software from pin-change interrupts. Each edge on A or B feeds a
// small state machine; four valid edges make one click (detent).

// Step for each (previous A,B << 2 | new A,B) pair: +1 or -1 for a valid
// quadrature edge, 0 for no change or a bounce. Increasing is A leading B.
const int8_t kQuadratureStep[16] = {0, -1, 1, 0, 1, 0, 0, -1, -1, 0, 0, 1, 0, 1, -1, 0};
constexpr uint8_t kPairMask = 0x0F;  // keep the previous and new A,B pairs (2 bits each)
constexpr uint8_t kBitsPerPair = 2;

// Steps accumulated by the interrupt handlers and taken by the main loop
volatile int32_t freqAcc = 0;
volatile int32_t dutyAcc = 0;

uint8_t quadratureHistory = 0;  // previous and new A,B pairs
int edgeCount = 0;              // valid edges not yet making a whole click
uint32_t lastClickCycles = 0;

uint8_t readEncoderPair() {
  const uint16_t pins = GPIO_ReadInputData(GPIOA);
  return ((pins & PIN_ENC_A) ? 2 : 0) | ((pins & PIN_ENC_B) ? 1 : 0);
}

// 0 for a slow turn up to ENC_SPEED_LEVELS - 1 for the fastest spin: the first
// ENC_GAP_MS threshold that the time between clicks is longer than.
int speedLevel(uint32_t gapCycles) {
  const uint32_t cyclesPerMs = timebase::cyclesPerMillisecond();
  for (int level = 0; level < ENC_SPEED_LEVELS - 1; level++) {
    if (gapCycles > ENC_GAP_MS[level] * cyclesPerMs) return level;
  }
  return ENC_SPEED_LEVELS - 1;
}

// Runs on every edge of encoder A or B
void onEncoderEdge() {
  quadratureHistory = ((quadratureHistory << kBitsPerPair) | readEncoderPair()) & kPairMask;
  edgeCount += kQuadratureStep[quadratureHistory];
  if (edgeCount > -ENC_COUNTS_PER_DETENT && edgeCount < ENC_COUNTS_PER_DETENT) return;

  int direction = edgeCount > 0 ? 1 : -1;
  edgeCount = 0;
  if (ENC_REVERSE) direction = -direction;

  const uint32_t now = timebase::cycles();
  const int level = speedLevel(now - lastClickCycles);
  lastClickCycles = now;

  freqAcc += direction * ENC_FREQ_MULT[level];
  dutyAcc += direction * ENC_DUTY_MULT[level];
}

// ---- PUSH button ----------------------------------------------------------------
// A short press is only known on release, a long press as soon as the hold is
// long enough (the release after it is then ignored).
bool pushRaw = false;     // last raw reading, true = down
bool pushStable = false;  // debounced state
bool pushLongFired = false;
uint32_t pushChangedAt = 0;
uint32_t pushDownAt = 0;
Press pushEvent = PRESS_NONE;

void pollPush() {
  const uint32_t now = timebase::millis();
  const bool down = GPIO_ReadInputDataBit(GPIOA, PIN_BTN_PUSH) == Bit_RESET;
  if (down != pushRaw) {
    pushRaw = down;
    pushChangedAt = now;
  } else if (down != pushStable && now - pushChangedAt >= BUTTON_DEBOUNCE_MS) {
    pushStable = down;
    if (down) {
      pushDownAt = now;
      pushLongFired = false;
    } else if (!pushLongFired) {
      pushEvent = PRESS_SHORT;
    }
  }
  if (pushStable && !pushLongFired && now - pushDownAt >= BUTTON_LONG_PRESS_MS) {
    pushLongFired = true;
    pushEvent = PRESS_LONG;
  }
}

// Read and clear an accumulator the interrupt handlers add to
int take(volatile int32_t& acc) {
  __disable_irq();
  const int v = (int)acc;
  acc = 0;
  __enable_irq();
  return v;
}

void enableEncoderInterrupts() {
  GPIO_EXTILineConfig(GPIO_PortSourceGPIOA, ENC_A_PIN_SOURCE);
  GPIO_EXTILineConfig(GPIO_PortSourceGPIOA, ENC_B_PIN_SOURCE);

  EXTI_InitTypeDef lines = {};
  lines.EXTI_Line = ENC_A_EXTI_LINE | ENC_B_EXTI_LINE;
  lines.EXTI_Mode = EXTI_Mode_Interrupt;
  lines.EXTI_Trigger = EXTI_Trigger_Rising_Falling;
  lines.EXTI_LineCmd = ENABLE;
  EXTI_Init(&lines);

  NVIC_EnableIRQ(EXTI9_5_IRQn);  // lines 5 to 9: both encoder lines
}

}  // namespace

void begin() {
  RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_AFIO, ENABLE);

  GPIO_InitTypeDef pins = {};
  pins.GPIO_Pin = PIN_ENC_A | PIN_ENC_B | PIN_BTN_PUSH;
  pins.GPIO_Mode = GPIO_Mode_IPU;  // input with pull-up, switches go to GND
  pins.GPIO_Speed = GPIO_Speed_50MHz;
  GPIO_Init(GPIOA, &pins);

  quadratureHistory = readEncoderPair();
  lastClickCycles = timebase::cycles();
  enableEncoderInterrupts();
}

void poll() { pollPush(); }

Press takePush() {
  const Press p = pushEvent;
  pushEvent = PRESS_NONE;
  return p;
}

int takeFreqSteps() { return take(freqAcc); }
int takeDutySteps() { return take(dutyAcc); }

void flushEncoder() {
  take(freqAcc);
  take(dutyAcc);
}

}  // namespace input

// Interrupt handlers: the names are the vector table entries in the startup
// code. The attribute matches the hardware interrupt stacking it turns on.
extern "C" {

void EXTI9_5_IRQHandler(void) __attribute__((interrupt("WCH-Interrupt-fast")));
void EXTI9_5_IRQHandler(void) {
  // One vector serves both encoder lines; handle whichever fired
  if (EXTI_GetITStatus(ENC_A_EXTI_LINE) != RESET) {
    EXTI_ClearITPendingBit(ENC_A_EXTI_LINE);
    input::onEncoderEdge();
  }
  if (EXTI_GetITStatus(ENC_B_EXTI_LINE) != RESET) {
    EXTI_ClearITPendingBit(ENC_B_EXTI_LINE);
    input::onEncoderEdge();
  }
}

}  // extern "C"
