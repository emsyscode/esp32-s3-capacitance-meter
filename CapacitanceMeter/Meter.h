#pragma once
#include <math.h>
#include <stdint.h>
#include <stdio.h>

namespace meter {
enum class Range { Small, Large, Drain, Invalid };
inline Range decode(bool pin15, bool pin16) {
  if (!pin15 && !pin16) return Range::Invalid;
  if (!pin16) return Range::Drain;
  return pin15 ? Range::Small : Range::Large;
}
inline const char *name(Range r) {
  switch (r) {
    case Range::Small: return "SMALL";
    case Range::Large: return "LARGE";
    case Range::Drain: return "DISCHARGE";
    default: return "SWITCH";
  }
}
inline bool measuring(Range r) { return r == Range::Small || r == Range::Large; }

// PCNT counts rising edges. At low rates use two hardware watch events,
// so the unknown phase at the start of the gate does not affect the result.
constexpr uint32_t gateUs = 200000, timeoutUs = 6000000;
inline bool done(uint32_t elapsed, int count) {
  return (elapsed >= gateUs && count >= 2) || elapsed >= timeoutUs;
}
inline double periodUs(uint32_t elapsed, int count, uint32_t first, uint32_t second) {
  if (count >= 300) return double(elapsed) / count;
  if (count < 2 || !first || !second) return 0;
  const uint32_t delta = second - first; // microsecond timer may wrap
  return delta > 0 && delta <= elapsed ? delta : 0;
}

struct Samples {
  double previous = 0, period = 0;
  bool stable = false;
  void push(double t) {
    stable = t > 0 && previous > 0 && fabs(t - previous) <= 0.035 * t;
    period = stable ? 0.5 * (t + previous) : t;
    previous = t;
  }
};

// Periods in microseconds. The small slope is us/pF, the large slope us/nF.
// K = 1 is only an initial estimate until a reference has been measured.
struct Calibration {
  double zero = 0, smallSlope = 0;
  double largeOffset = 0, largeSlope = 0;
  bool calibrated(Range r) const {
    return r == Range::Small ? zero > 0 && smallSlope > 0 :
           r == Range::Large && largeSlope > 0;
  }
  double pf(Range r, double t) const {
    if (r == Range::Small) return (t - zero) / (smallSlope > 0 ? smallSlope : 0.33);
    return 1000 * (t - largeOffset) / (largeSlope > 0 ? largeSlope : 330.0 / 331.0);
  }
  bool setZero(double t) {
    if (!(t > 2 && t < 85)) return false;
    zero = t;
    return true;
  }
  bool setSmall(double t, double refPf) {
    // Include 1 nF references and allow their measured value up to 1.2 nF.
    if (!zero || !(refPf >= 50 && refPf <= 1200)) return false;
    double gain = (t - zero) / refPf;
    if (!(gain > 0.08 && gain < 1.0)) return false;
    smallSlope = gain;
    return true;
  }
  bool setLarge(double ta, double aNf, double tb, double bNf) {
    if (!(ta > 0 && aNf >= 50 && aNf <= 200 && bNf >= 500 && bNf <= 2000)) return false;
    double gain = (tb - ta) / (bNf - aNf);
    double offset = ta - aNf * gain;
    if (!(gain > 0.25 && gain < 3 && fabs(offset) < ta * 0.25)) return false;
    largeSlope = gain;
    largeOffset = offset;
    return true;
  }
};

struct Reading {
  char digits[12] = {};
  const char *unit = "";
  const char *hint = "";
};
inline Reading format(double pf) {
  Reading v;
  double n = pf;
  v.unit = "pF";
  if (pf >= 999500) { n /= 1e6; v.unit = "uF"; }
  else if (pf >= 999.5) { n /= 1000; v.unit = "nF"; }
  snprintf(v.digits, sizeof v.digits, "%.*f", n < 9.995 ? 2 : n < 99.95 ? 1 : 0, n);
  return v;
}
inline Reading reading(Range r, const Samples &s, const Calibration &cal) {
  if (r == Range::Invalid) return {"", "", "CHECK SWITCH"};
  if (r == Range::Drain) return {"", "", "DISCHARGE"};
  if (!s.period) return {"", "", "NO PULSES"};
  if (!s.stable) return {"", "", "SETTLING"};
  if (r == Range::Small && !cal.zero) return {"", "", "ZERO EMPTY"};
  const double pf = cal.pf(r, s.period);
  if (r == Range::Small && pf < -5) return {"", "", "ZERO AGAIN"};
  if (r == Range::Small && pf < 5) return {"", "", "EMPTY"};
  if (r == Range::Small && pf > 120000) return {"", "", "USE LARGE"};
  if (r == Range::Large && pf < 80000) return {"", "", "USE SMALL"};
  if (r == Range::Large && pf > 1.25e9) return {"", "", "OVER RANGE"};
  Reading v = format(pf);
  if (pf < 10 || pf > 1e9) v.hint = "AT LIMIT";
  return v;
}
} // namespace meter
