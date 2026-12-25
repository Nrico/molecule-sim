// Scene: microtubule dynamic instability. Twelve filaments grow out of a centrosome by adding
// tubulin from a shared, finite pool. New subunits carry GTP (the bright cap); behind the tip
// they hydrolyse to GDP (the dull lattice). Lose the cap and the filament flips to rapid
// shrinking (catastrophe: red tip, peeling "ram's horn" curls); regain growth (rescue: green).
// Cold depolymerises everything; warming lets the aster regrow.
#include "../scene.h"
#include "../gfx.h"
#include <stdio.h>

namespace {
const int NF = 12;
const float CX = 64.f, CY = 60.f;
const float VG = 20.f;          // growth speed at full tubulin, px/s
const float VS = 34.f;          // shrink speed, px/s
const float HYD = 5.f;          // cap hydrolysis, px/s
const float CAPMAX = 8.f;
const float POOLREF = 220.f;    // free tubulin (in px of filament) that counts as concentration 1
enum { PH_GROW, PH_STEADY, PH_COLD, PH_WARM };
enum { EV_CAT = 1, EV_RESCUE, EV_COLD, EV_NUCLEATE };

float ang[NF], lmax[NF], L[NF], cap[NF], wait[NF];
bool grow[NF];
float total = 520.f, totalT = 520.f, warm = 1.f, conc = 1.f, tilt = 0.f;
uint8_t phase = PH_GROW; float phaseT = 0.f;
uint32_t rng = 3; int cats = 0, rescues = 0;

struct View {
  float L[NF], cap[NF], ang[NF];
  uint16_t growMask;
  float warm, conc, tilt;
  uint8_t phase, nGrow;
  uint16_t cats, rescues;
};

void enter(uint8_t p) { phase = p; phaseT = 0.f; }

void reset() {
  rng ^= simRandom() | 1;
  for (int i = 0; i < NF; i++) {
    ang[i] = i * 6.2831853f / NF + frands(rng) * 0.18f;
    float dx = cosf(ang[i]), dy = sinf(ang[i]);
    float tx = dx > 0 ? (124.f - CX) / dx : dx < 0 ? (4.f - CX) / dx : 1e9f;
    float ty = dy > 0 ? (118.f - CY) / dy : dy < 0 ? (4.f - CY) / dy : 1e9f;
    lmax[i] = fminf(tx, ty);
    L[i] = 0.f; cap[i] = 2.f; grow[i] = true; wait[i] = frand(rng) * 2.f;
  }
  total = totalT = 520.f; warm = 1.f; cats = rescues = 0;
  enter(PH_GROW);
}

void autopilot(float dt) {
  if (ctl.forcePhase >= 0) { enter((uint8_t)(ctl.forcePhase % 4)); ctl.forcePhase = -1; }
  float wT = warm;
  if (ctl.autopilot) {
    phaseT += dt;
    switch (phase) {
      case PH_GROW:   totalT = 560.f; wT = 1.f; if (phaseT > 16.f) enter(PH_STEADY); break;
      case PH_STEADY: totalT = 380.f; wT = 1.f; if (phaseT > 22.f) enter(PH_COLD); break;
      case PH_COLD:   wT = 0.05f; if (phaseT > 9.f) enter(PH_WARM); break;
      default:        totalT = 520.f; wT = 1.f; if (phaseT > 10.f) enter(PH_STEADY); break;
    }
  }
  float r = fminf(1.f, 1.2f * dt);
  warm = easeTo(warm, wT, r);
  total = easeTo(total, totalT, 0.4f * dt);
  tilt = easeTo(tilt, tiltDrive(), r);
}

HOT void step(float dt) {
  bool wasCold = warm < 0.4f;
  autopilot(dt);
  if (!wasCold && warm < 0.4f) pushEvent(EV_COLD, 0, CX, CY);
  float sumL = 0.f;
  for (int i = 0; i < NF; i++) sumL += L[i];
  conc = clampf((total - sumL) / POOLREF, 0.f, 1.5f);
  float w = clampf(warm, 0.f, 1.f), agit = ctl.heat;
  for (int i = 0; i < NF; i++) {
    float dirB = 1.f + 0.7f * tilt * cosf(ang[i]);              // tilt favours one side
    float tx = CX + cosf(ang[i]) * L[i], ty = CY + sinf(ang[i]) * L[i];
    if (grow[i]) {
      if (L[i] <= 0.f && wait[i] > 0.f) { wait[i] -= dt * (0.3f + conc) * w; continue; }   // waiting to nucleate
      float v = VG * conc * w * w * dirB;
      if (L[i] >= lmax[i]) v = 0.f;                              // stalled against the cortex
      L[i] = fminf(lmax[i], L[i] + v * dt);
      cap[i] = fminf(CAPMAX, cap[i] + v * dt - HYD * dt * (1.f + 0.8f * simGauss(rng)));
      if (cap[i] < 0.f) cap[i] = 0.f;
      float kc = 0.015f + 2.2f * simExpNeg(cap[i] / 1.1f) + (1.f - w) * 3.f + agit * 0.25f;
      if (frand(rng) < kc * dt) {
        grow[i] = false; cats++;
        if (L[i] > 8.f) pushEvent(EV_CAT, (int8_t)i, tx, ty);
      }
    } else {
      L[i] -= VS * dt * (0.6f + 0.4f * w);
      cap[i] = 0.f;
      float kr = 0.55f * conc * w * w * dirB;
      if (L[i] <= 0.f) { L[i] = 0.f; grow[i] = true; cap[i] = 2.f; wait[i] = 0.4f + frand(rng) * 2.5f; }
      else if (frand(rng) < kr * dt) {
        grow[i] = true; cap[i] = 3.f; rescues++;
        pushEvent(EV_RESCUE, (int8_t)i, tx, ty);
      }
    }
  }
}

void publish(void* v) {
  View& V = *(View*)v;
  V.growMask = 0; V.nGrow = 0;
  for (int i = 0; i < NF; i++) {
    V.L[i] = L[i]; V.cap[i] = cap[i]; V.ang[i] = ang[i];
    if (grow[i]) { V.growMask |= 1 << i; V.nGrow++; }
  }
  V.warm = warm; V.conc = conc; V.tilt = tilt; V.phase = phase; V.cats = cats; V.rescues = rescues;
}

// ---- drawing ---------------------------------------------------------------------------------------
const int ND = 70;
float dx_[ND], dy_[ND];          // free tubulin dots (display only)
uint8_t catF[NF], resF[NF];
uint32_t vframe = 0, dr = 11;
float focX = CX, focY = CY;
int focHold = 0;

void enterV() {
  for (int k = 0; k < ND; k++) { dx_[k] = 4.f + frand(dr) * 120.f; dy_[k] = 4.f + frand(dr) * 114.f; }
  memset(catF, 99, sizeof catF); memset(resF, 99, sizeof resF);
  focX = CX; focY = CY; focHold = 0;
}

void draw(const ViewHeader& h, const void* view, bool adv) {
  const View& V = *(const View*)view;
  if (adv) {
    vframe++;
    Event e;
    while (popEvent(e)) {
      int i = e.dir;
      if (e.type == EV_CAT && i >= 0 && i < NF) {
        catF[i] = 0;
        sparkBurst(e.x, e.y, 6, 1.6f, RED, 0.8f);
        if (!focHold && V.L[i] > 25.f) { focX = (e.x + CX) * 0.5f; focY = (e.y + CY) * 0.5f; focHold = 70; if (!camZoomRecent()) camZoomNow(); }
      } else if (e.type == EV_RESCUE && i >= 0 && i < NF) {
        resF[i] = 0; sparkBurst(e.x, e.y, 5, 1.2f, GREEN, 0.7f); ledFlash(GREEN, 4);
      } else if (e.type == EV_COLD) {
        sparkImplode(CX, CY, 14, 40.f, COLD); ledFlash(COLD, 8);
      }
    }
    for (int i = 0; i < NF; i++) { if (catF[i] < 99) catF[i]++; if (resF[i] < 99) resF[i]++; }
    for (int k = 0; k < ND; k++) {
      dx_[k] += frands(dr) * 0.9f; dy_[k] += frands(dr) * 0.9f;
      if (dx_[k] < 2) dx_[k] += 124; if (dx_[k] > 126) dx_[k] -= 124;
      if (dy_[k] < 2) dy_[k] += 118; if (dy_[k] > 120) dy_[k] -= 118;
    }
    if (focHold) { focHold--; if (!focHold) { focX = CX; focY = CY; } }
    sparksAdvance();
    camDirect(focX, focY, false, 2.0f);
  }
  const float Z = camZ;
  gfxBackground(V.warm * 0.55f);
  float q = V.nGrow / (float)NF;
  C3 cc = stateColour(q);
  // Free tubulin pool: as many faint dots as there is tubulin left to build with.
  int nd = (int)(clampf(V.conc, 0.f, 1.2f) / 1.2f * ND);
  for (int k = 0; k < nd; k++) {
    float sx = camXs(dx_[k]), sy = camYs(dy_[k]);
    if (Z > 1.3f) disc(sx, sy, 0.6f * Z, {120, 200, 190}, 0.6f);
    else blendPx((int)sx, (int)sy, {120, 210, 200}, 0.7f);
  }
  float csx = camXs(CX), csy = camYs(CY);
  for (int i = 0; i < NF; i++) {
    float L = V.L[i];
    if (L < 0.5f) continue;
    float ux = cosf(V.ang[i]), uy = sinf(V.ang[i]);
    bool g = V.growMask & (1 << i);
    float lg = fmaxf(0.f, L - V.cap[i]);
    float gx = camXs(CX + ux * lg), gy = camYs(CY + uy * lg);
    float tx = camXs(CX + ux * L), ty = camYs(CY + uy * L);
    float wdt = 1.5f * Z;
    // GDP lattice: dull; a faint stripe pattern when zoomed (the protofilament seams).
    thick(csx, csy, gx, gy, wdt, g ? C3{70, 120, 130} : C3{120, 80, 90});
    if (Z > 1.5f) line(csx, csy, gx, gy, {150, 200, 210}, 0.35f);
    if (g) {
      thick(gx, gy, tx, ty, wdt * 1.15f, {255, 215, 120});      // GTP cap
      disc(tx, ty, 1.1f * Z, WHITE, 0.9f);
      if (resF[i] < 14) ring(tx, ty, (2.f + resF[i] * 0.5f) * Z, GREEN, 1.f - resF[i] / 14.f);
    } else {
      // Ram's horns: protofilaments peel outward and curl at the shrinking end.
      float nx = -uy, ny = ux;
      for (int s = -1; s <= 1; s += 2) {
        float px = tx, py = ty;
        for (int k = 1; k <= 4; k++) {
          float a = k * 0.45f;
          float ox = ux * sinf(a) * 1.6f + s * nx * (1.f - cosf(a)) * 2.6f;
          float oy = uy * sinf(a) * 1.6f + s * ny * (1.f - cosf(a)) * 2.6f;
          float qx = tx + ox * k * 0.55f * Z, qy = ty + oy * k * 0.55f * Z;
          line(px, py, qx, qy, {255, 90, 70}, 1.f - k * 0.15f);
          px = qx; py = qy;
        }
      }
      disc(tx, ty, 1.0f * Z, RED, catF[i] < 10 ? 1.f : 0.7f);
      if (catF[i] < 10) ring(tx, ty, (1.5f + catF[i] * 0.6f) * Z, RED, 1.f - catF[i] / 10.f);
    }
  }
  // Centrosome: a pulsing hub coloured by how many filaments are growing.
  float pulse = 0.5f + 0.5f * sinf(vframe * 0.12f);
  disc(csx, csy, (3.2f + pulse * 0.6f) * Z, mulC(cc, 0.45f));
  disc(csx, csy, 2.2f * Z, cc);
  ring(csx, csy, (4.2f + pulse) * Z, cc, 0.5f);
  sparksDraw(false, false);
  gfxGauges(V.warm, clampf(V.conc, 0.f, 1.f), V.tilt, h.paused, h.autopilot);
  ledSet(cc);
}

const char* const PH[] = {"grow", "steady", "cold", "warm"};
int debug(const void* view, char* b, int n) {
  const View& V = *(const View*)view;
  float s = 0; for (int i = 0; i < NF; i++) s += V.L[i];
  return snprintf(b, n, "phase=%s warm=%.2f conc=%.2f growing=%d meanL=%.1f cats=%d rescues=%d tilt=%+.2f",
                  PH[V.phase % 4], V.warm, V.conc, V.nGrow, s / NF, V.cats, V.rescues, V.tilt);
}
}  // namespace

extern const Scene sceneMicrotubules = {"microtubules", 60.f, reset, step, publish, sizeof(View), enterV, draw, debug};
