#include "Display.h"

#include <ch32v20x.h>

#include "Time.h"
#include "config.h"

namespace display {

namespace {

u8g2_t u8g2;

void setLine(uint16_t pin, uint8_t level) {
  // Open drain: writing 1 releases the line so the module's pull-up raises it
  if (level) GPIOA->BSHR = pin;
  else GPIOA->BCR = pin;
}

uint8_t gpioAndDelay(u8x8_t* u8x8, uint8_t msg, uint8_t arg, void* ptr) {
  (void)u8x8;
  (void)ptr;
  switch (msg) {
    case U8X8_MSG_GPIO_AND_DELAY_INIT: {
      RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);
      GPIO_InitTypeDef pins = {};
      pins.GPIO_Pin = PIN_SDA | PIN_SCL;
      pins.GPIO_Mode = GPIO_Mode_Out_OD;
      pins.GPIO_Speed = GPIO_Speed_50MHz;
      GPIO_Init(GPIOA, &pins);
      setLine(PIN_SDA, 1);
      setLine(PIN_SCL, 1);
      break;
    }
    case U8X8_MSG_DELAY_NANO: timebase::delayNs(arg); break;
    case U8X8_MSG_DELAY_100NANO: timebase::delayNs(arg * 100u); break;
    case U8X8_MSG_DELAY_10MICRO: timebase::delayUs(arg * 10u); break;
    case U8X8_MSG_DELAY_MILLI: timebase::delayMs(arg); break;
    case U8X8_MSG_DELAY_I2C:
      // arg is the bus speed in units of 100 kHz: 1 = 5 us half period, 4 = 1.25 us
      timebase::delayNs(5000u / (arg ? arg : 1));
      break;
    case U8X8_MSG_GPIO_I2C_CLOCK: setLine(PIN_SCL, arg); break;
    case U8X8_MSG_GPIO_I2C_DATA: setLine(PIN_SDA, arg); break;
    default: return 0;
  }
  return 1;
}

}  // namespace

u8g2_t* begin() {
  // Equivalent of u8g2_Setup_sh1106_i2c_128x64_noname_f from u8g2_d_setup.c,
  // copied here because that file references every display driver.
  uint8_t tileBufHeight;
  u8g2_SetupDisplay(&u8g2, u8x8_d_sh1106_128x64_noname, u8x8_cad_ssd13xx_fast_i2c, u8x8_byte_sw_i2c, gpioAndDelay);
  uint8_t* buf = u8g2_m_16_8_f(&tileBufHeight);
  u8g2_SetupBuffer(&u8g2, buf, tileBufHeight, u8g2_ll_hvline_vertical_top_lsb, U8G2_R0);

  u8g2_InitDisplay(&u8g2);
  u8g2_SetPowerSave(&u8g2, 0);
  return &u8g2;
}

}  // namespace display
