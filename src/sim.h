// Platform-free core shared by every scene. No Arduino headers here, so the scenes also build
// on a Mac (tools/host) for fast tuning.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <math.h>

// HOT: put a physics hot loop in internal RAM on the board, so the render core's flash-cache
// traffic can't evict it. Empty on the Mac.
#ifdef ARDUINO
#include "esp_attr.h"
#define HOT IRAM_ATTR __attribute__((flatten))
#else
#define HOT
#endif

#define SIM_H 124                  // rows 0..123 are the sim, 124..127 the gauge strip

// ---- small helpers ----------------------------------------------------------------------------
static inline float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
static inline float easeTo(float v, float target, float rate) { return v + (target - v) * rate; }
static inline uint32_t xorshift(uint32_t& s) { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
static inline float frand(uint32_t& s) { return (xorshift(s) >> 8) * (1.f / 16777216.f); }   // [0,1)
static inline float frands(uint32_t& s) { return frand(s) * 2.f - 1.f; }                    // [-1,1)
static inline float wrapf(float v, float p) { if (v >= p) v -= p; else if (v < 0.f) v += p; return v; }
static inline float minImg(float d, float p) { if (d > p * 0.5f) return d - p; if (d < -p * 0.5f) return d + p; return d; }

// Supplied by the platform (main.cpp on the board, host.cpp on the Mac).
uint32_t simRandom();
uint32_t simMillis();

// Lookup tables (built once by simInit).
void simInit();
extern float expLut[513];
static inline float simExpNeg(float u) {
  if (u <= 0.f) return 1.f;
  if (u >= 16.f) return 0.f;
  float f = u * 32.f; int i = (int)f; float t = f - i;
  return expLut[i] + (expLut[i + 1] - expLut[i]) * t;
}                   // exp(-u), u >= 0, LUT + lerp
extern float gaussLut[2048];
static inline float simGauss(uint32_t& rng) { return gaussLut[xorshift(rng) & 2047]; }              // standard normal deviate from a 2048-entry table

// ---- controls (written by input on core 1, read by scenes on core 0) --------------------------
struct Controls {
  volatile float tiltX;            // tilt from the resting angle, in g
  volatile float heat;             // shake heat burst (0..5), decays over ~3 s
  volatile bool autopilot, paused, resetReq;
  volatile int forcePhase;         // -1 = none (serial "phase N")
  volatile int sceneReq;           // -1 none, -2 next scene, else switch to that scene
  volatile bool zoomReq;           // serial "zoom"
};
extern Controls ctl;

// Tilt mapped to -1..1 with a small dead zone (about 30 degrees = full scale).
static inline float tiltDrive() {
  float t = ctl.tiltX;
  if (fabsf(t) < 0.06f) return 0.f;
  t -= t > 0 ? 0.06f : -0.06f;
  return clampf(t / 0.44f, -1.f, 1.f);
}

// ---- events (physics -> render), single producer / single consumer -----------------------------
struct Event { uint8_t type; int8_t dir; float x, y; };
#define EVQ 64
extern Event evq[EVQ];
extern volatile uint32_t evHead, evTail;
static inline void pushEvent(uint8_t t, int8_t d, float x, float y) {
  uint32_t h = evHead;
  if (h - evTail >= EVQ) return;
  evq[h % EVQ] = {t, d, x, y};
  __sync_synchronize();
  evHead = h + 1;
}
static inline bool popEvent(Event& e) {
  if (evTail == evHead) return false;
  e = evq[evTail % EVQ];
  __sync_synchronize();
  evTail = evTail + 1;
  return true;
}

// Big scratch memory for whichever field scene is active (only one scene runs at a time).
#define ARENA_SIZE (66 * 1024)
extern uint8_t simArena[ARENA_SIZE];
