#include "Display.h"

#include <ch32v20x.h>

#include "Time.h"
#include "config.h"

namespace display {

namespace {

u8g2_t u8g2;

// U8g2 delay messages carry their argument in these units
constexpr uint32_t kNsPerHundredNs = 100;
constexpr uint32_t kUsPerTenUs = 10;

// For U8X8_MSG_DELAY_I2C the argument is the bus speed in units of 100 kHz.
// At 100 kHz (argument 1) half a clock period is 5 us; faster buses divide that.
constexpr uint32_t kI2cHalfPeriodNsAt100kHz = 5000;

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
    case U8X8_MSG_DELAY_100NANO: timebase::delayNs(arg * kNsPerHundredNs); break;
    case U8X8_MSG_DELAY_10MICRO: timebase::delayUs(arg * kUsPerTenUs); break;
    case U8X8_MSG_DELAY_MILLI: timebase::delayMs(arg); break;
    case U8X8_MSG_DELAY_I2C: timebase::delayNs(kI2cHalfPeriodNsAt100kHz / (arg ? arg : 1)); break;
    case U8X8_MSG_GPIO_I2C_CLOCK: setLine(PIN_SCL, arg); break;
    case U8X8_MSG_GPIO_I2C_DATA: setLine(PIN_SDA, arg); break;
    default: return 0;
  }
  return 1;
}

// ---- Burn-in protection -------------------------------------------------------
// The panel's polarity flips on every power-on, so no pixel is lit for good.
// Which way it is next has to survive power-off, so it lives in flash: the top
// page is a log with one halfword written per power-on. Erased halfwords read
// 0xFFFF, so the number of used ones is the number of earlier power-ons, and its
// parity is this one's polarity. The page is only erased when the log is full.
constexpr uint32_t kLogPage = 0x08007C00;  // last 1 KB of the 32 KB flash, clear of the program
constexpr uint32_t kLogSlots = 512;        // halfwords in the page
constexpr uint16_t kErasedSlot = 0xFFFF;
constexpr uint16_t kUsedSlot = 0x0000;

// Record this power-on and say whether the display should be inverted for it
bool nextPowerOnInverted() {
  const volatile uint16_t* log = (const volatile uint16_t*)kLogPage;
  uint32_t used = 0;
  while (used < kLogSlots && log[used] != kErasedSlot) used++;
  const bool inverted = used % 2 == 1;

  FLASH_Unlock();
  FLASH_ClearFlag(FLASH_FLAG_BSY | FLASH_FLAG_EOP | FLASH_FLAG_WRPRTERR);
  if (used == kLogSlots) {
    FLASH_ErasePage(kLogPage);
    used = 0;
  }
  FLASH_ProgramHalfWord(kLogPage + used * sizeof(uint16_t), kUsedSlot);
  FLASH_Lock();
  return inverted;
}

constexpr uint8_t kCmdNormalDisplay = 0xA6;
constexpr uint8_t kCmdInvertedDisplay = 0xA7;

}  // namespace

u8g2_t* begin() {
  // Equivalent of u8g2_Setup_sh1106_i2c_128x64_noname_f from u8g2_d_setup.c,
  // copied here because that file references every display driver.
  uint8_t tileBufHeight;
  u8g2_SetupDisplay(&u8g2, u8x8_d_sh1106_128x64_noname, u8x8_cad_ssd13xx_fast_i2c, u8x8_byte_sw_i2c, gpioAndDelay);
  uint8_t* buf = u8g2_m_16_8_f(&tileBufHeight);
  u8g2_SetupBuffer(&u8g2, buf, tileBufHeight, u8g2_ll_hvline_vertical_top_lsb, U8G2_R0);

  u8g2_InitDisplay(&u8g2);
  u8g2_SendF(&u8g2, "c", nextPowerOnInverted() ? kCmdInvertedDisplay : kCmdNormalDisplay);
  u8g2_SetPowerSave(&u8g2, 0);
  return &u8g2;
}

}  // namespace display
