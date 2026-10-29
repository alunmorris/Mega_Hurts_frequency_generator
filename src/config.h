// Board wiring and tunables for the CH32V203F6P6 frequency generator.
#pragma once
#include <ch32v20x.h>

// All pins are on port A.
//
//  PA0  encoder A   TIM2_CH1 (hardware quadrature decoder)
//  PA1  encoder B   TIM2_CH2
//  PA2  OLED SDA    bit-banged I2C, open drain, module supplies the pull-up
//  PA3  OLED SCL
//  PA4  PUSH   button to GND  select a range / apply the value
//  PA5  RATIO  button to GND  switch between the frequency and ratio screens
//  PA6  square wave out   TIM3_CH1
//  PA7  BACK   button to GND  back to the menu (in the menu: output on/off)
//  PA13/PA14 stay free for the SWD programmer
constexpr uint16_t PIN_ENC_A = GPIO_Pin_0;
constexpr uint16_t PIN_ENC_B = GPIO_Pin_1;
constexpr uint16_t PIN_SDA = GPIO_Pin_2;
constexpr uint16_t PIN_SCL = GPIO_Pin_3;
constexpr uint16_t PIN_BTN_PUSH = GPIO_Pin_4;
constexpr uint16_t PIN_BTN_RATIO = GPIO_Pin_5;
constexpr uint16_t PIN_OUT = GPIO_Pin_6;
constexpr uint16_t PIN_BTN_BACK = GPIO_Pin_7;

constexpr bool ENC_REVERSE = false;       // flip if clockwise lowers the value
constexpr int ENC_COUNTS_PER_DETENT = 4;  // standard EC11: 4 quadrature edges per click

constexpr uint32_t BUTTON_DEBOUNCE_MS = 25;

// Encoder acceleration: the time between clicks picks a speed level, and each
// level multiplies the step. Level 0 is a slow turn, the last level a fast spin.
constexpr int ENC_SPEED_LEVELS = 4;
// A gap longer than ENC_GAP_MS[n] (milliseconds per click) is level n
constexpr uint32_t ENC_GAP_MS[ENC_SPEED_LEVELS - 1] = {100, 50, 25};
constexpr int ENC_FREQ_MULT[ENC_SPEED_LEVELS] = {1, 5, 20, 60};
constexpr int ENC_DUTY_MULT[ENC_SPEED_LEVELS] = {1, 2, 5, 10};
