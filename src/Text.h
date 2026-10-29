// Tiny string builder with fixed-point number formatting. Avoids printf so the
// float formatting code stays out of the 32 KB flash.
#pragma once
#include <stddef.h>
#include <stdint.h>

struct Text {
  char buf[40];
  uint8_t len = 0;

  Text() { buf[0] = 0; }

  Text& add(const char* s) {
    while (*s && len < sizeof(buf) - 1) buf[len++] = *s++;
    buf[len] = 0;
    return *this;
  }

  Text& addUint(uint32_t v) {
    char tmp[11];
    int n = 0;
    do {
      tmp[n++] = (char)('0' + v % 10);
      v /= 10;
    } while (v);
    while (n && len < sizeof(buf) - 1) buf[len++] = tmp[--n];
    buf[len] = 0;
    return *this;
  }

  // Non-negative value with a fixed number of decimals, e.g. 12.5, 3 -> "12.500"
  Text& addFixed(double v, uint8_t decimals) {
    uint32_t scale = 1;
    for (uint8_t i = 0; i < decimals; i++) scale *= 10;
    uint32_t n = (uint32_t)(v * scale + 0.5);
    addUint(n / scale);
    if (decimals) {
      add(".");
      uint32_t frac = n % scale;
      for (uint32_t d = scale / 10; d > 1 && frac < d; d /= 10) add("0");
      addUint(frac);
    }
    return *this;
  }

  // Frequency with units, four or five significant figures
  Text& addFreq(double f) {
    if (f >= 1e6) return addFixed(f / 1e6, 5).add(" MHz");
    if (f >= 1e3) return addFixed(f / 1e3, 4).add(" kHz");
    return addFixed(f, 3).add(" Hz");
  }
};
