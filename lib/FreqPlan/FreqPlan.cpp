#include "FreqPlan.h"

#include <math.h>

namespace fp {

namespace {

// How many prescaler values above the minimum are tried for an exact divisor.
constexpr long kPrescaleSearch = 64;

double clampDouble(double v, double lo, double hi) { return v < lo ? lo : (v > hi ? hi : v); }

bool moved(const Plan& p, const Plan& cur, int dir) { return (p.freq - cur.freq) * dir > cur.freq * 1e-12; }

bool inRange(const Plan& p, double lo, double hi) { return p.freq >= lo * (1 - 1e-9) && p.freq <= hi * (1 + 1e-9); }

long clampLong(long v, long lo, long hi) { return v < lo ? lo : (v > hi ? hi : v); }

Plan build(uint32_t prescale, uint32_t counts, long ccr) {
  Plan p{};
  p.psc = (uint16_t)(prescale - 1);
  p.arr = (uint16_t)(counts - 1);
  p.ccr = (uint16_t)clampLong(ccr, 1, (long)counts - 1);
  p.freq = kTimerClockHz / ((double)prescale * counts);
  p.duty = (double)p.ccr / counts;
  return p;
}

}  // namespace

Plan makePlan(double freq, double duty) {
  if (freq < kMinHz) freq = kMinHz;
  if (freq > kMaxHz) freq = kMaxHz;
  if (duty < 0) duty = 0;
  if (duty > 1) duty = 1;

  // The smallest prescaler that fits the period into 16 bits gives the most
  // counts and so the finest duty. Try a few larger ones as well: a prescaler
  // that divides the period exactly makes round frequencies come out exact.
  long total = lround(kTimerClockHz / freq);
  long minPrescale = (total + 65535) / 65536;
  if (minPrescale < 1) minPrescale = 1;
  uint32_t prescale = (uint32_t)minPrescale;
  uint32_t counts = (uint32_t)lround((double)total / minPrescale);
  long bestError = labs((long)counts * (long)prescale - total);
  for (long pr = minPrescale + 1; pr <= minPrescale + kPrescaleSearch && bestError > 0; pr++) {
    long c = lround((double)total / pr);
    if (c < (long)kMinCounts || c > 65536) continue;
    long error = labs(c * pr - total);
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
  const double mag = units > 0 ? units : -units;
  // Three significant digits of the current frequency (loop instead of
  // pow/log10 to keep the maths library out of a small flash).
  double step = 0.01;
  while (step * 1000.0 <= cur.freq) step *= 10.0;

  // Step along a grid of round numbers (3 significant digits) rather than from
  // the actual, rounded frequency: otherwise every detent adds the previous
  // rounding error and round values such as 200 kHz are never reached exactly.
  const double index = cur.freq / step;
  const long nearest = (long)(index + 0.5);
  long base;
  if (makePlan(nearest * step, duty).freq == cur.freq) {
    base = nearest;  // the current plan is the one for a grid point
  } else {
    long below = (long)index;
    base = dir > 0 ? below : below + (index > below ? 1 : 0);
  }

  const double target = clampDouble((base + dir * mag) * step, lo, hi);
  Plan p = makePlan(target, duty);
  if (moved(p, cur, dir)) return inRange(p, lo, hi) ? p : cur;

  // The grid point rounds to the frequency we already have (few counts per
  // period): take the neighbouring producible frequency instead.
  const double total = ((double)cur.psc + 1) * ((double)cur.arr + 1);
  for (int k = 1; k <= 8; k++) {
    p = makePlan(kTimerClockHz / (total - dir * k), duty);
    if (moved(p, cur, dir)) return inRange(p, lo, hi) ? p : cur;
  }
  return cur;
}

Plan stepDuty(const Plan& cur, int units) {
  Plan p = cur;
  const long counts = (long)cur.arr + 1;
  long unit = counts / 100;
  if (unit < 1) unit = 1;
  p.ccr = (uint16_t)clampLong((long)cur.ccr + units * unit, 1, counts - 1);
  p.duty = (double)p.ccr / counts;
  return p;
}

}  // namespace fp
