// Scene: an ion channel and the resting voltage. A membrane wall (x 60..68) has one K+-selective
// pore with a voltage-gated gate. K+ leaks out of the cell (left) down its concentration
// gradient; every K+ that leaves makes the inside more negative, and that voltage pulls K+ back
// until the flow stops — the resting potential appears on its own. A stimulus of Na+ depolarises
// the cell, the gate snaps open, K+ rushes out and the voltage resets. A pump spends ATP to move
// Na+ out and K+ back in.
#include "../scene.h"
#include "../gfx.h"
#include <stdio.h>

namespace {
enum { K = 0, A, CL, NA };                  // species
const int NMAX = 96;
const float WX0 = 60.f, WX1 = 68.f;         // membrane wall
const float PY0 = 53.f, PY1 = 71.f;         // pore opening
const float PUMPY = 100.f;                  // pump position on the wall
#ifndef CH_KE
#define CH_KE 0.2f                          // pore field per unit voltage: ~6 K+ leave before the flow stops (Nernst)
#endif
const float VSCALE = 0.1f;                  // voltage per net inside charge
const float VOPEN = -0.30f, VCLOSE = -0.55f;
const float DT = 0.2f; const int SUB = 8;
enum { PH_LEAK, PH_STIM, PH_RECOVER };
enum { EV_OUT = 1, EV_IN, EV_GATE_OPEN, EV_GATE_CLOSE, EV_STIM, EV_PUMP };

float x[NMAX], y[NMAX]; uint8_t sp[NMAX], alive[NMAX];
int n = 0;
float V = 0.f, Vclamp = 0.f, kT = 2.f, gateOpen = 1.f;   // gateOpen 0..1 (animated by physics)
bool gate = true;
uint8_t phase = PH_LEAK; float phaseT = 0.f, closedT = 0.f, pumpT = 0.f;
int crossOut = 0, crossIn = 0, flux = 0;    // flux: recent net outward K+ per second
float fluxS = 0.f;
uint32_t rng = 11;

struct View {
  int16_t x[NMAX], y[NMAX]; uint8_t sp[NMAX], alive[NMAX];
  uint8_t n, phase, gate;
  float V, kT, gateOpen, fluxS, naIn;
};

int add(uint8_t s, float px, float py) {
  for (int i = 0; i < NMAX; i++) if (!alive[i]) { x[i] = px; y[i] = py; sp[i] = s; alive[i] = 1; if (i >= n) n = i + 1; return i; }
  return -1;
}
bool inside(float px) { return px < WX0; }

float qOf(uint8_t s) { return (s == K || s == NA) ? 1.f : -1.f; }

void reset() {
  rng ^= simRandom() | 1;
  memset(alive, 0, sizeof alive); n = 0;
  for (int i = 0; i < 34; i++) add(K, 4 + frand(rng) * 52, 4 + frand(rng) * 116);
  for (int i = 0; i < 34; i++) add(A, 4 + frand(rng) * 52, 4 + frand(rng) * 116);
  for (int i = 0; i < 8; i++) add(K, 72 + frand(rng) * 52, 4 + frand(rng) * 116);
  for (int i = 0; i < 8; i++) add(CL, 72 + frand(rng) * 52, 4 + frand(rng) * 116);
  V = 0.f; gate = true; gateOpen = 1.f; phase = PH_LEAK; phaseT = closedT = pumpT = 0.f;
  crossOut = crossIn = 0; fluxS = 0;
}

void computeV() {
  float q = 0;
  for (int i = 0; i < n; i++) if (alive[i] && inside(x[i])) q += qOf(sp[i]);
  V = q * VSCALE + Vclamp;
}

void autopilot(float dt) {
  if (ctl.forcePhase >= 0) { phase = (uint8_t)(ctl.forcePhase % 3); phaseT = 0; ctl.forcePhase = -1; }
  kT = easeTo(kT, 2.f, fminf(1.f, 1.3f * dt));
  Vclamp = easeTo(Vclamp, tiltDrive() * 0.8f, fminf(1.f, 2.f * dt));   // tilt = a voltage clamp
  if (!ctl.autopilot) return;
  phaseT += dt;
  closedT = gate ? 0.f : closedT + dt;
  if (phase == PH_LEAK && ((closedT > 5.f && phaseT > 8.f) || phaseT > 28.f)) { phase = PH_STIM; phaseT = 0.f; }
  else if (phase == PH_STIM) {
    // A burst of Na+ arrives from a neighbouring cell: the inside goes positive.
    for (int k = 0; k < 6; k++) {
      int i = add(NA, 3.f + frand(rng) * 6.f, 40.f + frand(rng) * 44.f);
      if (i >= 0) pushEvent(EV_STIM, 0, x[i], y[i]);
    }
    phase = PH_RECOVER; phaseT = 0.f;
  } else if (phase == PH_RECOVER && phaseT > 14.f) { phase = PH_LEAK; phaseT = 0.f; }
}

void pump(float dt) {
  // Every ~1.5 s while Na+ is inside: one Na+ out, one K+ back in (1:1 here). Each cycle = one ATP.
  pumpT += dt;
  if (pumpT < 1.5f) return;
  int na = -1, ko = -1; float best = 1e9f;
  for (int i = 0; i < n; i++) if (alive[i] && sp[i] == NA && inside(x[i])) {
    float d = (x[i] - WX0) * (x[i] - WX0) + (y[i] - PUMPY) * (y[i] - PUMPY);
    if (d < best) { best = d; na = i; }
  }
  int kin = 0, kout = 0;
  for (int i = 0; i < n; i++) if (alive[i] && sp[i] == K) { if (inside(x[i])) kin++; else { kout++; ko = i; } }
  if (na < 0) return;                       // the pump only runs while there is Na+ to throw out
  pumpT = 0.f;
  alive[na] = 0;
  if (kout > 0 && ko >= 0) { x[ko] = WX0 - 3.f; y[ko] = PUMPY + frands(rng) * 3.f; }
  pushEvent(EV_PUMP, 0, (WX0 + WX1) * 0.5f, PUMPY);
}

HOT void step(float dt) {
  autopilot(dt);
  float T = kT + ctl.heat * 0.4f, sg = sqrtf(2.f * T * DT);
  int outNow = 0;
  for (int s = 0; s < SUB; s++) {
    computeV();
    for (int i = 0; i < n; i++) {
      if (!alive[i]) continue;
      float mob = sp[i] == A ? 0.35f : 1.f;          // big anions are slow
      float fx = 0.f, fy = 0.f;
      bool inPore = x[i] > WX0 - 2.f && x[i] < WX1 + 2.f && y[i] > PY0 && y[i] < PY1;
      if (inPore) { fx += CH_KE * V * qOf(sp[i]); fy += (62.f - y[i]) * 0.3f; }   // field + centring in the pore
      else if (sp[i] == K && fabsf(x[i] - 64.f) < 16.f) fy += (62.f - y[i]) * 0.06f;   // vestibule funnels K+ toward the pore
      float ox = x[i];
      x[i] += fx * DT * mob + sg * sqrtf(mob) * simGauss(rng);
      y[i] += fy * DT * mob + sg * sqrtf(mob) * simGauss(rng);
      y[i] = clampf(y[i], 3.f, 121.f);
      // Walls: box edges, membrane, selective pore.
      bool passable = sp[i] == K && gate && y[i] > PY0 + 1.5f && y[i] < PY1 - 1.5f;
      if (!passable) {
        if (ox < WX0 && x[i] > WX0 - 1.5f) x[i] = WX0 - 1.5f;
        if (ox > WX1 && x[i] < WX1 + 1.5f) x[i] = WX1 + 1.5f;
        if (ox >= WX0 - 1.5f && ox <= WX1 + 1.5f && !(sp[i] == K && y[i] > PY0 && y[i] < PY1)) x[i] = ox < 64.f ? WX0 - 1.6f : WX1 + 1.6f;
      }
      x[i] = clampf(x[i], 3.f, 125.f);
      if (sp[i] == K) {
        if (ox < 64.f && x[i] >= 64.f) { crossOut++; outNow++; pushEvent(EV_OUT, 1, 64.f, y[i]); }
        if (ox >= 64.f && x[i] < 64.f) { crossIn++; outNow--; pushEvent(EV_IN, -1, 64.f, y[i]); }
      }
    }
    // Light crowding: same-side particles push apart a little (keeps them spread out).
    for (int i = 0; i < n; i++) if (alive[i]) for (int j = i + 1; j < n; j++) if (alive[j]) {
      float dx = x[j] - x[i], dy = y[j] - y[i], r2 = dx * dx + dy * dy;
      if (r2 < 16.f && r2 > 1e-4f) { float r = sqrtf(r2), f = 0.5f * (4.f - r) / r; x[i] -= f * dx; y[i] -= f * dy; x[j] += f * dx; y[j] += f * dy; }
    }
  }
  computeV();
  fluxS = easeTo(fluxS, outNow / dt, 0.05f);
  // Voltage gate with hysteresis: opens when depolarised, clamps shut near rest.
  if (!gate && V > VOPEN) { gate = true; pushEvent(EV_GATE_OPEN, 0, 64.f, 62.f); }
  else if (gate && V < VCLOSE) { gate = false; pushEvent(EV_GATE_CLOSE, 0, 64.f, 62.f); }
  gateOpen = easeTo(gateOpen, gate ? 1.f : 0.f, 0.25f);
  pump(dt);
}

void publish(void* v) {
  View& W = *(View*)v;
  int na = 0;
  for (int i = 0; i < NMAX; i++) {
    W.x[i] = (int16_t)(x[i] * 64.f); W.y[i] = (int16_t)(y[i] * 64.f); W.sp[i] = sp[i]; W.alive[i] = i < n ? alive[i] : 0;
    if (i < n && alive[i] && sp[i] == NA && inside(x[i])) na++;
  }
  W.n = (uint8_t)n; W.phase = phase; W.gate = gate; W.V = V; W.kT = kT + ctl.heat * 0.4f; W.gateOpen = gateOpen; W.fluxS = fluxS; W.naIn = na / 6.f;
}

// ---- drawing ---------------------------------------------------------------------------------------
int shudder = 0, pumpSpin = 0, clampF = 99;
uint32_t vframe = 0;
float pumpAng = 0.f;
void enterV() { shudder = 0; clampF = 99; }

void draw(const ViewHeader& h, const void* view, bool adv) {
  const View& S = *(const View*)view;
  if (adv) {
    vframe++;
    Event e;
    while (popEvent(e)) {
      switch (e.type) {
        case EV_OUT: sparkSpawn(66.f, e.y, 1.6f, frands(vframe) * 0.4f, AMBER, 0.8f); ledFlash({255, 140, 40}, 2); break;
        case EV_IN: sparkSpawn(62.f, e.y, -1.6f, 0.f, COLD, 0.8f); break;
        case EV_GATE_CLOSE: shudder = 14; clampF = 0; sparkBurst(64.f, 62.f, 6, 1.4f, WHITE, 0.8f); if (!camZoomRecent()) camZoomNow(); break;
        case EV_GATE_OPEN: sparkBurst(64.f, 62.f, 8, 2.2f, GREEN); ledFlash(GREEN, 5); break;
        case EV_STIM: sparkBurst(e.x, e.y, 3, 1.5f, {255, 230, 80}); break;
        case EV_PUMP: pumpSpin = 20; sparkBurst(e.x, e.y, 5, 1.8f, {255, 230, 80}); break;
      }
    }
    if (shudder) shudder--;
    if (clampF < 99) clampF++;
    if (pumpSpin) { pumpSpin--; pumpAng += 0.35f; }
    sparksAdvance();
    camDirect(64.f, 62.f, false, 2.4f);
  }
  const float Z = camZ;
  // Background with a charge tint: inside goes blue as it turns negative, red if positive;
  // outside the reverse. Two flat fills instead of a blend over every pixel.
  {
    C3 bg = lerpC(NAVY, MAROON, clampf(S.kT / 5.f, 0.f, 1.f));
    float a = clampf(fabsf(S.V) * 0.35f, 0.f, 0.3f);
    C3 in = S.V < 0 ? BLUE : RED, out = S.V < 0 ? RED : BLUE;
    uint16_t ci = pack(lerpC(bg, in, a)), co = pack(lerpC(bg, out, a * 0.5f));
    int split = (int)clampf(camXs(64.f), 0.f, 128.f);
    for (int yy = 0; yy < SIM_H; yy++) {
      uint16_t* row = fb + yy * 128;
      for (int xx = 0; xx < split; xx++) row[xx] = ci;
      for (int xx = split; xx < 128; xx++) row[xx] = co;
    }
  }
  // Membrane: two rows of lipid heads with a dark core.
  float wx0 = camXs(WX0), wx1 = camXs(WX1);
  for (int yy = 0; yy < SIM_H; yy++) {
    float wy = camInvY(yy + 0.5f);
    if (wy > PY0 - 4 && wy < PY1 + 4) continue;
    for (int xx = (int)wx0; xx <= (int)wx1; xx++) blendPx(xx, yy, {40, 34, 30}, 0.9f);
  }
  for (float wy = 2.f; wy < 124.f; wy += 4.f) {
    if (wy > PY0 - 5 && wy < PY1 + 5) continue;
    disc(wx0, camYs(wy), 1.6f * Z, {200, 190, 160}); disc(wx1, camYs(wy), 1.6f * Z, {200, 190, 160});
  }
  // Channel protein around the pore, and the gate flaps.
  float jx = shudder ? frands(vframe) * 1.2f * Z : 0.f;
  C3 prot = S.gate ? C3{60, 170, 130} : C3{170, 70, 70};
  for (int k = 0; k < 2; k++) {
    float py = k ? PY1 + 2.f : PY0 - 2.f;
    disc(camXs(61.f) + jx, camYs(py), 3.f * Z, prot); disc(camXs(67.f) + jx, camYs(py), 3.f * Z, prot);
  }
  {
    float ang = S.gateOpen * 1.35f;          // 0 = closed across the pore, ~77 deg = open
    float cx = camXs(64.f) + jx, len = 6.5f * Z;
    for (int k = 0; k < 2; k++) {
      float sgn = k ? 1.f : -1.f, hy = camYs(k ? PY1 : PY0);
      float ex = cx + sinf(ang) * len * 0.35f, ey = hy - sgn * cosf(ang) * len;
      thick(cx, hy, ex, ey, 1.4f * Z, S.gate ? GREEN : RED);
    }
    if (clampF < 12) {                       // clamp: white ticks bite down on the closed gate
      float a = 1.f - clampF / 12.f;
      for (int k = -1; k <= 1; k += 2) line(cx - 5 * Z, camYs(62.f) + k * 2 * Z, cx + 5 * Z, camYs(62.f) + k * 2 * Z, WHITE, a);
    }
  }
  // Field chevrons in the pore: drift direction for + ions, brightness = |voltage force|.
  {
    float fdir = S.V < 0 ? -1.f : 1.f, a = clampf(fabsf(S.V) * 1.2f, 0.f, 0.9f) * S.gateOpen;
    float ph = fmodf(vframe * 0.4f * fdir, 4.f); if (ph < 0) ph += 4.f;
    for (int k = 0; k < 3; k++) {
      float wx = 61.f + k * 3.f + ph * 0.75f - 1.5f;
      float sxp = camXs(wx), syp = camYs(62.f);
      line(sxp, syp - 1.5f * Z, sxp + fdir * 1.5f * Z, syp, PALE, a);
      line(sxp + fdir * 1.5f * Z, syp, sxp, syp + 1.5f * Z, PALE, a);
    }
  }
  // Pump: a spoked wheel on the membrane that spins when it spends ATP.
  {
    float px = camXs(64.f), py = camYs(PUMPY), r = 4.f * Z;
    disc(px, py, r, {90, 80, 150});
    for (int k = 0; k < 3; k++) { float a = pumpAng + k * 2.094f; line(px, py, px + cosf(a) * r, py + sinf(a) * r, pumpSpin ? C3{255, 230, 80} : C3{170, 160, 220}, 1.f); }
  }
  // Ions.
  for (int i = 0; i < S.n; i++) {
    if (!S.alive[i]) continue;
    float px = camXs(S.x[i] / 64.f), py = camYs(S.y[i] / 64.f);
    switch (S.sp[i]) {
      case K: disc(px, py, 1.8f * Z, ION_P); break;
      case A: disc(px, py, 2.6f * Z, mulC(ION_N, 0.8f)); disc(px, py, 1.2f * Z, ION_N); break;
      case CL: disc(px, py, 1.5f * Z, {120, 220, 160}); break;
      default: disc(px, py, 1.8f * Z, {255, 230, 80}); break;
    }
  }
  sparksDraw(false, false);
  gfxGauges(S.kT / 5.f, clampf(S.naIn, 0, 1), clampf(S.V / 1.2f, -1, 1), h.paused, h.autopilot);
  ledSet(S.V < 0 ? lerpC(GREY, BLUE, clampf(-S.V, 0, 1)) : lerpC(GREY, RED, clampf(S.V * 2, 0, 1)));
}

const char* const PH[] = {"leak", "stimulus", "recover"};
int debug(const void* view, char* b, int nn) {
  const View& S = *(const View*)view;
  int kin = 0, kout = 0;
  for (int i = 0; i < S.n; i++) if (S.alive[i] && S.sp[i] == K) { if (S.x[i] < 64 * 64) kin++; else kout++; }
  return snprintf(b, nn, "phase=%s V=%+.2f gate=%s K_in=%d K_out=%d Na_in=%.0f flux=%+.1f/s kT=%.2f",
                  PH[S.phase % 3], S.V, S.gate ? "open" : "shut", kin, kout, S.naIn * 6.f, S.fluxS, S.kT);
}
}  // namespace

extern const Scene sceneChannel = {"channel", 60.f, reset, step, publish, sizeof(View), enterV, draw, debug};
