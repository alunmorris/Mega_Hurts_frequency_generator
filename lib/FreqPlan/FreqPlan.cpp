#include "FreqPlan.h"

#include <math.h>

namespace fp {

namespace {

// A 16-bit timer register holds 0..65535, so a period is at most 65536 counts.
constexpr long kMaxCountsPerPeriod = 65536;

// How many prescaler values above the minimum are tried for an exact divisor.
constexpr long kPrescaleSearch = 64;

// Two frequencies closer than this (relative) count as the same one.
constexpr double kSameFreqTolerance = 1e-12;

// How far outside a [lo, hi] range a result may land through rounding (relative).
constexpr double kRangeTolerance = 1e-9;

// Frequencies are stepped on a grid of three significant digits, so the step is
// a thousandth of the leading power of ten: 0.01 Hz at 1.00 Hz, 10 Hz at 1.00 kHz.
constexpr double kGridSpan = 1000.0;
constexpr double kFinestStep = 0.01;  // Hz, the step at the lowest frequency
constexpr double kDecade = 10.0;

// How many neighbouring producible frequencies are tried when a grid step maps
// back onto the current frequency.
constexpr int kNeighbourSearch = 8;

// One duty step is this fraction of the period (1%), and at least one count.
constexpr long kCountsPerDutyStep = 100;

// The units a frequency is shown in, for rounding to a whole number of them
constexpr double kHzPerKHz = 1e3;
constexpr double kHzPerMHz = 1e6;

double clampDouble(double v, double lo, double hi) { return v < lo ? lo : (v > hi ? hi : v); }

long clampLong(long v, long lo, long hi) { return v < lo ? lo : (v > hi ? hi : v); }

long roundToLong(double v) { return (long)(v + 0.5); }  // for non-negative values

// Did stepping in direction `dir` (+1 up, -1 down) really change the frequency?
bool moved(const Plan& p, const Plan& cur, int dir) {
  return (p.freq - cur.freq) * dir > cur.freq * kSameFreqTolerance;
}

bool inRange(const Plan& p, double lo, double hi) {
  return p.freq >= lo * (1 - kRangeTolerance) && p.freq <= hi * (1 + kRangeTolerance);
}

// Fills in the register values for a prescaler and a period length in counts.
Plan build(uint32_t prescale, uint32_t counts, long ccr) {
  Plan p{};
  p.psc = (uint16_t)(prescale - 1);
  p.arr = (uint16_t)(counts - 1);
  p.ccr = (uint16_t)clampLong(ccr, 1, (long)counts - 1);  // never fully low or fully high
  p.freq = kTimerClockHz / ((double)prescale * counts);
  p.duty = (double)p.ccr / counts;
  return p;
}

// The step size for a frequency: three significant digits of it.
// (A loop rather than pow/log10, to keep the maths library out of a small flash.)
double gridStep(double freq) {
  double step = kFinestStep;
  while (step * kGridSpan <= freq) step *= kDecade;
  return step;
}

// Index (in units of `step`) of the grid point a step in direction `dir` starts from.
long gridBase(const Plan& cur, double duty, double step, int dir) {
  const double index = cur.freq / step;
  const long nearest = roundToLong(index);
  if (makePlan(nearest * step, duty).freq == cur.freq) {
    return nearest;  // the current plan is the one for that grid point
  }
  // Off the grid (for example after a band change): start from the grid point
  // just behind the current frequency, so the step lands in front of it.
  const long below = (long)index;
  return dir > 0 ? below : below + (index > below ? 1 : 0);
}

}  // namespace

Plan makePlan(double freq, double duty) {
  freq = clampDouble(freq, kMinHz, kMaxHz);
  duty = clampDouble(duty, 0.0, 1.0);

  // The smallest prescaler that fits the period into 16 bits gives the most
  // counts and so the finest duty. Try a few larger ones as well: a prescaler
  // that divides the period exactly makes round frequencies come out exact.
  const long total = lround(kTimerClockHz / freq);  // timer clocks per output period
  long minPrescale = (total + kMaxCountsPerPeriod - 1) / kMaxCountsPerPeriod;
  if (minPrescale < 1) minPrescale = 1;

  uint32_t prescale = (uint32_t)minPrescale;
  uint32_t counts = (uint32_t)lround((double)total / minPrescale);
  long bestError = labs((long)counts * (long)prescale - total);
  for (long pr = minPrescale + 1; pr <= minPrescale + kPrescaleSearch && bestError > 0; pr++) {
    const long c = lround((double)total / pr);
    if (c < (long)kMinCounts || c > kMaxCountsPerPeriod) continue;
    const long error = labs(c * pr - total);
    if (error < bestError) {
      bestError = error;
      prescale = (uint32_t)pr;
      counts = (uint32_t)c;
    }
  }
  if (counts < kMinCounts) counts = kMinCounts;
  return build(prescale, counts, lround(duty * counts));
}

Plan stepFreq(const Plan& cur, double duty, int units, double lo, double hi) {
  if (units == 0) return cur;
  const int dir = units > 0 ? 1 : -1;
  const double distance = units > 0 ? units : -units;

  // Step along a grid of round numbers rather than from the actual, rounded
  // frequency: otherwise every detent adds the previous rounding error and
  // round values such as 200 kHz are never reached exactly.
  const double step = gridStep(cur.freq);
  const long base = gridBase(cur, duty, step, dir);
  const double target = clampDouble((base + dir * distance) * step, lo, hi);

  Plan p = makePlan(target, duty);
  if (moved(p, cur, dir)) return inRange(p, lo, hi) ? p : cur;

  // The grid point rounds to the frequency we already have (few counts per
  // period): take the neighbouring producible frequency instead.
  const double total = ((double)cur.psc + 1) * ((double)cur.arr + 1);
  for (int k = 1; k <= kNeighbourSearch; k++) {
    p = makePlan(kTimerClockHz / (total - dir * k), duty);
    if (moved(p, cur, dir)) return inRange(p, lo, hi) ? p : cur;
  }
  return cur;
}

Plan stepDuty(const Plan& cur, int units) {
  Plan p = cur;
  const long counts = (long)cur.arr + 1;
  long unit = counts / kCountsPerDutyStep;
  if (unit < 1) unit = 1;
  p.ccr = (uint16_t)clampLong((long)cur.ccr + units * unit, 1, counts - 1);
  p.duty = (double)p.ccr / counts;
  return p;
}

Plan roundToWholeUnit(const Plan& cur, double duty) {
  double unit = 1.0;  // Hz
  if (cur.freq >= kHzPerMHz) unit = kHzPerMHz;
  else if (cur.freq >= kHzPerKHz) unit = kHzPerKHz;

  const double wholeUnits = (double)roundToLong(cur.freq / unit);
  return makePlan(wholeUnits * unit, duty);  // makePlan keeps it within the limits
}

}  // namespace fp
