// Square wave generator: CH32V203F6P6 + SH1106 OLED + EC11 encoder + 3 buttons.
//
// After a splash screen the menu lists frequency bands, a decade each. A band
// is only a starting point: turn the encoder to highlight one and press PUSH to
// open the tuning screen at that frequency, where the encoder can then move the
// frequency anywhere from 1 Hz to the maximum.
// In the tuning screens the output follows the encoder at once, with nothing to
// confirm:
//  - turning changes the frequency, or the duty on the ratio screen,
//  - PUSH rounds the frequency to the nearest whole Hz, kHz or MHz,
//  - RATIO switches between the frequency and the ratio (duty) screens,
//  - BACK returns to the menu.
// In the menu BACK switches the output on or off.
#include <ch32v20x.h>
#include <FreqPlan.h>

#include "Clock.h"
#include "Display.h"
#include "Input.h"
#include "Output.h"
#include "Text.h"
#include "Time.h"

namespace {

// ---- Settings ---------------------------------------------------------------

constexpr double kStartFreqHz = 1000.0;  // output setting until the user changes it
constexpr double kStartDuty = 0.5;
constexpr uint32_t kSplashMs = 3000;
constexpr double kPercent = 100.0;
constexpr uint32_t kHzPerMHz = 1000000;

// A frequency within this (relative) distance of a band edge counts as inside it
constexpr double kBandTolerance = 1e-6;

// ---- Frequency bands --------------------------------------------------------

struct Band {
  const char* label;
  double lo;  // frequency the tuning screen starts at
  double hi;
};

const Band kBands[] = {
    {"1Hz - 10Hz", 1.0, 10.0},
    {"10Hz - 100Hz", 10.0, 100.0},
    {"100Hz - 1kHz", 100.0, 1e3},
    {"1kHz - 10kHz", 1e3, 10e3},
    {"10kHz - 100kHz", 10e3, 100e3},
    {"100kHz - 1MHz", 100e3, 1e6},
    {"1MHz - 10MHz", 1e6, 10e6},
    {"10MHz - 30MHz", 10e6, fp::kMaxHz},
};
constexpr int kBandCount = sizeof(kBands) / sizeof(kBands[0]);

// ---- Screen layout (pixels; text positions are baselines) ----------------------

constexpr int kScreenWidth = 128;

// Fonts: small for headers and hints, medium for menu items, large for the frequency
const uint8_t* const kFontSmall = u8g2_font_5x8_tr;
const uint8_t* const kFontMedium = u8g2_font_6x10_tr;
const uint8_t* const kFontLarge = u8g2_font_9x15_tr;

// Header: a line of small text with a rule under it
constexpr int kHeaderBaseline = 8;
constexpr int kHeaderRuleY = 11;

// Menu: kMenuRows items fit below the header, with a scroll bar down the right edge
constexpr int kMenuRows = 5;
constexpr int kMenuFirstBaseline = 22;
constexpr int kMenuRowHeight = 10;
constexpr int kMenuTextX = 4;
constexpr int kMenuHighlightAboveBaseline = 9;  // the highlight bar starts this far above the text
constexpr int kMenuHighlightHeight = 11;
constexpr int kScrollTrackX = 126;
constexpr int kScrollTrackTop = 14;
constexpr int kScrollTrackHeight = 50;
constexpr int kScrollThumbX = 125;
constexpr int kScrollThumbWidth = 3;
constexpr int kMenuHighlightWidth = kScrollThumbX - 2;  // stops short of the scroll bar

// Edit screens: the frequency, then the duty on the line below
constexpr int kFreqBaseline = 30;
constexpr int kDutyBaseline = 44;
constexpr int kDutyValueX = 30;
constexpr int kDutyFrameMargin = 2;  // gap between the duty text and its frame
constexpr int kDutyFrameAboveBaseline = 10;
constexpr int kDutyFrameHeight = 13;
constexpr int kHintLine1Baseline = 55;
constexpr int kHintLine2Baseline = 63;

// Splash and error screens
constexpr int kSplashTitleBaseline = 22;
constexpr int kSplashLine1Baseline = 38;
constexpr int kSplashLine2Baseline = 49;
constexpr int kSplashVersionBaseline = 62;
constexpr int kErrorTitleBaseline = 30;
constexpr int kErrorDetailBaseline = 45;
constexpr int kErrorHintBaseline = 58;

// ---- State ------------------------------------------------------------------

enum Screen { SCREEN_MENU, SCREEN_FREQ, SCREEN_RATIO };

u8g2_t* oled;

Screen screen = SCREEN_MENU;
int menuIndex = 0;  // highlighted band
int menuTop = 0;    // first band shown
bool dirty = true;  // the screen needs redrawing
bool outputOn = false;

double wantDuty = kStartDuty;  // duty the user asked for, kept across frequency changes
fp::Plan plan;                 // the output setting: what is running, or what will run when it is switched on

// ---- Drawing ----------------------------------------------------------------

void drawHeader(const char* left, const char* right) {
  u8g2_SetFont(oled, kFontSmall);
  u8g2_DrawStr(oled, 0, kHeaderBaseline, left);
  u8g2_DrawStr(oled, kScreenWidth - u8g2_GetStrWidth(oled, right), kHeaderBaseline, right);
  u8g2_DrawHLine(oled, 0, kHeaderRuleY, kScreenWidth);
}

void drawCentered(int baseline, const char* text) {
  u8g2_DrawStr(oled, (kScreenWidth - u8g2_GetStrWidth(oled, text)) / 2, baseline, text);
}

void drawScrollBar() {
  const int thumbHeight = kScrollTrackHeight * kMenuRows / kBandCount;
  const int thumbTop = kScrollTrackTop + menuTop * (kScrollTrackHeight - thumbHeight) / (kBandCount - kMenuRows);
  u8g2_DrawVLine(oled, kScrollTrackX, kScrollTrackTop, kScrollTrackHeight);
  u8g2_DrawBox(oled, kScrollThumbX, thumbTop, kScrollThumbWidth, thumbHeight);
}

void drawMenu() {
  Text status;
  if (outputOn) {
    status.add("ON ").addFreq(plan.freq).add(" ").addFixed(plan.duty * kPercent, 0).add("%");
  } else {
    status.add("OUTPUT OFF");
  }
  drawHeader(status.buf, "");

  u8g2_SetFont(oled, kFontMedium);
  for (int row = 0; row < kMenuRows; row++) {
    const int band = menuTop + row;
    const int baseline = kMenuFirstBaseline + row * kMenuRowHeight;
    const bool selected = band == menuIndex;
    if (selected) {
      u8g2_DrawBox(oled, 0, baseline - kMenuHighlightAboveBaseline, kMenuHighlightWidth, kMenuHighlightHeight);
      u8g2_SetDrawColor(oled, 0);  // draw the text dark on the highlight
    }
    u8g2_DrawStr(oled, kMenuTextX, baseline, kBands[band].label);
    u8g2_SetDrawColor(oled, 1);
  }
  drawScrollBar();
}

// The timer counts per output period: the resolution the duty can be set to
uint32_t countsPerPeriod(const fp::Plan& plan) { return ((uint32_t)plan.psc + 1) * ((uint32_t)plan.arr + 1); }

void drawEdit(bool ratioScreen) {
  Text counts;
  counts.add("N=").addUint(countsPerPeriod(plan));
  drawHeader(ratioScreen ? "RATIO" : "FREQUENCY", counts.buf);

  Text freq, duty;
  freq.addFreq(plan.freq);
  duty.addFixed(plan.duty * kPercent, 2).add("%");

  u8g2_SetFont(oled, kFontLarge);
  u8g2_DrawStr(oled, 0, kFreqBaseline, freq.buf);
  u8g2_SetFont(oled, kFontMedium);
  u8g2_DrawStr(oled, 0, kDutyBaseline, "Duty");
  u8g2_DrawStr(oled, kDutyValueX, kDutyBaseline, duty.buf);

  if (ratioScreen) {  // frame the field being edited
    u8g2_DrawFrame(oled, kDutyValueX - kDutyFrameMargin, kDutyBaseline - kDutyFrameAboveBaseline,
                   u8g2_GetStrWidth(oled, duty.buf) + 2 * kDutyFrameMargin, kDutyFrameHeight);
  }

  Text hint;
  hint.add("PUSH=round  RATIO=").add(ratioScreen ? "freq" : "duty");
  u8g2_SetFont(oled, kFontSmall);
  u8g2_DrawStr(oled, 0, kHintLine1Baseline, hint.buf);
  u8g2_DrawStr(oled, 0, kHintLine2Baseline, "BACK=menu");
}

void draw() {
  u8g2_ClearBuffer(oled);
  if (screen == SCREEN_MENU) drawMenu();
  else drawEdit(screen == SCREEN_RATIO);
  u8g2_SendBuffer(oled);
}

void showSplash() {
  u8g2_ClearBuffer(oled);
  u8g2_SetFont(oled, kFontLarge);
  drawCentered(kSplashTitleBaseline, "YAFG");
  u8g2_SetFont(oled, kFontMedium);
  drawCentered(kSplashLine1Baseline, "Yet Another");
  drawCentered(kSplashLine2Baseline, "Frequence Generator");
  u8g2_SetFont(oled, kFontSmall);
  drawCentered(kSplashVersionBaseline, "Version0.1");
  u8g2_SendBuffer(oled);
  timebase::delayMs(kSplashMs);
}

// The planner's register values assume this exact clock. If the build settings
// and fp::kTimerClockHz ever disagree, say so rather than output wrong frequencies.
void checkClock() {
  if (SystemCoreClock == (uint32_t)fp::kTimerClockHz) return;
  u8g2_ClearBuffer(oled);
  u8g2_SetFont(oled, kFontMedium);
  drawCentered(kErrorTitleBaseline, "CLOCK MISMATCH");
  Text clock;
  clock.addUint(SystemCoreClock / kHzPerMHz).add(" MHz");
  drawCentered(kErrorDetailBaseline, clock.buf);
  if (clock::usesCrystal()) {  // the usual cause: the crystal did not start
    u8g2_SetFont(oled, kFontSmall);
    drawCentered(kErrorHintBaseline, "Crystal not running?");
  }
  u8g2_SendBuffer(oled);
  for (;;) {
  }
}

// ---- Output control -----------------------------------------------------------

// Make `newPlan` the output setting, and drive the output from it right away
void changePlan(const fp::Plan& newPlan) {
  plan = newPlan;
  output::apply(plan);
  outputOn = true;
}

void toggleOutput() {
  if (outputOn) {
    output::stop();
  } else {
    output::apply(plan);
  }
  outputOn = !outputOn;
}

// ---- Menu -------------------------------------------------------------------

// Open the tuning screen near the chosen band. If the frequency is already
// inside it, keep that; otherwise start from the band's lower end. A running
// output follows the move.
void enterBand(int index) {
  const Band& band = kBands[index];
  const bool outside = plan.freq < band.lo * (1 - kBandTolerance) || plan.freq > band.hi * (1 + kBandTolerance);
  if (outside) {
    plan = fp::makePlan(band.lo, wantDuty);
    if (outputOn) output::apply(plan);
  }
  screen = SCREEN_FREQ;
}

// Move the highlight one band up or down, scrolling the list to keep it visible
void moveMenuSelection(int direction) {
  menuIndex += direction;
  if (menuIndex < 0) menuIndex = 0;
  if (menuIndex >= kBandCount) menuIndex = kBandCount - 1;
  if (menuIndex < menuTop) menuTop = menuIndex;
  if (menuIndex >= menuTop + kMenuRows) menuTop = menuIndex - kMenuRows + 1;
}

void handleMenu() {
  const int turn = input::takeFreqSteps();
  if (turn != 0) {
    moveMenuSelection(turn > 0 ? 1 : -1);  // one band per turn, however fast
    dirty = true;
  }
  if (input::pressed(input::BTN_PUSH)) {
    enterBand(menuIndex);
    input::flushEncoder();
    dirty = true;
  }
  if (input::pressed(input::BTN_BACK)) {
    toggleOutput();
    dirty = true;
  }
  input::pressed(input::BTN_RATIO);  // no meaning in the menu
}

// ---- Edit screens -------------------------------------------------------------

// Turning the encoder changes the frequency or, on the ratio screen, the duty.
// The other accumulator is discarded so it can't build up unseen.
void turnEncoder() {
  if (screen == SCREEN_FREQ) {
    const int steps = input::takeFreqSteps();
    input::takeDutySteps();
    if (steps == 0) return;
    changePlan(fp::stepFreq(plan, wantDuty, steps, fp::kMinHz, fp::kMaxHz));
  } else {
    const int steps = input::takeDutySteps();
    input::takeFreqSteps();
    if (steps == 0) return;
    changePlan(fp::stepDuty(plan, steps));
    wantDuty = plan.duty;
  }
  dirty = true;
}

void pressPush() {
  changePlan(fp::roundToWholeUnit(plan, wantDuty));
  dirty = true;
}

void pressRatio() {
  screen = screen == SCREEN_FREQ ? SCREEN_RATIO : SCREEN_FREQ;
  input::flushEncoder();
  dirty = true;
}

void pressBack() {
  screen = SCREEN_MENU;
  input::flushEncoder();
  dirty = true;
}

void handleEdit() {
  turnEncoder();
  if (input::pressed(input::BTN_PUSH)) pressPush();
  if (input::pressed(input::BTN_RATIO)) pressRatio();
  if (input::pressed(input::BTN_BACK)) pressBack();
}

}  // namespace

int main(void) {
  clock::begin();  // crystal build only: switch from the internal oscillator
  SystemCoreClockUpdate();
  timebase::begin();
  output::begin();
  input::begin();
  oled = display::begin();
  checkClock();
  showSplash();

  plan = fp::makePlan(kStartFreqHz, wantDuty);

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
