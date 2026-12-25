// Scene: electrical waves in excitable tissue (Barkley model, like heart muscle). A cell fires
// when a neighbour fires, then needs time to recover. A pacemaker on the left sends neat waves
// across; breaking one wave leaves a free end that curls into a spiral, which takes over
// (re-entry, like an arrhythmia). A shock fires every cell at once, they all go refractory
// together, and the spirals die. Shaking the board hard is a shock; tilt changes excitability.
#include "../scene.h"
#include "fieldview.h"
#include <stdio.h>

using namespace field;
namespace {
#ifndef WV_ITER
#define WV_ITER 10
#endif
const float WA = 0.8f, WB = 0.02f, WEPS = 0.03f, WDT = 0.015f, WD = 1.0f;
const float PACE_EVERY = 1.6f;
enum { PH_PACE, PH_BREAK, PH_SPIRAL, PH_SHOCK };
enum { EV_PACE = 1, EV_BREAK, EV_SHOCK };

float* U = (float*)simArena;
float* Vv = U + GN;
float* U2 = Vv + GN;
Wrap wr;
uint8_t phase = PH_PACE; float phaseT = 0.f, paceT = 0.f, tilt = 0.f, excited = 0.f;
bool broke = false; float shockCool = 0.f;
uint32_t rng = 7;

struct View { uint8_t g[GN]; float tilt, excited; uint8_t phase; };

void enter(uint8_t p) { phase = p; phaseT = 0.f; broke = false; }

void stimulate(int x0, int x1, int y0, int y1) {
  for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) { int i = y * GW + x; if (Vv[i] < 0.3f) U[i] = 1.f; }
}

void shock() {
  for (int i = 0; i < GN; i++) U[i] = fmaxf(U[i], 0.9f);
  pushEvent(EV_SHOCK, 0, 64, 62); shockCool = 3.f;
}

void reset() {
  static_assert(3 * GN * sizeof(float) <= ARENA_SIZE, "arena too small");
  rng ^= simRandom() | 1;
  wr.initWalls();
  for (int i = 0; i < GN; i++) { U[i] = 0.f; Vv[i] = 0.f; }
  paceT = 0.f; enter(PH_PACE);
}

void autopilot(float dt) {
  if (ctl.forcePhase >= 0) { enter((uint8_t)(ctl.forcePhase % 4)); ctl.forcePhase = -1; if (phase == PH_SHOCK) shock(); }
  phaseT += dt; paceT += dt;
  if (shockCool > 0.f) shockCool -= dt;
  bool pacing = phase == PH_PACE || !ctl.autopilot;
  if (ctl.autopilot) {
    switch (phase) {
      case PH_PACE:   if (phaseT > 9.f) enter(PH_BREAK); break;
      case PH_BREAK:  if (broke) { enter(PH_SPIRAL); broke = true; } else if (phaseT > 9.f) enter(PH_PACE); break;
      case PH_SPIRAL: if (phaseT > 18.f) { enter(PH_SHOCK); shock(); } break;
      default:        if (phaseT > 4.f) { enter(PH_PACE); paceT = PACE_EVERY; } break;
    }
  }
  if (pacing && paceT >= PACE_EVERY) {
    paceT = 0.f; stimulate(0, 3, 0, GH); pushEvent(EV_PACE, 0, 3, 62);
  }
  // Break: when the latest wave is halfway across, wipe the top half back to rest. The cut
  // end of the wave has nowhere to go but around - it curls into a spiral pair.
  // One lone wave first (the field clears for 3 s), then cut it once its front reaches the middle.
  if (phase == PH_BREAK && !broke && phaseT > 3.f && phaseT - dt <= 3.f) { stimulate(0, 3, 0, GH); pushEvent(EV_PACE, 0, 3, 62); }
  if (phase == PH_BREAK && !broke && phaseT > 3.2f && U[(GH * 3 / 4) * GW + GW / 2] > 0.5f) {
    for (int y = 0; y < GH / 2; y++) for (int x = 0; x < GW; x++) { U[y * GW + x] = 0.f; Vv[y * GW + x] = 0.f; }
    broke = true; pushEvent(EV_BREAK, 0, 64, 31);
  }
  if (ctl.heat > 2.2f && shockCool <= 0.f) { shock(); if (ctl.autopilot) enter(PH_SHOCK); }
  tilt = easeTo(tilt, tiltDrive(), fminf(1.f, 1.3f * dt));
}

HOT void step(float dt) {
  autopilot(dt);
  float b = WB + tilt * 0.03f, ia = 1.f / WA, ke = WDT / WEPS, kd = WDT * WD;
  float* u = U; float* u2 = U2;
  for (int it = 0; it < WV_ITER; it++) {
    for (int y = 0; y < GH; y++) {
      int row = y * GW, up = wr.ym[y], dn = wr.yp[y];
      for (int x = 0; x < GW; x++) {
        int i = row + x;
        float uu = u[i], vv = Vv[i];
        float lap = u[row + wr.xm[x]] + u[row + wr.xp[x]] + u[up + x] + u[dn + x] - 4.f * uu;
        float th = (vv + b) * ia;
        float n = uu + ke * uu * (1.f - uu) * (uu - th) + kd * lap;
        u2[i] = n < 0.f ? 0.f : n;
        Vv[i] = vv + WDT * (uu - vv);
      }
    }
    float* t = u; u = u2; u2 = t;
  }
  if (u != U) memcpy(U, u, GN * sizeof(float));
  float s = 0.f; for (int i = 0; i < GN; i += 5) s += U[i] > 0.5f;
  excited = s / (GN / 5);
}

void publish(void* vp) {
  View& W = *(View*)vp;
  // One byte for two variables: excited cells map to the top of the ramp, recovering
  // (refractory) cells to the lower half, resting tissue to zero.
  for (int i = 0; i < GN; i++) {
    float u = U[i], v = Vv[i];
    float t = u > 0.3f ? 128.f + u * 127.f : v * 160.f;
    W.g[i] = t > 255.f ? 255 : (uint8_t)t;
  }
  W.tilt = tilt; W.excited = excited; W.phase = phase;
}

// ---- drawing ---------------------------------------------------------------------------------------
uint16_t lut[256];
int flashF = 99, breakF = 99;
uint32_t vframe = 0;
float focX = 64, focY = 62;

void enterV() {
  const C3 stops[] = {{8, 12, 36}, {60, 20, 70}, {120, 30, 80}, {150, 40, 70},          // rest -> refractory
                      {255, 120, 40}, {255, 200, 80}, {255, 245, 200}, {255, 255, 255}}; // firing
  buildRamp(lut, stops, 8);
  flashF = breakF = 99;
}

void draw(const ViewHeader& h, const void* view, bool adv) {
  const View& W = *(const View*)view;
  if (adv) {
    vframe++;
    Event e;
    while (popEvent(e)) {
      if (e.type == EV_PACE) ledFlash({255, 160, 60}, 3);
      else if (e.type == EV_BREAK) { breakF = 0; for (int k = 0; k < 10; k++) sparkSpawn(k * 12.8f, 62, 0, -0.6f, VIOLET, 0.8f); }
      else if (e.type == EV_SHOCK) { flashF = 0; ledFlash(WHITE, 8); }
    }
    if (W.phase == 2 && !camZoomRecent() && (vframe % 400) == 200) { focX = 64; focY = 60; camZoomNow(); }
    if (flashF < 99) flashF++;
    if (breakF < 99) breakF++;
    sparksAdvance();
    camDirect(focX, focY, false, 2.0f);
  }
  drawGrid(W.g, lut);
  if (W.phase == 0 || W.phase == 1) {          // pacemaker strip pulses on the left edge
    float a = 0.4f + 0.3f * sinf(vframe * 0.2f);
    float sx = camXw(2.f);
    for (int y = 0; y < SIM_H; y += 3) blendPx((int)sx, y, AMBER, a);
  }
  if (breakF < 20) for (int x = 0; x < 128; x += 2) blendPx(x, (int)camYw(62.f), VIOLET, 1.f - breakF / 20.f);
  sparksDraw(true, true);
  if (flashF < 10) { float a = 1.f - flashF / 10.f; for (int y = 0; y < SIM_H; y++) for (int x = 0; x < 128; x++) blendPx(x, y, WHITE, a * 0.8f); }
  float q = 1.f - clampf(W.excited * 4.f, 0.f, 1.f);
  gfxGauges(clampf(W.excited * 3.f, 0.f, 1.f), clampf(0.5f + W.tilt * 0.5f, 0.f, 1.f), W.tilt, h.paused, h.autopilot);
  ledSet(W.phase == 2 ? lerpC(CORAL, RED, 0.5f + 0.5f * sinf(vframe * 0.3f)) : stateColour(q));
}

const char* const PH[] = {"pace", "break", "spiral", "shock"};
int debug(const void* view, char* b, int n) {
  const View& W = *(const View*)view;
  return snprintf(b, n, "phase=%s excited=%.3f iter=%d tilt=%+.2f", PH[W.phase % 4], W.excited, WV_ITER, W.tilt);
}
}  // namespace

extern const Scene sceneWaves = {"waves", 50.f, reset, step, publish, sizeof(View), enterV, draw, debug, 160};
