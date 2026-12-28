#include <Arduino.h>
#include <Preferences.h>
#include "Panel.h"
#include "Counter.h"
#include "Screen.h"

using meter::Range;
constexpr int largePin = 15, dischargePin = 16, zeroPin = 6;
constexpr uint32_t debounceMs = 35, dischargeMs = 7000;
static_assert(panel::width == screen::width && panel::height == screen::height);

Preferences prefs;
meter::Calibration calibration;
meter::Samples samples;
Range range = Range::Invalid, candidate = Range::Invalid;
bool storeReady, counterReady, switching = true, zeroPending = false;
uint32_t changedAt, enteredAt, zeroAt;
int displayedSeconds = -1;
double referenceA = 0, referenceNf = 0;

void show(const meter::Reading &v, const char *footer, uint16_t color = screen::mint) {
  screen::draw(range, calibration.calibrated(range), v, footer, color);
  panel::startFrame();
  for (auto &row : screen::pixels) SPI.writePixels(row, sizeof row);
  panel::release();
}

void message(const char *title, const char *detail, uint16_t color = screen::amber) {
  show({"", "", title}, detail, color);
}

void diagnostics() {
  Serial.printf("SW1=%s GPIO15=%d GPIO16=%d ZERO=%d PCNT=%s NVS=%s\n",
                meter::name(range), digitalRead(largePin), digitalRead(dischargePin),
                digitalRead(zeroPin), counterReady ? "OK" : "FAIL", storeReady ? "OK" : "RAM only");
  Serial.printf("zero=%.5f us  small=%.6f us/pF  large=%.6f us/nF  offset=%.4f us\n",
                calibration.zero, calibration.smallSlope, calibration.largeSlope, calibration.largeOffset);
  Serial.println("Small: z (empty), then s <pF> (50-1200 pF). For 1 nF send s 1000.");
  Serial.println("Large: a 100 then b 1000 (both nF).");
  Serial.println("Use actual reference values. Commands end with newline. ? status, reset clears calibration.");
}

void saveCalibration() {
  if (!storeReady || prefs.putBytes("calA", &calibration, sizeof calibration) != sizeof calibration) {
    storeReady = false;
    Serial.println("Storage error. Calibration is RAM only.");
  } else Serial.println("Calibration saved.");
}

void armZero() {
  if (range != Range::Small || switching || !counterReady) {
    Serial.println("Zero requires Small with J1 empty.");
    return;
  }
  counter::cancel();
  zeroPending = true;
  samples = {};
  zeroAt = millis();
  message("ZEROING", "J1 EMPTY - HANDS OFF");
}

void command(const char *str) {
  if (!strcmp(str, "?")) { diagnostics(); return; }
  if (!strcmp(str, "z")) { armZero(); return; }
  if (!strcmp(str, "reset")) {
    counter::cancel();
    zeroPending = false;
    calibration = {};
    samples = {};
    referenceA = 0;
    saveCalibration();
    diagnostics();
    return;
  }
  char key, extra;
  double ref;
  if (sscanf(str, "%c %lf %c", &key, &ref, &extra) != 2 || !isfinite(ref)) {
    diagnostics();
    return;
  }
  if (switching || zeroPending || !samples.stable || !counterReady) {
    Serial.println("Wait for a stable period before calibrating.");
    return;
  }
  const double t = samples.period;
  if (range == Range::Large && key == 'a' && ref >= 50 && ref <= 200 &&
      t > ref * 0.25 && t < ref * 3) {
    referenceA = t;
    referenceNf = ref;
    Serial.printf("A = %.4f us. Fit the second reference, wait for stability, then b <nF>.\n", t);
    return;
  }
  bool ok = (range == Range::Small && key == 's' && calibration.setSmall(t, ref)) ||
            (range == Range::Large && key == 'b' &&
             calibration.setLarge(referenceA, referenceNf, t, ref));
  if (!ok) {
    if (key == 's') {
      Serial.println("Small calibration rejected. Zero empty in Small, then fit a 50-1200 pF reference and enter its value in pF.");
      return;
    }
    Serial.println("Rejected. Check range, reference units, zero and period. Type ? for help.");
    return;
  }
  counter::cancel();
  if (key == 's') Serial.printf("Small reference %.3f pF, period %.4f us, scale %.6f us/pF\n",
                                ref, t, calibration.smallSlope);
  if (key == 'b') referenceA = 0;
  saveCalibration();
  diagnostics();
}

void readSerial() {
  static char line[48];
  static size_t n = 0;
  static bool overflow = false;
  for (int i = 0; i < 64 && Serial.available(); ++i) {
    const int c = Serial.read();
    if (c == '\r' || c == '\n') {
      line[n] = 0;
      if (n && !overflow) command(line);
      n = 0;
      overflow = false;
    } else if (n < sizeof(line)-1) line[n++] = char(c);
    else overflow = true;
  }
}

void report(double t) {
  samples.push(t);
  const double hz = samples.period > 0 ? 1e6/samples.period : 0;
  char footer[40];
  if (hz >= 1000) snprintf(footer, sizeof footer, "%.2f KHZ", hz/1000);
  else snprintf(footer, sizeof footer, "%.3f HZ", hz);
  const auto v = meter::reading(range, samples, calibration);
  Serial.printf("%s %d edges  %.4f us  %.3f Hz  %s  %s%s %s\n", meter::name(range),
    counter::edges, samples.period, hz, calibration.calibrated(range) ? "CAL" : "EST",
    v.digits, v.unit, v.hint);
  if (zeroPending) {
    if (samples.stable && calibration.setZero(samples.period)) {
      zeroPending = false;
      saveCalibration();
      Serial.printf("Empty socket %.5f us\n", calibration.zero);
      message("ZERO SET", storeReady ? "INSERT CAPACITOR" : "RAM ONLY", screen::mint);
    } else if (!t || samples.stable || millis()-zeroAt > 4000) {
      zeroPending = false;
      message("ZERO FAILED", "CHECK J1 AND GPIO7", screen::red);
      Serial.println("Zero rejected. Empty J1 and check GPIO7.");
    }
    return;
  }
  if (!t) show(v, "CHECK GPIO7 AND RANGE", screen::red);
  else if (!calibration.zero && range == Range::Small && samples.stable)
    show(v, "EMPTY J1 THEN PRESS ZERO", screen::amber);
  else if (*v.digits && *v.hint) show(v, v.hint, screen::amber);
  else show(v, footer);
}

void controls(uint32_t now) {
  const Range raw = meter::decode(digitalRead(largePin), digitalRead(dischargePin));
  if (raw != candidate) {
    candidate = raw;
    changedAt = now;
    switching = true;
    counter::cancel();
    samples = {};
    zeroPending = false;
  }
  if (switching && now-changedAt >= debounceMs) {
    switching = false;
    range = candidate;
    enteredAt = now;
    displayedSeconds = -1;
    diagnostics();
    if (range == Range::Invalid) message("SWITCH", "CHECK GPIO15 AND GPIO16", screen::red);
    else if (meter::measuring(range)) {
      if (counterReady) message("MEASURING", "GPIO7", screen::mint);
      else message("PCNT ERROR", "CHECK SERIAL", screen::red);
    }
  }
  static bool last = false, down = false;
  static uint32_t buttonAt = 0;
  bool pressed = !digitalRead(zeroPin);
  if (pressed != last) { last = pressed; buttonAt = now; }
  if (down != last && now-buttonAt >= debounceMs) {
    down = last;
    if (!down) armZero(); // allow the hand to move away after release
  }
}

void setup() {
  pinMode(largePin, INPUT_PULLUP);
  pinMode(dischargePin, INPUT_PULLUP);
  pinMode(zeroPin, INPUT_PULLUP);
  Serial.begin(115200);
  storeReady = prefs.begin("capmeter", false);
  if (storeReady && prefs.isKey("calA") && prefs.getBytesLength("calA") == sizeof calibration)
    prefs.getBytes("calA", &calibration, sizeof calibration);
  counterReady = counter::begin();
  panel::begin();
  message("REV A", "DISCHARGE BEFORE INSERT");
  panel::display(true);
  changedAt = millis();
}

void loop() {
  delay(1);
  uint32_t now = millis();
  controls(now);
  readSerial();
  if (switching) return;
  if (range == Range::Drain) {
    const uint32_t elapsed = now-enteredAt;
    int left = elapsed >= dischargeMs ? 0 : (dischargeMs-elapsed+999)/1000;
    if (left != displayedSeconds) {
      displayedSeconds = left;
      char label[16];
      snprintf(label, sizeof label, "WAIT %d S", left);
      message(left ? label : "VERIFY 0 V", "TIMED ONLY - VERIFY 0 V");
      Serial.printf("Discharge: %d s left. Timer only, verify externally.\n", left);
    }
    return;
  }
  if (!counterReady || !meter::measuring(range)) return;
  if (zeroPending && millis()-zeroAt < 650) return;
  if (!counter::running) {
    if (!counter::start()) {
      counterReady = false;
      message("PCNT ERROR", "RESTART METER", screen::red);
    }
    return;
  }
  double t;
  if (counter::poll(t)) report(t);
}
