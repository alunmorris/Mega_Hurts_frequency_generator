// Square wave generator: CH32V203F6P6 + SH1106 OLED + EC11 encoder + 3 buttons.
//
// After a splash screen the menu lists frequency bands, a decade each. A band
// is only a starting point: turn the encoder to highlight one and press PUSH to
// open the tuning screen at that frequency, where the encoder can then move the
// frequency anywhere from 1 Hz to the maximum.
// In the edit screens turn to change the value, then:
//  - PUSH applies it to the output (after a ratio it returns to the frequency screen),
//  - RATIO switches between the frequency and the ratio (duty) screens,
//  - BACK returns to the menu, discarding anything not applied.
// In the menu BACK switches the output on or off.
#include <ch32v20x.h>
#include <FreqPlan.h>

#include "Display.h"
#include "Input.h"
#include "Output.h"
#include "Text.h"
#include "Time.h"

namespace {

u8g2_t* oled;

struct Range {
  const char* label;
  double lo;
  double hi;
};

const Range kRanges[] = {
    {"1Hz - 10Hz", 1.0, 10.0},
    {"10Hz - 100Hz", 10.0, 100.0},
    {"100Hz - 1kHz", 100.0, 1e3},
    {"1kHz - 10kHz", 1e3, 10e3},
    {"10kHz - 100kHz", 10e3, 100e3},
    {"100kHz - 1MHz", 100e3, 1e6},
    {"1MHz - 10MHz", 1e6, 10e6},
    {"10MHz - 30MHz", 10e6, fp::kMaxHz},
};
constexpr int kRangeCount = sizeof(kRanges) / sizeof(kRanges[0]);
constexpr int kMenuRows = 5;  // items that fit on the screen below the header
constexpr uint32_t kSplashMs = 3000;

enum Screen { SCREEN_MENU, SCREEN_FREQ, SCREEN_RATIO };

Screen screen = SCREEN_MENU;
int menuIndex = 0;
int menuTop = 0;  // first visible menu item
bool dirty = true;
bool outputOn = false;

double wantDuty = 0.5;  // duty the user asked for, kept across frequency changes
fp::Plan applied;       // what the output is (or will be) running
fp::Plan pending;       // what is being edited

void drawHeader(const char* left, const char* right) {
  u8g2_SetFont(oled, u8g2_font_5x8_tr);
  u8g2_DrawStr(oled, 0, 8, left);
  u8g2_DrawStr(oled, 128 - u8g2_GetStrWidth(oled, right), 8, right);
  u8g2_DrawHLine(oled, 0, 11, 128);
}

void drawMenu() {
  Text head;
  if (outputOn) head.add("ON ").addFreq(applied.freq).add(" ").addFixed(applied.duty * 100.0, 0).add("%");
  else head.add("OUTPUT OFF");
  drawHeader(head.buf, "");

  u8g2_SetFont(oled, u8g2_font_6x10_tr);
  for (int row = 0; row < kMenuRows; row++) {
    int i = menuTop + row;
    int baseline = 22 + row * 10;
    if (i == menuIndex) {
      u8g2_DrawBox(oled, 0, baseline - 9, 123, 11);
      u8g2_SetDrawColor(oled, 0);
    }
    u8g2_DrawStr(oled, 4, baseline, kRanges[i].label);
    u8g2_SetDrawColor(oled, 1);
  }

  // Scroll bar: a track down the right edge with a thumb for the visible rows
  const int trackTop = 14, trackHeight = 50;
  const int thumbHeight = trackHeight * kMenuRows / kRangeCount;
  const int thumbTop = trackTop + menuTop * (trackHeight - thumbHeight) / (kRangeCount - kMenuRows);
  u8g2_DrawVLine(oled, 126, trackTop, trackHeight);
  u8g2_DrawBox(oled, 125, thumbTop, 3, thumbHeight);
}

void drawEdit(bool ratio) {
  Text counts;
  counts.add("N=").addUint(((uint32_t)pending.psc + 1) * ((uint32_t)pending.arr + 1));
  drawHeader(ratio ? "RATIO" : "FREQUENCY", counts.buf);

  Text freq, duty;
  freq.addFreq(pending.freq);
  duty.addFixed(pending.duty * 100.0, 2).add("%");

  u8g2_SetFont(oled, u8g2_font_9x15_tr);
  u8g2_DrawStr(oled, 0, 30, freq.buf);
  u8g2_SetFont(oled, u8g2_font_6x10_tr);
  u8g2_DrawStr(oled, 0, 44, "Duty");
  u8g2_DrawStr(oled, 30, 44, duty.buf);

  if (ratio) u8g2_DrawFrame(oled, 28, 34, u8g2_GetStrWidth(oled, duty.buf) + 4, 13);  // edited field

  const bool changed = pending.psc != applied.psc || pending.arr != applied.arr || pending.ccr != applied.ccr;
  u8g2_SetFont(oled, u8g2_font_5x8_tr);
  Text keys;
  keys.add(changed ? "* " : "  ").add("PUSH=set  RATIO=").add(ratio ? "freq" : "duty");
  u8g2_DrawStr(oled, 0, 55, keys.buf);
  u8g2_DrawStr(oled, 0, 63, "  BACK=menu");
}

void drawCentered(int y, const char* text) {
  u8g2_DrawStr(oled, (128 - u8g2_GetStrWidth(oled, text)) / 2, y, text);
}

void showSplash() {
  u8g2_ClearBuffer(oled);
  u8g2_SetFont(oled, u8g2_font_9x15_tr);
  drawCentered(22, "YAFG");
  u8g2_SetFont(oled, u8g2_font_6x10_tr);
  drawCentered(38, "Yet Another");
  drawCentered(49, "Frequence Generator");
  u8g2_SetFont(oled, u8g2_font_5x8_tr);
  drawCentered(62, "Version0.1");
  u8g2_SendBuffer(oled);
  timebase::delayMs(kSplashMs);
}

// The planner's register values assume this exact clock. If the build settings
// and fp::kTimerClockHz ever disagree, say so rather than output wrong frequencies.
void checkClock() {
  if (SystemCoreClock == (uint32_t)fp::kTimerClockHz) return;
  u8g2_ClearBuffer(oled);
  u8g2_SetFont(oled, u8g2_font_6x10_tr);
  drawCentered(30, "CLOCK MISMATCH");
  Text clock;
  clock.addUint(SystemCoreClock / 1000000).add(" MHz");
  drawCentered(45, clock.buf);
  u8g2_SendBuffer(oled);
  for (;;) {
  }
}

void draw() {
  u8g2_ClearBuffer(oled);
  if (screen == SCREEN_MENU) drawMenu();
  else drawEdit(screen == SCREEN_RATIO);
  u8g2_SendBuffer(oled);
}

// Open the tuning screen near the chosen band. If the frequency being edited is
// already inside it, keep that; otherwise start from the band's lower end.
void enterRange(int index) {
  const Range& r = kRanges[index];
  if (pending.freq < r.lo * (1 - 1e-6) || pending.freq > r.hi * (1 + 1e-6)) {
    pending = fp::makePlan(r.lo, wantDuty);
  }
  screen = SCREEN_FREQ;
}

void applyPending() {
  applied = pending;
  output::apply(applied);
  outputOn = true;
}

void handleMenu() {
  int turn = input::takeFreqSteps();
  if (turn != 0) {
    menuIndex += turn > 0 ? 1 : -1;
    if (menuIndex < 0) menuIndex = 0;
    if (menuIndex >= kRangeCount) menuIndex = kRangeCount - 1;
    if (menuIndex < menuTop) menuTop = menuIndex;
    if (menuIndex >= menuTop + kMenuRows) menuTop = menuIndex - kMenuRows + 1;
    dirty = true;
  }
  if (input::pressed(input::BTN_PUSH)) {
    enterRange(menuIndex);
    input::flushEncoder();
    dirty = true;
  }
  if (input::pressed(input::BTN_BACK)) {
    if (outputOn) {
      output::stop();
      outputOn = false;
    } else {
      output::apply(applied);
      outputOn = true;
    }
    dirty = true;
  }
  input::pressed(input::BTN_RATIO);  // nothing to go back to
}

void handleEdit() {
  if (screen == SCREEN_FREQ) {
    int steps = input::takeFreqSteps();
    input::takeDutySteps();
    if (steps != 0) {
      pending = fp::stepFreq(pending, wantDuty, steps, fp::kMinHz, fp::kMaxHz);
      dirty = true;
    }
  } else {
    int steps = input::takeDutySteps();
    input::takeFreqSteps();
    if (steps != 0) {
      pending = fp::stepDuty(pending, steps);
      wantDuty = pending.duty;
      dirty = true;
    }
  }
  if (input::pressed(input::BTN_PUSH)) {
    applyPending();
    // Once the duty is set, go back to tuning the frequency
    if (screen == SCREEN_RATIO) {
      screen = SCREEN_FREQ;
      input::flushEncoder();
    }
    dirty = true;
  }
  if (input::pressed(input::BTN_RATIO)) {
    screen = screen == SCREEN_FREQ ? SCREEN_RATIO : SCREEN_FREQ;
    input::flushEncoder();
    dirty = true;
  }
  if (input::pressed(input::BTN_BACK)) {
    pending = applied;
    wantDuty = applied.duty;
    screen = SCREEN_MENU;
    input::flushEncoder();
    dirty = true;
  }
}

}  // namespace

int main(void) {
  SystemCoreClockUpdate();
  timebase::begin();
  output::begin();
  input::begin();
  oled = display::begin();
  checkClock();
  showSplash();

  applied = fp::makePlan(1000.0, wantDuty);
  pending = applied;

  for (;;) {
    input::poll();
    if (screen == SCREEN_MENU) handleMenu();
    else handleEdit();

    if (dirty) {
      dirty = false;
      draw();
    }
  }
}
