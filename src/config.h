// Board wiring and tunables for the CH32V203F6P6 frequency generator.
#pragma once
#include <ch32v20x.h>

// All pins are on port A.
//
//  PA0  encoder A     interrupt on both edges (EXTI line 0)
//  PA1  PUSH          button to GND: select a band / apply the value
//  PA2  OLED SCL      bit-banged I2C, open drain, module supplies the pull-up
//  PA3  OLED SDA
//  PA4  BACK function button to GND (labelled CON on the module):
//                     back to the menu (in the menu: output on/off)
//  PA5  encoder B     interrupt on both edges (EXTI line 5)
//  PA6  RATIO function button to GND (labelled BACK on the module):
//                     switch between the frequency and ratio screens
//  PA7  square wave out   TIM3_CH2
//  PA13/PA14 stay free for the SWD programmer
//
// The encoder is read by pin-change interrupts because PA5 is not a TIM2 input,
// so the timer's hardware quadrature decoder can't be used. The EXTI line and
// pin source below must match PIN_ENC_A / PIN_ENC_B, and the interrupt handlers
// in Input.cpp (EXTI0 and EXTI9_5) must cover those lines.
constexpr uint16_t PIN_ENC_A = GPIO_Pin_0;
constexpr uint16_t PIN_BTN_PUSH = GPIO_Pin_1;
constexpr uint16_t PIN_SCL = GPIO_Pin_2;
constexpr uint16_t PIN_SDA = GPIO_Pin_3;
constexpr uint16_t PIN_BTN_BACK = GPIO_Pin_4;
constexpr uint16_t PIN_ENC_B = GPIO_Pin_5;
constexpr uint16_t PIN_BTN_RATIO = GPIO_Pin_6;
constexpr uint16_t PIN_OUT = GPIO_Pin_7;

constexpr uint8_t ENC_A_PIN_SOURCE = GPIO_PinSource0;
constexpr uint8_t ENC_B_PIN_SOURCE = GPIO_PinSource5;
constexpr uint32_t ENC_A_EXTI_LINE = EXTI_Line0;
constexpr uint32_t ENC_B_EXTI_LINE = EXTI_Line5;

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
