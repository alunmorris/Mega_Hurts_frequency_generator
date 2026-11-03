// Board wiring and tunables for the CH32V203F6P6 Mega_Hurts frequency generator.
#pragma once
#include <ch32v20x.h>

// All pins are on port A.
//
//  PA0  square wave out   TIM2_CH1
//  PA1  not connected
//  PA2  not connected
//  PA3  OLED SDA      bit-banged I2C, open drain, module supplies the pull-up
//  PA4  OLED SCL
//  PA5  PUSH          the only button, to GND: a short press selects / sets the
//                     ratio, a long press goes back (in the menu: output on/off)
//  PA6  encoder A     interrupt on both edges (EXTI line 6)
//  PA7  encoder B     interrupt on both edges (EXTI line 7)
//  PA13/PA14 stay free for the SWD programmer
//
// The encoder is read by pin-change interrupts. The EXTI line and pin source
// below must match PIN_ENC_A / PIN_ENC_B, and the interrupt handler in
// Input.cpp (EXTI9_5, which covers lines 5 to 9) must cover those lines.
constexpr uint16_t PIN_OUT = GPIO_Pin_0;
constexpr uint16_t PIN_SDA = GPIO_Pin_3;
constexpr uint16_t PIN_SCL = GPIO_Pin_4;
constexpr uint16_t PIN_BTN_PUSH = GPIO_Pin_5;
constexpr uint16_t PIN_ENC_A = GPIO_Pin_6;
constexpr uint16_t PIN_ENC_B = GPIO_Pin_7;

constexpr uint8_t ENC_A_PIN_SOURCE = GPIO_PinSource6;
constexpr uint8_t ENC_B_PIN_SOURCE = GPIO_PinSource7;
constexpr uint32_t ENC_A_EXTI_LINE = EXTI_Line6;
constexpr uint32_t ENC_B_EXTI_LINE = EXTI_Line7;

constexpr bool ENC_REVERSE = false;       // flip if clockwise lowers the value
constexpr int ENC_COUNTS_PER_DETENT = 4;  // standard EC11: 4 quadrature edges per click

constexpr uint32_t BUTTON_DEBOUNCE_MS = 25;
constexpr uint32_t BUTTON_LONG_PRESS_MS = 600;  // held at least this long counts as a long press

// Encoder acceleration: the time between clicks picks a speed level, and each
// level multiplies the step. Level 0 is a slow turn, the last level a fast spin.
constexpr int ENC_SPEED_LEVELS = 4;
// A gap longer than ENC_GAP_MS[n] (milliseconds per click) is level n
constexpr uint32_t ENC_GAP_MS[ENC_SPEED_LEVELS - 1] = {100, 50, 25};
constexpr int ENC_FREQ_MULT[ENC_SPEED_LEVELS] = {1, 5, 20, 60};
constexpr int ENC_DUTY_MULT[ENC_SPEED_LEVELS] = {1, 2, 5, 10};
