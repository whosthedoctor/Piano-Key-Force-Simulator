// piano_force_tester.ino
// Piano key force tester firmware: presses a key at a set speed and logs
// force vs. position to microSD (and over USB serial).
//
// Hardware: ESP32-S3-DevKitC-1 N8R8, Adafruit TMC2209 #6121, NEMA17 on GT2 belt,
// ADS1220 + 1 kg load cell, DRV5056A3 Hall sensor, Adafruit microSD #254.
//
// Libraries (Arduino Library Manager): TMCStepper, FastAccelStepper.
// Board: "ESP32S3 Dev Module", PSRAM: "OPI PSRAM", USB CDC On Boot: "Enabled".
//
// Position convention: 0 = top of the key (found by touch-off), positive = down
// into the key, in mm. Force in grams, positive = probe pushing on the key.
//
// Serial commands (115200, newline):
//   help                        list commands
//   status                      show state and live readings
//   tare                        zero the load cell (probe must be touching nothing)
//   cal <grams>                 calibrate: press the probe on a kitchen scale until it
//                               reads <grams>, then send this. Saved to flash.
//   home                        tare, then lower slowly until the probe touches the key
//   jog <mm>                    relative move (positive = down), force limit active
//   goto <mm>                   absolute move
//   press <depth> <speed> [n]   press to <depth> mm at <speed> mm/s, n times, log each
//   profile <depth> <s1,s2,..>  one press at each speed
//   dump                        print the last press as CSV over serial
//   current <mA>                set motor RMS current
//   on / off                    enable / free the motor
// Any key sent during a move aborts it.

#include <SPI.h>
#include <SD.h>
#include <Preferences.h>
#include <TMCStepper.h>
#include <FastAccelStepper.h>
#include "config.h"
#include "ads1220.h"

// ---------------- Globals ----------------
TMC2209Stepper driver(&Serial1, R_SENSE, TMC_ADDRESS);
FastAccelStepperEngine engine;
FastAccelStepper *stepper = nullptr;
ADS1220 ads(SPI, PIN_ADS_CS, PIN_ADS_DRDY);
Preferences prefs;

struct Sample {
  uint32_t t_us;     // since start of press
  float pos_mm;      // probe position, 0 = key top
  float force_g;     // load cell
  uint16_t hall_mv;  // Hall sensor output
  uint8_t phase;     // 1 = down, 2 = hold, 3 = up
  uint8_t pad;
};

Sample *samples = nullptr;
uint32_t maxSamples = 0;
uint32_t nSamples = 0;

float tareRaw = 0;
bool tared = false;
float gPerCount = DEFAULT_G_PER_COUNT;
bool homed = false;
bool motorOk = false;
bool sdOk = false;
float lastForce = 0;
int32_t lastRaw = 0;
int motorMa = MOTOR_RMS_MA;

float lastDepth = 0, lastSpeed = 0;

enum RunResult { RUN_OK, RUN_ABORT, RUN_OVERLOAD, RUN_ADC_FAIL };

// ---------------- Helpers ----------------
inline int32_t mmToSteps(float mm) { return (int32_t)lroundf(mm * STEPS_PER_MM); }
inline float stepsToMm(int32_t s) { return s / STEPS_PER_MM; }
inline float rawToGrams(int32_t raw) { return (raw - tareRaw) * gPerCount; }
float positionMm() { return stepsToMm(stepper->getCurrentPosition()); }

void setSpeedMm(float mmPerS) {
  mmPerS = constrain(mmPerS, 0.05f, MAX_SPEED_MM_S);
  stepper->setSpeedInHz((uint32_t)(mmPerS * STEPS_PER_MM));
}

void emergencyStop(const char *why) {
  stepper->forceStop();
  while (stepper->isRunning()) delay(1);
  homed = false;   // position can no longer be trusted
  Serial.printf("FAULT: %s. Motor stopped. Run 'home' again.\n", why);
}

// True if the user typed something (other than line endings) to abort.
bool abortRequested() {
  while (Serial.available()) {
    int c = Serial.peek();
    if (c == '\r' || c == '\n') { Serial.read(); continue; }
    while (Serial.available()) Serial.read();
    return true;
  }
  return false;
}

// Called continuously while the motor moves. Reads the ADC when a new
// conversion is ready, enforces the force limit, and logs if asked.
RunResult service(uint8_t phase, bool log, uint32_t t0) {
  if (abortRequested()) {
    stepper->stopMove();
    while (stepper->isRunning()) delay(1);
    Serial.println("Aborted.");
    return RUN_ABORT;
  }
  if (ads.dataReady()) {
    lastRaw = ads.read();
    lastForce = rawToGrams(lastRaw);
    if (tared && fabsf(lastForce) > FORCE_LIMIT_G) {
      emergencyStop("force limit");
      return RUN_OVERLOAD;
    }
    if (log && nSamples < maxSamples) {
      Sample &s = samples[nSamples++];
      s.t_us = micros() - t0;
      s.pos_mm = positionMm();
      s.force_g = lastForce;
      s.hall_mv = analogReadMilliVolts(PIN_HALL);
      s.phase = phase;
    }
  }
  return RUN_OK;
}

RunResult moveToMm(float mm, float speed, uint8_t phase = 0, bool log = false, uint32_t t0 = 0) {
  setSpeedMm(speed);
  stepper->moveTo(mmToSteps(mm));
  while (stepper->isRunning()) {
    RunResult r = service(phase, log, t0);
    if (r != RUN_OK) return r;
  }
  return RUN_OK;
}

RunResult holdMs(uint32_t ms, uint8_t phase, bool log, uint32_t t0) {
  uint32_t start = millis();
  while (millis() - start < ms) {
    RunResult r = service(phase, log, t0);
    if (r != RUN_OK) return r;
  }
  return RUN_OK;
}

bool requireMotor() {
  if (!motorOk) { Serial.println("Motor driver not responding over UART; motion disabled."); return false; }
  return true;
}
bool requireHome() {
  if (!homed) { Serial.println("Not homed. Run 'home' first."); return false; }
  return true;
}

// ---------------- Setup pieces ----------------
bool setupDriver() {
  Serial1.begin(TMC_BAUD, SERIAL_8N1, PIN_TMC_RX, PIN_TMC_TX);
  driver.begin();
  driver.pdn_disable(true);       // UART on the PDN pin
  driver.I_scale_analog(false);   // current set over UART, board pot ignored
  driver.mstep_reg_select(true);  // microsteps from UART, not MS1/MS2
  driver.toff(4);
  driver.blank_time(24);
  driver.rms_current(motorMa);
  driver.microsteps(MICROSTEPS);
  driver.en_spreadCycle(false);   // StealthChop, quiet
  driver.pwm_autoscale(true);

  uint8_t conn = driver.test_connection();   // 0 = OK
  uint16_t ms = driver.microsteps();
  Serial.printf("TMC2209: connection %s, microsteps %u, current %u mA\n",
                conn == 0 ? "OK" : "FAILED", ms, driver.rms_current());
  return conn == 0 && ms == MICROSTEPS;
}

void setupStepper() {
  engine.init();
  stepper = engine.stepperConnectToPin(PIN_STEP);
  if (!stepper) { Serial.println("FastAccelStepper: could not attach to STEP pin"); return; }
  stepper->setDirectionPin(PIN_DIR, DIR_DOWN_IS_HIGH);
  stepper->setEnablePin(PIN_EN, true);   // LOW enables
  stepper->setAutoEnable(false);
  stepper->disableOutputs();
  stepper->setAcceleration((int32_t)(ACCEL_MM_S2 * STEPS_PER_MM));
  stepper->setCurrentPosition(0);
}

void setupBuffer() {
  if (psramFound()) {
    maxSamples = MAX_SAMPLES_PSRAM;
    samples = (Sample *)ps_malloc(sizeof(Sample) * maxSamples);
  }
  if (!samples) {
    maxSamples = MAX_SAMPLES_HEAP;
    samples = (Sample *)malloc(sizeof(Sample) * maxSamples);
  }
  if (!samples) maxSamples = 0;
  Serial.printf("Sample buffer: %u samples (%s)\n", maxSamples, psramFound() ? "PSRAM" : "heap");
}

void setupSD() {
  pinMode(PIN_SD_CD, INPUT_PULLUP);
  sdOk = SD.begin(PIN_SD_CS, SPI, 20000000);
  Serial.printf("microSD: %s\n", sdOk ? "OK" : "not found (logging over serial only)");
}

// ---------------- Commands ----------------
void cmdTare() {
  float avg;
  if (!ads.average(200, avg)) { Serial.println("ADS1220 timeout"); return; }
  tareRaw = avg;
  tared = true;
  Serial.printf("Tared at %.0f counts\n", tareRaw);
}

void cmdCal(float grams) {
  if (!tared) { Serial.println("Tare first (probe touching nothing)."); return; }
  float avg;
  if (!ads.average(500, avg)) { Serial.println("ADS1220 timeout"); return; }
  float delta = avg - tareRaw;
  if (fabsf(delta) < 100) { Serial.println("Signal too small; is the probe pressing on the scale?"); return; }
  gPerCount = grams / delta;
  prefs.putFloat("gpc", gPerCount);
  Serial.printf("Calibrated: %.7f g/count (saved)\n", gPerCount);
}

void cmdHome() {
  if (!requireMotor()) return;
  Serial.println("Homing: taring with probe in the air, then lowering to the key...");
  cmdTare();
  if (!tared) return;
  stepper->enableOutputs();
  stepper->setCurrentPosition(0);
  setSpeedMm(TOUCH_SPEED_MM_S);
  stepper->runForward();   // forward = down

  // Short moving average so ADC noise does not trigger contact.
  float window[8] = {0};
  int wi = 0, filled = 0;
  while (true) {
    if (abortRequested()) {
      stepper->forceStop();
      Serial.println("Homing aborted.");
      return;
    }
    if (positionMm() > MAX_TRAVEL_MM) {
      stepper->forceStop();
      Serial.println("No key found within travel limit.");
      return;
    }
    if (ads.dataReady()) {
      lastRaw = ads.read();
      lastForce = rawToGrams(lastRaw);
      window[wi] = lastForce; wi = (wi + 1) % 8; if (filled < 8) filled++;
      float avg = 0; for (int i = 0; i < filled; i++) avg += window[i]; avg /= filled;
      if (filled == 8 && avg > TOUCH_THRESHOLD_G) break;
      if (lastForce > FORCE_LIMIT_G) { emergencyStop("force limit during homing"); return; }
    }
  }
  stepper->forceStop();
  while (stepper->isRunning()) delay(1);
  stepper->setCurrentPosition(0);   // key top
  homed = true;
  Serial.println("Key top found, position set to 0.");
  moveToMm(-BACKOFF_MM, 5.0f);
  Serial.printf("Parked %.1f mm above the key.\n", BACKOFF_MM);
}

// Approach far enough above the key that the motor is at full speed
// before the probe reaches the key top.
float approachMm(float speed) {
  float accelDist = speed * speed / (2.0f * ACCEL_MM_S2);
  return constrain(accelDist + 1.0f, BACKOFF_MM, 30.0f);
}

bool writeCsv(float depth, float speed) {
  if (!sdOk) return false;
  char name[24];
  int i = 1;
  for (; i < 10000; i++) {
    snprintf(name, sizeof(name), "/press_%04d.csv", i);
    if (!SD.exists(name)) break;
  }
  File f = SD.open(name, FILE_WRITE);
  if (!f) { Serial.println("SD: could not open file"); return false; }
  f.printf("# depth_mm=%.3f speed_mm_s=%.3f g_per_count=%.7f steps_per_mm=%.2f samples=%u\n",
           depth, speed, gPerCount, (float)STEPS_PER_MM, nSamples);
  f.println("t_ms,pos_mm,force_g,hall_mv,phase");
  for (uint32_t k = 0; k < nSamples; k++) {
    const Sample &s = samples[k];
    f.printf("%.3f,%.4f,%.2f,%u,%u\n", s.t_us / 1000.0f, s.pos_mm, s.force_g, s.hall_mv, s.phase);
  }
  f.close();
  Serial.printf("Saved %s (%u samples)\n", name, nSamples);
  return true;
}

void summarize() {
  float peakDown = -1e9, peakUp = -1e9;
  for (uint32_t k = 0; k < nSamples; k++) {
    if (samples[k].phase == 1 && samples[k].force_g > peakDown) peakDown = samples[k].force_g;
    if (samples[k].phase == 3 && samples[k].force_g > peakUp) peakUp = samples[k].force_g;
  }
  Serial.printf("Peak force: down %.1f g, up %.1f g\n", peakDown, peakUp);
  if (nSamples >= maxSamples) Serial.println("Warning: sample buffer full, press was cut short.");
}

bool doPress(float depth, float speed) {
  if (!requireMotor() || !requireHome()) return false;
  if (depth <= 0 || depth > 25) { Serial.println("Depth must be 0-25 mm."); return false; }
  if (speed <= 0 || speed > MAX_SPEED_MM_S) { Serial.printf("Speed must be 0-%.0f mm/s.\n", MAX_SPEED_MM_S); return false; }

  stepper->enableOutputs();
  float start = -approachMm(speed);
  if (moveToMm(start, 10.0f) != RUN_OK) return false;

  nSamples = 0;
  uint32_t t0 = micros();
  if (moveToMm(depth, speed, 1, true, t0) != RUN_OK) return false;   // down
  if (holdMs(200, 2, true, t0) != RUN_OK) return false;              // hold at bottom
  if (moveToMm(start, speed, 3, true, t0) != RUN_OK) return false;   // up
  moveToMm(-BACKOFF_MM, 10.0f);

  lastDepth = depth; lastSpeed = speed;
  summarize();
  writeCsv(depth, speed);
  return true;
}

void cmdDump() {
  Serial.printf("# depth_mm=%.3f speed_mm_s=%.3f samples=%lu\n", lastDepth, lastSpeed, (unsigned long)nSamples);
  Serial.println("t_ms,pos_mm,force_g,hall_mv,phase");
  for (uint32_t k = 0; k < nSamples; k++) {
    const Sample &s = samples[k];
    Serial.printf("%.3f,%.4f,%.2f,%u,%u\n", s.t_us / 1000.0f, s.pos_mm, s.force_g, s.hall_mv, s.phase);
  }
  Serial.println("# end");
}

void cmdStatus() {
  int32_t raw;
  if (ads.readBlocking(raw)) { lastRaw = raw; lastForce = rawToGrams(raw); }
  Serial.printf("motor %s, homed %s, pos %.3f mm\n", motorOk ? "OK" : "NO UART",
                homed ? "yes" : "no", positionMm());
  Serial.printf("force %.2f g (raw %ld, tared %s, %.7f g/count)\n", lastForce, (long)lastRaw,
                tared ? "yes" : "no", gPerCount);
  Serial.printf("hall %ld mV, SD %s, card detect pin %s\n", (long)analogReadMilliVolts(PIN_HALL),
                sdOk ? "OK" : "none", digitalRead(PIN_SD_CD) ? "HIGH" : "LOW");
}

void cmdHelp() {
  Serial.println("Commands: help, status, tare, cal <g>, home, jog <mm>, goto <mm>,");
  Serial.println("  press <depth_mm> <speed_mm_s> [reps], profile <depth_mm> <s1,s2,...>,");
  Serial.println("  dump, current <mA>, on, off. Any key aborts a move.");
}

void handleLine(String line) {
  line.trim();
  if (line.length() == 0) return;
  int sp = line.indexOf(' ');
  String cmd = sp < 0 ? line : line.substring(0, sp);
  String args = sp < 0 ? "" : line.substring(sp + 1);
  args.trim();
  cmd.toLowerCase();

  if (cmd == "help") cmdHelp();
  else if (cmd == "status") cmdStatus();
  else if (cmd == "tare") cmdTare();
  else if (cmd == "cal") cmdCal(args.toFloat());
  else if (cmd == "home") cmdHome();
  else if (cmd == "jog" || cmd == "goto") {
    if (!requireMotor()) return;
    float v = args.toFloat();
    float target = cmd == "jog" ? positionMm() + v : v;
    if (!homed && target > positionMm() + 5) { Serial.println("Not homed: jog down limited to 5 mm."); return; }
    stepper->enableOutputs();
    if (moveToMm(target, 5.0f) == RUN_OK) Serial.printf("At %.3f mm\n", positionMm());
  }
  else if (cmd == "press") {
    float depth = 0, speed = 0; int reps = 1;
    sscanf(args.c_str(), "%f %f %d", &depth, &speed, &reps);
    for (int r = 0; r < max(reps, 1); r++) {
      Serial.printf("Press %d/%d: %.2f mm at %.2f mm/s\n", r + 1, max(reps, 1), depth, speed);
      if (!doPress(depth, speed)) break;
    }
  }
  else if (cmd == "profile") {
    int sp2 = args.indexOf(' ');
    if (sp2 < 0) { Serial.println("Usage: profile <depth_mm> <s1,s2,...>"); return; }
    float depth = args.substring(0, sp2).toFloat();
    String list = args.substring(sp2 + 1);
    while (list.length() > 0) {
      int c = list.indexOf(',');
      float speed = (c < 0 ? list : list.substring(0, c)).toFloat();
      list = c < 0 ? "" : list.substring(c + 1);
      Serial.printf("Profile: %.2f mm at %.2f mm/s\n", depth, speed);
      if (!doPress(depth, speed)) break;
    }
  }
  else if (cmd == "dump") cmdDump();
  else if (cmd == "current") {
    int ma = args.toInt();
    if (ma < 100 || ma > 1000) { Serial.println("Current must be 100-1000 mA."); return; }
    motorMa = ma;
    driver.rms_current(motorMa);
    Serial.printf("Motor current %u mA\n", driver.rms_current());
  }
  else if (cmd == "on") { stepper->enableOutputs(); Serial.println("Motor on"); }
  else if (cmd == "off") { stepper->disableOutputs(); homed = false; Serial.println("Motor off (position lost)"); }
  else Serial.println("Unknown command. Type 'help'.");
}

// ---------------- Arduino ----------------
void setup() {
  // Driver EN has a pull-down on the board; hold it off until it is configured.
  pinMode(PIN_EN, OUTPUT);
  digitalWrite(PIN_EN, HIGH);
  pinMode(PIN_SD_CS, OUTPUT);
  digitalWrite(PIN_SD_CS, HIGH);
  pinMode(PIN_ADS_CS, OUTPUT);
  digitalWrite(PIN_ADS_CS, HIGH);

  Serial.begin(115200);
  uint32_t t = millis();
  while (!Serial && millis() - t < 3000) delay(10);
  Serial.println("\nPiano key force tester");

  analogReadResolution(12);
  analogSetPinAttenuation(PIN_HALL, ADC_11db);

  SPI.begin(PIN_SPI_SCK, PIN_SPI_MISO, PIN_SPI_MOSI, -1);
  bool adsOk = ads.begin();
  Serial.printf("ADS1220: %s\n", adsOk ? "OK" : "register readback FAILED");

  prefs.begin("tester", false);
  gPerCount = prefs.getFloat("gpc", DEFAULT_G_PER_COUNT);

  setupSD();
  setupBuffer();
  setupStepper();
  motorOk = stepper && setupDriver();
  if (motorOk) stepper->enableOutputs();

  cmdHelp();
}

void loop() {
  static String line;
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n' || c == '\r') {
      if (line.length()) { handleLine(line); line = ""; }
    } else {
      line += c;
    }
  }
}
