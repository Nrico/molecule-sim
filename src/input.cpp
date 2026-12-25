// Buttons (IO0 tap = autopilot, IO0 hold = next scene, IO47 reset, IO48 pause) and the QMI8658 IMU.
#include "input.h"
#include "board_config.h"
#include <Arduino.h>
#include <Wire.h>

// ---- buttons (active low, 18 ms debounce) ---------------------------------------------------
// IO47 and IO48 act on press. IO0 acts on release when tapped (autopilot) and at 600 ms when
// held (next scene).
struct Button { uint8_t pin; bool raw, down, held; uint32_t changed, at; };
static Button btn[3] = {{BTN_LEFT, 0, 0, 0, 0, 0}, {BTN_MIDDLE, 0, 0, 0, 0, 0}, {BTN_RIGHT, 0, 0, 0, 0, 0}};   // IO0, IO47, IO48

static void onPress(int i) {
  if (i == 1) ctl.resetReq = true;
  else if (i == 2) ctl.paused = !ctl.paused;
}

// ---- IMU ---------------------------------------------------------------------------------
// I2C SDA=12, SCL=11; QMI8658 at 0x6A/0x6B (WHO_AM_I = 0x05). Accel +-16 g, 2048 LSB/g.
static uint8_t imu = 0;
static bool imuRd(uint8_t r, uint8_t* b, size_t n) {
  Wire.beginTransmission(imu); Wire.write(r);
  if (Wire.endTransmission(false)) return false;
  if (Wire.requestFrom(imu, (uint8_t)n) != n) return false;
  for (size_t i = 0; i < n; i++) b[i] = Wire.read();
  return true;
}
static bool imuWr(uint8_t r, uint8_t v) { Wire.beginTransmission(imu); Wire.write(r); Wire.write(v); return Wire.endTransmission() == 0; }

uint8_t inputImuAddr() { return imu; }

void inputInit() {
  for (auto& b : btn) pinMode(b.pin, INPUT_PULLUP);
  Wire.begin(12, 11, 400000); Wire.setTimeOut(10);
  uint8_t id = 0;
  for (uint8_t a : {uint8_t(0x6a), uint8_t(0x6b)}) { imu = a; if (imuRd(0, &id, 1) && id == 5) break; imu = 0; }
  if (!imu) return;
  imuWr(0x60, 255); delay(100);                       // soft reset
  // CTRL1 auto-increment, disable, accel 16 g / ODR, gyro, LPF, enable accel+gyro
  if (!(imuWr(2, 0x40) && imuWr(8, 0) && imuWr(3, 0x34) && imuWr(4, 0x74) && imuWr(6, 0x55) && imuWr(8, 3))) imu = 0;
}

// Tilt direction: +1 means tipping the board so its right edge goes down makes E positive
// (positive ions slide right).
#define TILT_SIGN (1.f)
static float rawTilt = 0.f, restTilt = 0.f;
static bool restValid = false, wasAuto = true;

void inputPoll(float dt) {
  uint32_t now = millis();
  for (int i = 0; i < 3; i++) {
    Button& b = btn[i];
    bool d = digitalRead(b.pin) == LOW;
    if (d != b.raw) { b.raw = d; b.changed = now; }
    if (d != b.down && now - b.changed >= 18) {
      b.down = d;
      if (d) { b.at = now; b.held = false; onPress(i); }
      else if (i == 0 && !b.held) ctl.autopilot = !ctl.autopilot;
    }
    if (i == 0 && b.down && !b.held && now - b.at > 600) { b.held = true; ctl.sceneReq = -2; }
  }

  // Shake heat decays to ~5% over 3 s.
  ctl.heat = ctl.heat * expf(-dt / 1.0f);
  uint8_t r[6];
  if (!imu || !imuRd(0x35, r, 6)) return;
  float v[3];
  for (int i = 0; i < 3; i++) v[i] = (int16_t)(r[2 * i] | (uint16_t(r[2 * i + 1]) << 8)) / 2048.f;
  float m = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
  float spike = fabsf(m - 1.f);
  if (spike > 0.45f) ctl.heat = fminf(5.f, ctl.heat + (spike - 0.45f) * 2.5f);
  // Tilt is measured from the board's resting angle, so a board propped up on its cable
  // doesn't read as a permanent voltage. With the autopilot on, the rest angle slowly follows
  // the board (~6 s), so only deliberate tilts bias it. In manual mode the rest angle is
  // frozen at the moment IO0 switched the autopilot off.
  float raw = TILT_SIGN * v[0];
  if (!restValid) { rawTilt = restTilt = raw; restValid = true; }
  rawTilt += (raw - rawTilt) * 0.15f;
  if (ctl.autopilot) restTilt += (rawTilt - restTilt) * fminf(1.f, dt / 6.f);
  else if (wasAuto) restTilt = rawTilt;
  wasAuto = ctl.autopilot;
  ctl.tiltX = rawTilt - restTilt;
}
