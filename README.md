# Mega Hurts frequency generator

A square wave generator built on a CH32V203F6P6 (RISC-V, 32 KB flash, 10 KB RAM).
It produces 1 Hz to 30 MHz with an adjustable duty cycle, and is controlled by
a rotary encoder with a push button and a 128x64 SH1106 OLED.

Firmware by Alun Morris and Claude Code.
<img width="3636" height="2388" alt="IMG_20261201_171846052_HDR~2" src="https://github.com/user-attachments/assets/b63ff992-4a90-4d8d-986d-085ce5556b03" />

[Demo video on YouTube](https://youtu.be/k0-9XOCUiHo)
- **Frequency:** 1 Hz to 30 MHz, from a 120 MHz timer clock
- **Duty:** adjustable in 1% steps (at least one timer count), shown to 0.01%
- **Output:** PA0, TIM2 channel 1 in PWM mode, so the wave is made in hardware
- **Controls:** one encoder with a push button, nothing else

## Hardware
<img width="3808" height="2019" alt="IMG_20261128_130248753_HDR~2" src="https://github.com/user-attachments/assets/926a0241-ca8f-464f-b25e-14b137ae2fd6" />

| Part | Notes |
|---|---|
| CH32V203F6P6 | TSSOP-20 or a dev board |
| SH1106 128x64 OLED | I2C, bit-banged; the module supplies the pull-ups |
| EC11 rotary encoder with push button | Switches go to GND, the internal pull-ups are used |
| USB-C 4-wire socket | eg https://www.aliexpress.com/item/1005011984830819.html |
| Push button switch | for USB programming |
| BNC chassis socket | optional |
| Single row headers |
| Crystal | optional, for high accuracy |
| Case | see 3D print file. Based on https://www.thingiverse.com/thing:7285232 |
<img width="4096" height="3072" alt="IMG_20261128_125912466_HDR" src="https://github.com/user-attachments/assets/b74aaa90-d38b-46ee-b367-73ff0e049da8" />
<img width="2093" height="3194" alt="IMG_20261128_125428426_HDR" src="https://github.com/user-attachments/assets/d453493d-4f94-4e51-931b-88bc029fbfc0" />
<img width="2282" height="3309" alt="IMG_20261128_125435944_HDR" src="https://github.com/user-attachments/assets/a7c86112-2b31-4f40-bba0-e8f25f0ba3e9" />

### Pinout

| Pin | Function |
|---|---|
| PA0 | Square wave output (TIM2_CH1) |
| PA1, PA2 | Not connected |
| PA3 | OLED SDA |
| PA4 | OLED SCL |
| PA5 | PUSH (encoder button to GND) |
| PA6 | Encoder A |
| PA7 | Encoder B |
| PA13, PA14 | Left free for a SWD programmer |

The pins are defined in `src/config.h`. If you move the encoder, its EXTI line
and pin source there must be changed with it, and the interrupt handler in
`src/Input.cpp` must cover the new lines.

At the top of the range (30 MHz) the output edges are poor due to the slew rate of the chip.

## Using it

After a splash screen the menu shows eight bands in a 2x4 grid, a decade each:
`1Hz+`, `10Hz+`, `100Hz+`, `1kHz+`, `10kHz+`, `100kHz+`, `1MHz+` and `10MHz+`.
A band is only a starting point; once you are in the tuning screen the encoder
can take the frequency anywhere from 1 Hz to 30 MHz.

| Screen | Turn | Short PUSH | Long PUSH (600 ms) |
|---|---|---|---|
| Menu | Move the highlight | Open the band | Output on |
| Frequency | Change the frequency | Go to the ratio screen | Back to the menu |
| Ratio | Change the duty | Go to the frequency screen | Back to the menu |

- The output follows the encoder at once; there is nothing to confirm.
- The output is off at power-on. Opening a band, changing the frequency or the
  duty, or a long press in the menu turns it on, and it then stays on. The header of the menu
  shows the current state, frequency and duty.
- The encoder accelerates: a slow turn steps by one, a fast spin by up to 60.
  One step is three significant digits of the frequency.
- The header of each tuning screen shows `N`, the number of timer counts per
  period, which is the resolution the duty can be set to.
- Changes are applied glitch-free: period, prescaler and compare values land
  together at the next timer update.

### OLED burn-in protection

The display polarity flips on every power-on, so no pixel stays lit for good.
Which way it was last is kept in bit 0 of the user option byte `Data0`
(`0x1FFFF804`), which is erased and rewritten once per power-on.

## Building and flashing

This is a [PlatformIO](https://platformio.org/) project using the `ch32v`
platform and the noneos-sdk framework.

```
pio run                        # build
pio run -t upload              # flash over USB
pio test -e native             # host-side unit tests of the frequency planner
```

Two builds differ only in the clock source:

| Environment | Clock |
|---|---|
| `ch32v203f6p6` (default) | Internal oscillator, about 1% accurate, no crystal needed |
| `ch32v203f6p6_crystal` | 8 MHz crystal on OSC_IN / OSC_OUT (pins 2 and 3), for an accurate output frequency |

Select the second one with `pio run -e ch32v203f6p6_crystal -t upload`. The
firmware checks `SystemCoreClock` at start-up and shows `CLOCK MISMATCH` instead
of running at the wrong frequency, for example when the crystal does not start.

### Flashing over USB

Uploads use the chip's built-in USB bootloader (`upload_protocol = isp`), so no
programmer is needed:

1. Unplug the board, hold BOOT, plug it in, then release BOOT. It shows up as USB
   device `4348:55e0`.
2. Run `pio run -t upload` straight away; the bootloader times out if it sits idle.

Under WSL the device has to be attached with `usbipd attach` first. The device
number changes on every replug, and the board leaves bootloader mode after each
flash, so repeat the steps for every upload.

## Source layout

| Path | What it holds |
|---|---|
| `src/main.cpp` | Screens, menu and the main loop |
| `src/config.h` | Pin assignments and tunables (encoder acceleration, debounce, long-press time) |
| `src/Input.*` | Encoder (pin-change interrupts and a quadrature state machine) and the PUSH button |
| `src/Output.*` | PWM output on TIM2 |
| `src/Display.*` | SH1106 through U8g2 with a bit-banged I2C, and the burn-in flip |
| `src/Clock.*`, `src/Time.*` | Clock source selection, and delays and timestamps |
| `lib/FreqPlan` | Frequency and duty to timer register maths, with no hardware dependencies |
| `lib/u8g2` | Vendored U8g2 C sources (the registry package needs Arduino.h) |
| `test/test_plan` | Unit tests for the planner |

## How the frequency is made

One 16-bit timer in PWM mode generates the wave:

```
frequency = clock / ((PSC + 1) * (ARR + 1))
duty      = CCR / (ARR + 1)
```

`fp::makePlan` picks the nearest producible prescaler, reload and compare
values. 120 MHz was chosen rather than the chip's 144 MHz because it divides
evenly into 5 MHz, 10 MHz and the other round frequencies. The top frequency is
limited by a minimum of 4 counts per period, which gives 25, 50 or 75% duty at
30 MHz. `FreqPlan`'s `kTimerClockHz` must match the build's system clock.

## Licence

MIT, see [LICENSE](LICENSE). The vendored U8g2 library in `lib/u8g2` keeps its
own licence (`lib/u8g2/LICENSE`).
