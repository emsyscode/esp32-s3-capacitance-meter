#undef NDEBUG
#include "../CapacitanceMeter/Meter.h"
#include <string.h>
#include <assert.h>
using namespace meter;
static void checkFilmReference() {
  // Replay the Rev A bench log with the nominal 1 nF polyester reference.
  Calibration c{};
  Samples s{};
  assert(c.setZero(57.94883));
  s.push(periodUs(200000,250,100,900));
  s.push(periodUs(200000,250,100,901));
  assert(s.stable && s.period == 800.5);
  assert(!c.calibrated(Range::Small));
  Reading before = reading(Range::Small,s,c);
  assert(!strcmp(before.digits,"2.25") && !strcmp(before.unit,"nF"));
  assert(c.setSmall(s.period,1000));
  assert(c.calibrated(Range::Small) && !c.calibrated(Range::Large));
  assert(fabs(c.smallSlope - 0.74255117) < 1e-8);
  Reading after = reading(Range::Small,s,c);
  assert(!strcmp(after.digits,"1.00") && !strcmp(after.unit,"nF"));
  // Bad units, out-of-bounds inputs and a missing part must preserve the scale.
  const double saved = c.smallSlope;
  assert(!c.setSmall(s.period,1) && !c.setSmall(s.period,1201));
  assert(!c.setSmall(c.zero,1000) && c.smallSlope == saved);
  assert(c.setSmall(s.period,1012.5));
  assert(fabs(c.pf(Range::Small,s.period)-1012.5)<1e-6);
}
static void checkScale() {
  // Model an oscillator with twice the assumed period. Zero corrects the
  // empty socket only. Each range needs its own reference measurement.
  Calibration c{};
  assert(c.setZero(32));
  assert(fabs(c.pf(Range::Small,98)-200)<0.001);
  assert(c.setSmall(98,100));
  assert(fabs(c.pf(Range::Small,692)-1000)<0.001);
  const double usPerNf = 2.0 * 330.0/331.0;
  assert(fabs(c.pf(Range::Large,1000*usPerNf)-2e6)<0.001);
  // Synthetic 100 nF in gated mode, 1 uF in timestamp mode.
  double a = periodUs(200000,1003,0,0);
  double b = periodUs(200000,100,100,2094);
  assert(c.setLarge(a,100,b,1000));
  assert(fabs(c.pf(Range::Large,4700*usPerNf)-4.7e6)<470);
  // Compare both timing paths at the 300-edge handoff.
  assert(fabs(periodUs(200000,300,0,0)-periodUs(200000,299,100,767))<1);
}
static void checkLargeReferences() {
  Calibration c{};
  // A 1 uF reference should give a longer period than the 100 nF part.
  assert(c.setLarge(77.664, 100, 776.64, 1000));
  const auto saved = c;
  assert(!c.setLarge(77.664, 100, 15.4474, 1000));
  assert(!c.setLarge(77.664, 100, 776.64, 1));
  assert(c.largeSlope == saved.largeSlope && c.largeOffset == saved.largeOffset);
  assert(fabs(c.pf(Range::Large, 155.328) - 200000) < 0.001);
}

int main() {
  checkLargeReferences();
  checkFilmReference();
  checkScale();
  assert(decode(true,true)==Range::Small);
  assert(decode(false,true)==Range::Large);
  assert(decode(true,false)==Range::Drain);
  assert(decode(false,false)==Range::Invalid);
  assert(!done(199999,4000000) && done(200000,4000000));
  assert(!done(3500000,1) && done(6000000,0));
  assert(periodUs(200000,4000000,0,0)==0.05);
  assert(periodUs(3500000,2,1000000,3000000)==2000000);
  assert(periodUs(200000,10,0xffffff00u,744)==1000);
  assert(!periodUs(6000000,1,1,0));
  Calibration c{};
  Samples s{};
  assert(!c.setZero(2000) && !c.setSmall(56,100));
  assert(c.setZero(20) && c.setSmall(56,100));
  assert(!c.setLarge(100,100,100,1000));
  assert(c.setLarge(110.2,100,1100.2,1000));
  const double values[] = {10., 100., 1000., 100000., 1000000., 1e9};
  for (double pf : values) {
    Range r = pf < 100000 ? Range::Small : Range::Large;
    double t = r == Range::Small ? 20 + 0.36*pf : 0.2 + 0.0011*pf;
    assert(fabs(c.pf(r,t)-pf)<0.0001);
    s.push(t); s.push(t);
    assert(*reading(r,s,c).digits);
  }
  s.push(20);
  assert(!s.stable);
  s.push(20);
  assert(!strcmp(reading(Range::Small,s,c).hint,"EMPTY"));
  assert(!strcmp(reading(Range::Large,s,c).hint,"USE SMALL"));
  assert(!strcmp(format(999.6).unit,"nF"));
  assert(!strcmp(format(1000000000).digits,"1000"));
  puts("Meter tests passed");
}
