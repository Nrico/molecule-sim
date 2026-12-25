// Scene: a Brownian ratchet walker (the kinesin idea in its simplest form). Five walkers sit on
// sawtooth tracks that switch on and off; each switch-on stands for spending one ATP. Flashing
// turns random jiggling into steady forward motion; stop flashing and they only wander. A load
// (tilt, or the autopilot) pushes back until the walkers stall.
#include "../scene.h"
#include "../gfx.h"
#include <stdio.h>

namespace {
const int NW = 5;
const float L = 16.f;                       // tooth period (8 teeth across the periodic 128 px)
const float A = 0.2f;                       // steep side = first 20% of each tooth -> net +x
const float LANE_Y[NW] = {16.f, 38.f, 60.f, 82.f, 104.f};
const float DT = 0.2f; const int SUB = 8;
enum { PH_PUMP, PH_STOP, PH_LOCK, PH_LOAD };
enum { EV_ATP = 1, EV_STEP_F, EV_STEP_B };

float wx[NW], wy[NW], unwrapped[NW];
int wellOf[NW];
float kT = 1.f, U0 = 16.f, load = 0.f, autoLoad = 0.f;
bool on = true; float tSwitch = 0.f, onTime = 0.23f, offTime = 0.3f;   // off: spread ~0.4 tooth; on: slide to the well
uint8_t phase = PH_PUMP; float phaseT = 0.f;
uint32_t atp = 0, rng = 5;
float speed = 0.f;                          // mean forward speed, px/s (smoothed)

struct View {
  float wx[NW], wy[NW], vel[NW];
  float kT, U0, load, speed;
  uint8_t on, phase;
  uint32_t atp;
};
float velS[NW];

void enter(uint8_t p) { phase = p; phaseT = 0.f; }

void reset() {
  rng ^= simRandom() | 1;
  for (int i = 0; i < NW; i++) { wx[i] = frand(rng) * 128.f; wy[i] = LANE_Y[i]; unwrapped[i] = wx[i]; wellOf[i] = (int)floorf(wx[i] / L); velS[i] = 0; }
  kT = 1.f; U0 = 16.f; load = 0.f; autoLoad = 0.f; on = true; tSwitch = 0.f; atp = 0;
  enter(PH_PUMP);
}

// Sawtooth force: minimum at each multiple of L, steep rise over A*L, gentle fall back.
float sawForce(float x) {
  float u = x / L; u -= floorf(u);
  return u < A ? -U0 / (A * L) : U0 / ((1.f - A) * L);
}

void autopilot(float dt) {
  if (ctl.forcePhase >= 0) { enter((uint8_t)(ctl.forcePhase % 4)); ctl.forcePhase = -1; }
  bool flashing = true; float tU = 16.f, tLoad = 0.f;
  if (ctl.autopilot) {
    phaseT += dt;
    switch (phase) {
      case PH_PUMP: if (phaseT > 18.f) enter(PH_STOP); break;
      case PH_STOP: flashing = false; tU = 0.f; if (phaseT > 8.f) enter(PH_LOCK); break;          // no ATP: free wandering
      case PH_LOCK: flashing = false; tU = 16.f; if (phaseT > 6.f) enter(PH_LOAD); break;        // stuck in a well
      default: tLoad = fminf(0.3f, phaseT * 0.03f); if (phaseT > 14.f) enter(PH_PUMP); break;    // push back to stall (~0.25)
    }
  }
  float r = fminf(1.f, 1.3f * dt);
  autoLoad = easeTo(autoLoad, tLoad, r);
  load = autoLoad - tiltDrive() * 0.9f;       // tilt left/right helps or hinders
  kT = easeTo(kT, 1.f, r);
  if (flashing) {
    tSwitch += dt;
    if (on && tSwitch > onTime) { on = false; tSwitch = 0.f; }
    else if (!on && tSwitch > offTime) {
      on = true; tSwitch = 0.f; atp++;
      for (int i = 0; i < NW; i++) pushEvent(EV_ATP, 0, wx[i], wy[i]);
    }
    U0 = 16.f;
  } else { on = tU > 0.f; U0 = easeTo(U0, tU, r); }
}

HOT void step(float dt) {
  autopilot(dt);
  float T = kT + ctl.heat * 0.5f, sg = sqrtf(2.f * T * DT);
  for (int i = 0; i < NW; i++) {
    float x0 = unwrapped[i];
    for (int s = 0; s < SUB; s++) {
      float f = (on ? sawForce(wx[i]) : 0.f) - load;
      float d = f * DT + sg * simGauss(rng);
      wx[i] = wrapf(wx[i] + d, 128.f); unwrapped[i] += d;
      wy[i] += ((LANE_Y[i] - wy[i]) * 2.f) * DT + sg * 0.3f * simGauss(rng);
    }
    velS[i] = easeTo(velS[i], (unwrapped[i] - x0) / dt, 0.03f);
    int w = (int)floorf((unwrapped[i] + L * 0.5f) / L);
    if (w > wellOf[i]) pushEvent(EV_STEP_F, (int8_t)i, wrapf(w * L, 128.f), LANE_Y[i]);
    else if (w < wellOf[i]) pushEvent(EV_STEP_B, (int8_t)i, wrapf((w + 1) * L, 128.f), LANE_Y[i]);
    wellOf[i] = w;
  }
  float m = 0; for (int i = 0; i < NW; i++) m += velS[i];
  speed = m / NW;
}

void publish(void* v) {
  View& V = *(View*)v;
  memcpy(V.wx, wx, sizeof wx); memcpy(V.wy, wy, sizeof wy); memcpy(V.vel, velS, sizeof velS);
  V.kT = kT + ctl.heat * 0.5f; V.U0 = U0; V.load = load; V.speed = speed; V.on = on; V.phase = phase; V.atp = atp;
}

// ---- drawing ---------------------------------------------------------------------------------------
struct Mark { float x, y; int f; bool fwd; };
Mark marks[24];
float trX[NW][10], trY[NW][10]; int trN[NW];
int atpGlow = 0;
uint32_t vframe = 0;
void enterV() { for (auto& m : marks) m.f = 99; memset(trN, 0, sizeof trN); atpGlow = 0; }

void draw(const ViewHeader& h, const void* view, bool adv) {
  const View& V = *(const View*)view;
  if (adv) {
    vframe++;
    Event e;
    while (popEvent(e)) {
      if (e.type == EV_ATP) { sparkSpawn(e.x, e.y - 2.f, frands(vframe) * 0.5f, -1.2f, {255, 230, 80}, 0.8f); atpGlow = 6; }
      else {
        bool f = e.type == EV_STEP_F;
        for (auto& m : marks) if (m.f >= 60) { m = {e.x, e.y, 0, f}; break; }
        if (f) ledFlash(GREEN, 2);
      }
    }
    for (auto& m : marks) if (m.f < 99) m.f++;
    if (atpGlow) atpGlow--;
    for (int i = 0; i < NW; i++) {
      if (trN[i] && fabsf(V.wx[i] - trX[i][0]) > 64.f) trN[i] = 0;
      for (int j = 9; j > 0; j--) { trX[i][j] = trX[i][j - 1]; trY[i][j] = trY[i][j - 1]; }
      trX[i][0] = V.wx[i]; trY[i][0] = V.wy[i];
      if (trN[i] < 10) trN[i]++;
    }
    sparksAdvance();
    int lead = 0; for (int i = 1; i < NW; i++) if (V.vel[i] > V.vel[lead]) lead = i;
    camDirect(V.wx[lead], V.wy[lead], true, 2.4f);
  }
  const float Z = camZ;
  gfxBackground(V.kT / 3.f);
  // Tracks: bright sawtooth teeth while powered, a dim dotted rail while off.
  float tr = clampf(V.U0 / 16.f, 0.f, 1.f);
  C3 trackC = lerpC({50, 60, 80}, {80, 200, 230}, V.on ? tr : 0.f);
  if (atpGlow) trackC = lerpC(trackC, {255, 240, 160}, atpGlow / 8.f);
  for (int i = 0; i < NW; i++) {
    float base = LANE_Y[i] + 4.f;
    for (int t = 0; t < 8; t++) {
      float x0 = t * L, xp = x0 + A * L, x1 = x0 + L;
      float hgt = V.on ? 5.f * tr : 0.f;
      float ax = camXw(x0), px = camXw(xp), bx = camXw(x1 - 0.01f);
      if (px < ax || bx < px) continue;           // tooth straddles the wrap seam
      line(ax, camYw(base), px, camYw(base - hgt), trackC, 0.9f);
      line(px, camYw(base - hgt), bx, camYw(base), trackC, 0.9f);
    }
    if (!V.on) for (int k = 0; k < 128; k += 4) blendPx((int)camXw((float)k), (int)camYw(base), trackC, 0.6f);
  }
  // Footprints: green ticks for forward steps, red for backward, fading.
  for (auto& m : marks) if (m.f < 60) {
    float a = 1.f - m.f / 60.f;
    float mx = camXw(m.x), my = camYw(m.y + 4.f);
    line(mx, my - 3 * Z, mx, my + 1 * Z, m.fwd ? GREEN : RED, a);
  }
  // Walkers: fading trail, a body coloured by direction of travel, and cargo on a stalk.
  for (int i = 0; i < NW; i++) {
    for (int j = 0; j + 1 < trN[i]; j++) {
      float x0 = camXw(trX[i][j]), x1 = camXw(trX[i][j + 1]);
      if (fabsf(x0 - x1) > 30 * Z) break;
      line(x0, camYw(trY[i][j]), x1, camYw(trY[i][j + 1]), {200, 200, 220}, 0.35f * (1 - j / 9.f));
    }
    float q = clampf(V.vel[i] / 3.f, -1.f, 1.f);
    C3 body = q >= 0 ? lerpC(GREY, GREEN, q) : lerpC(GREY, RED, -q);
    float bx = camXw(V.wx[i]), by = camYw(V.wy[i]);
    float lean = clampf(-V.vel[i] * 0.8f, -4.f, 4.f);      // cargo trails behind when moving
    float cx = bx + lean * Z, cy = by - 7.f * Z;
    line(bx, by, cx, cy, {170, 170, 190}, 0.9f);
    disc(cx, cy, 3.f * Z, {120, 110, 170}); disc(cx - Z, cy - Z, 1.f * Z, {200, 190, 240});
    disc(bx, by, 2.2f * Z, mulC(body, 0.3f)); disc(bx, by, 1.7f * Z, body);
  }
  // Load: arrows pushing against the motion.
  if (fabsf(V.load) > 0.05f) {
    float a = clampf(fabsf(V.load), 0.f, 1.f), d = V.load > 0 ? -1.f : 1.f;
    for (int k = 0; k < 4; k++) {
      float yy = 8.f + k * 32.f, xx = d < 0 ? 120.f : 8.f;
      line(xx, yy, xx + d * 6.f, yy, RED, a); line(xx + d * 6.f, yy, xx + d * 3.f, yy - 2.f, RED, a); line(xx + d * 6.f, yy, xx + d * 3.f, yy + 2.f, RED, a);
    }
  }
  sparksDraw(true, true);
  gfxGauges(V.kT / 3.f, V.on ? V.U0 / 16.f : 0.f, clampf(-V.load, -1.f, 1.f), h.paused, h.autopilot);
  ledSet(lerpC(GREY, GREEN, clampf(V.speed / 2.f, 0.f, 1.f)));
}

const char* const PH[] = {"pump", "no-atp", "locked", "load"};
int debug(const void* view, char* b, int n) {
  const View& V = *(const View*)view;
  return snprintf(b, n, "phase=%s track=%s U0=%.1f load=%+.2f speed=%+.2fpx/s atp=%lu kT=%.2f",
                  PH[V.phase % 4], V.on ? "on" : "off", V.U0, V.load, V.speed, (unsigned long)V.atp, V.kT);
}
}  // namespace

extern const Scene sceneRatchet = {"ratchet", 50.f, reset, step, publish, sizeof(View), enterV, draw, debug};
