// Tiny string builder with fixed-point number formatting. Avoids printf so the
// float formatting code stays out of the 32 KB flash.
#pragma once
#include <stddef.h>
#include <stdint.h>

struct Text {
  static constexpr size_t kCapacity = 40;
  static constexpr uint32_t kBase = 10;
  static constexpr uint8_t kUintDigits = 10;  // a 32-bit unsigned value has at most 10 digits

  // Frequency formatting: where each unit starts and how many decimals it shows
  static constexpr double kHzPerKHz = 1e3;
  static constexpr double kHzPerMHz = 1e6;
  static constexpr uint8_t kMHzDecimals = 5;
  static constexpr uint8_t kKHzDecimals = 4;
  static constexpr uint8_t kHzDecimals = 3;

  char buf[kCapacity];
  uint8_t len = 0;

  Text() { buf[0] = 0; }

  Text& add(const char* s) {
    while (*s && len < kCapacity - 1) buf[len++] = *s++;
    buf[len] = 0;
    return *this;
  }

  Text& addUint(uint32_t v) {
    char digits[kUintDigits];  // least significant first
    int n = 0;
    do {
      digits[n++] = (char)('0' + v % kBase);
      v /= kBase;
    } while (v);
    while (n && len < kCapacity - 1) buf[len++] = digits[--n];
    buf[len] = 0;
    return *this;
  }

  // Non-negative value with a fixed number of decimals, e.g. 12.5, 3 -> "12.500"
  Text& addFixed(double v, uint8_t decimals) {
    uint32_t scale = 1;  // 10 to the power of `decimals`
    for (uint8_t i = 0; i < decimals; i++) scale *= kBase;
    const uint32_t scaled = (uint32_t)(v * scale + 0.5);  // rounded to the last decimal
    addUint(scaled / scale);
    if (decimals) {
      add(".");
      const uint32_t fraction = scaled % scale;
      // leading zeros of the fraction, e.g. the two in "12.005"
      for (uint32_t place = scale / kBase; place > 1 && fraction < place; place /= kBase) add("0");
      addUint(fraction);
    }
    return *this;
  }

  // Frequency with units, four or five significant figures
  Text& addFreq(double f) {
    if (f >= kHzPerMHz) return addFixed(f / kHzPerMHz, kMHzDecimals).add(" MHz");
    if (f >= kHzPerKHz) return addFixed(f / kHzPerKHz, kKHzDecimals).add(" kHz");
    return addFixed(f, kHzDecimals).add(" Hz");
  }
};
