// Scene: membranes forming themselves. Each lipid is a water-loving head and a two-bead
// water-avoiding tail. Tails attract tails (implicit solvent); scattered lipids gather into
// droplets (micelles) and then into a two-layer sheet. Periodic 64 x 62 world drawn at 2x, so
// the lipids are crowded enough to merge into one membrane in well under a minute.
#include "../scene.h"
#include "../gfx.h"
#include "cells.h"
#include <stdio.h>

namespace {
#ifndef MB_NL
#define MB_NL 60
#endif
const int NL = MB_NL, N = NL * 3;
const float W = 64.f, H = 62.f;           // physics world; drawn at 2x. Bead 3l = head, 3l+1/3l+2 = tail
#ifndef MB_WC
#define MB_WC 5.5f
#endif
const float SIG = 3.2f, WC = MB_WC;        // bead size, tail-attraction width
#ifndef MB_DT
#define MB_DT 0.06f
#define MB_SUB 8
#define MB_KT 0.45f
#define MB_EPS 1.4f
#endif
const float DT = MB_DT; const int SUB = MB_SUB;
enum { PH_SCATTER, PH_ASSEMBLE, PH_MELT };
enum { EV_JOIN = 1, EV_SHEET, EV_RUPTURE };

float x[N], y[N];
uint8_t lstate[NL];                       // 0 loose, 1 in a droplet, 2 in a sheet
float kT = 0.9f, eps = 0.3f, flow = 0.f, sheetFrac = 0.f, clusterFrac = 0.f;
uint8_t phase = PH_SCATTER; float phaseT = 0.f, heldT = 0.f;
bool sheetOn = false;
uint32_t rng = 1;
Cells<N, 7, 7> cells;                     // cells >= 8.8 units: covers the tail-glue cutoff
float score[NL];
uint8_t lid[N], isTail[N];                // precomputed i/3 and i%3 != 0 (no divides in the hot loop)
                          // smoothed per-lipid sheet score (hysteresis)

struct View {
  int16_t x[N], y[N];                     // 1/64 px fixed point keeps the view small
  uint8_t ls[NL];
  float kT, eps, flow, sheetFrac, clusterFrac;
  uint8_t phase;
};

void enter(uint8_t p) { phase = p; phaseT = 0.f; heldT = 0.f; }

void reset() {
  rng ^= simRandom() | 1;
  cells.setWorld(W, H);
  for (int i = 0; i < N; i++) { lid[i] = i / 3; isTail[i] = (i % 3) != 0; }
  for (int l = 0; l < NL; l++) {
    float cx = frand(rng) * W, cy = frand(rng) * H, a = frand(rng) * 6.2831853f;
    for (int k = 0; k < 3; k++) { x[3 * l + k] = wrapf(cx + cosf(a) * SIG * k, W); y[3 * l + k] = wrapf(cy + sinf(a) * SIG * k, H); }
    lstate[l] = 0; score[l] = 0.f;
  }
  kT = 0.9f; eps = 0.3f; sheetOn = false;
  enter(PH_SCATTER);
}

void autopilot(float dt) {
  if (ctl.forcePhase >= 0) { enter((uint8_t)(ctl.forcePhase % 3)); ctl.forcePhase = -1; }
  float tk = kT, te = eps;
  if (ctl.autopilot) {
    phaseT += dt;
    switch (phase) {
      case PH_SCATTER: tk = 0.9f; te = 0.3f; if (phaseT > 5.f) enter(PH_ASSEMBLE); break;
      case PH_ASSEMBLE:
        tk = MB_KT; te = fminf(MB_EPS, 0.3f + phaseT * 0.2f);
        heldT = sheetFrac > 0.55f ? heldT + dt : 0.f;
        if (heldT > 7.f || phaseT > 50.f) enter(PH_MELT);
        break;
      default:  // melt: heat it until the sheet tears, then let it reassemble
        tk = fminf(1.0f, 0.2f + phaseT * 0.1f); te = 0.9f;
        if (phaseT > 10.f) enter(PH_ASSEMBLE);
        break;
    }
  }
  float r = fminf(1.f, 1.3f * dt);
  kT = easeTo(kT, tk, r); eps = easeTo(eps, te, r);
  flow = easeTo(flow, tiltDrive(), r);
}

const float RC_TT2 = (SIG + WC) * (SIG + WC), RC_HH2 = SIG * SIG;

inline void pairForce(int i, int j, float* fx, float* fy) {
  float dx = minImg(x[j] - x[i], W), dy = minImg(y[j] - y[i], H);
  float r2 = dx * dx + dy * dy;
  if (r2 >= RC_TT2) return;
  bool tt = isTail[i] & isTail[j];
  if (!tt && r2 >= RC_HH2) return;
  if (lid[i] == lid[j]) return;            // within a lipid: bonds handle it
  float r = sqrtf(r2) + 1e-4f, f = 0.f;
  if (r < SIG) f = -10.f * (SIG - r);      // cylindrical lipids -> bilayers
  if (tt && r > SIG) { float t = (r - SIG) * (1.f / WC); f += eps * (3.14159f / (2.f * WC)) * 4.f * t * (1.f - t); }   // Cooke-style tail glue (sin ~ 4t(1-t))
  f /= r;
  fx[i] += f * dx; fy[i] += f * dy; fx[j] -= f * dx; fy[j] -= f * dy;
}

inline void spring(int i, int j, float r0, float k, float* fx, float* fy) {
  float dx = minImg(x[j] - x[i], W), dy = minImg(y[j] - y[i], H);
  float r = sqrtf(dx * dx + dy * dy) + 1e-4f, f = k * (r - r0) / r;
  fx[i] += f * dx; fy[i] += f * dy; fx[j] -= f * dx; fy[j] -= f * dy;
}

void classify() {
  // Tail contacts with other lipids, and how parallel the neighbours are.
  static uint8_t nT[NL]; static float al[NL]; static uint8_t na[NL];
  memset(nT, 0, sizeof nT); memset(al, 0, sizeof al); memset(na, 0, sizeof na);
  float ux[NL], uy[NL];
  for (int l = 0; l < NL; l++) {
    float dx = minImg(x[3 * l + 2] - x[3 * l], W), dy = minImg(y[3 * l + 2] - y[3 * l], H);
    float m = sqrtf(dx * dx + dy * dy) + 1e-4f; ux[l] = dx / m; uy[l] = dy / m;
  }
  cells.build(x, y, N);
  cells.pairs([&](int i, int j) {
    int a = i / 3, b = j / 3;
    if (a == b) return;
    float dx = minImg(x[j] - x[i], W), dy = minImg(y[j] - y[i], H);
    float r2 = dx * dx + dy * dy;
    if ((i % 3) && (j % 3) && r2 < 30.f) { if (nT[a] < 255) nT[a]++; if (nT[b] < 255) nT[b]++; }
    if (i % 3 == 1 && j % 3 == 1 && r2 < 64.f) {
      float d = fabsf(ux[a] * ux[b] + uy[a] * uy[b]);
      al[a] += d; al[b] += d; na[a]++; na[b]++;
    }
  });
  int nSheet = 0, nClu = 0;
  for (int l = 0; l < NL; l++) {
    float inst = nT[l] >= 3 ? 1.f : 0.f;
    if (nT[l] >= 4 && na[l] >= 2 && al[l] / na[l] > 0.82f) inst = 2.f;
    score[l] = easeTo(score[l], inst, 0.1f);
    uint8_t st = lstate[l];
    if (st == 0 && score[l] > 0.6f) st = 1;
    if (st == 1 && score[l] > 1.6f) st = 2;
    if (st == 2 && score[l] < 1.2f) st = 1;
    if (st == 1 && score[l] < 0.3f) st = 0;
    if (st == 2 && lstate[l] != 2) pushEvent(EV_JOIN, 0, x[3 * l], y[3 * l]);
    lstate[l] = st;
    if (st == 2) nSheet++;
    if (st >= 1) nClu++;
  }
  sheetFrac = easeTo(sheetFrac, (float)nSheet / NL, 0.05f);
  clusterFrac = easeTo(clusterFrac, (float)nClu / NL, 0.05f);
  // Global events with hysteresis: a membrane has formed / torn.
  float cx = 0, cy = 0; int n = 0;
  for (int l = 0; l < NL; l++) if (lstate[l] == 2) { cx += x[3 * l + 1]; cy += y[3 * l + 1]; n++; }
  if (n) { cx /= n; cy /= n; } else { cx = 64; cy = 62; }
  if (!sheetOn && sheetFrac > 0.5f) { sheetOn = true; pushEvent(EV_SHEET, 0, cx, cy); }
  if (sheetOn && sheetFrac < 0.25f) { sheetOn = false; pushEvent(EV_RUPTURE, 0, cx, cy); }
}

HOT void step(float dt) {
  autopilot(dt);
  float T = kT + ctl.heat * 0.2f;
  float sg = sqrtf(2.f * T * DT);
  static float fx[N], fy[N];
  for (int s = 0; s < SUB; s++) {
    memset(fx, 0, sizeof fx); memset(fy, 0, sizeof fy);
    cells.build(x, y, N);
    cells.pairs([&](int i, int j) { pairForce(i, j, fx, fy); });
    for (int l = 0; l < NL; l++) {
      int h = 3 * l;
      spring(h, h + 1, SIG, 12.f, fx, fy);
      spring(h + 1, h + 2, SIG, 12.f, fx, fy);
      spring(h, h + 2, 2.f * SIG, 5.f, fx, fy);   // keeps the lipid straight
    }
    for (int i = 0; i < N; i++) {
      float ffx = clampf(fx[i], -40.f, 40.f), ffy = clampf(fy[i], -40.f, 40.f);
      x[i] = wrapf(x[i] + (ffx + flow * 1.5f) * DT + sg * simGauss(rng), W);
      y[i] = wrapf(y[i] + ffy * DT + sg * simGauss(rng), H);
    }
  }
  classify();
}

void publish(void* v) {
  View& V = *(View*)v;
  for (int i = 0; i < N; i++) { V.x[i] = (int16_t)(x[i] * 128.f); V.y[i] = (int16_t)(y[i] * 128.f); }   // world px (2x), 1/64 px
  memcpy(V.ls, lstate, NL);
  V.kT = kT + ctl.heat * 0.2f; V.eps = eps; V.flow = flow; V.sheetFrac = sheetFrac; V.clusterFrac = clusterFrac; V.phase = phase;
}

// ---- drawing ---------------------------------------------------------------------------------------
uint8_t glow[NL];                         // white flash frames when a lipid snaps into the sheet
float shimmer = 0.f;
int formedF = 99, tornF = 99;
float formX = 64, formY = 62;
uint32_t vframe = 0;

void enterV() { memset(glow, 0, sizeof glow); formedF = tornF = 99; }

void draw(const ViewHeader& h, const void* view, bool adv) {
  const View& V = *(const View*)view;
  if (adv) {
    vframe++;
    Event e;
    while (popEvent(e)) {
      e.x *= 2.f; e.y *= 2.f;                  // physics units -> world pixels
      if (e.type == EV_JOIN) {
        for (int l = 0; l < NL; l++) {
          float dx = minImg(V.x[3 * l] / 64.f - e.x, 128.f), dy = minImg(V.y[3 * l] / 64.f - e.y, 124.f);
          if (dx * dx + dy * dy < 1.f) glow[l] = 8;
        }
        sparkBurst(e.x, e.y, 2, 0.8f, WHITE, 0.7f);
      } else if (e.type == EV_SHEET) {       // a membrane formed: heat released, clamp close-up
        formedF = 0; formX = e.x; formY = e.y; sparkBurst(e.x, e.y, 14, 3.f, SPARKY); ledFlash(TEAL, 8);
        if (!camZoomRecent()) camZoomNow();
      } else if (e.type == EV_RUPTURE) {     // torn apart: heat absorbed
        tornF = 0; sparkImplode(e.x, e.y, 10, 26.f, COLD);
      }
    }
    for (auto& g : glow) if (g) g--;
    sparksAdvance();
    if (formedF < 99) formedF++;
    if (tornF < 99) tornF++;
    // Focus: the middle of the sheet (or of the biggest clump while it forms).
    float cx = 0, cy = 0, ax = 0, ay = 0; int n = 0;
    uint8_t want = V.sheetFrac > 0.2f ? 2 : 1;
    int ref = -1;
    for (int l = 0; l < NL; l++) if (V.ls[l] >= want) { ref = l; break; }
    if (ref >= 0) {
      ax = V.x[3 * ref + 1] / 64.f; ay = V.y[3 * ref + 1] / 64.f;
      for (int l = 0; l < NL; l++) if (V.ls[l] >= want) {
        float dx = minImg(V.x[3 * l + 1] / 64.f - ax, 128.f), dy = minImg(V.y[3 * l + 1] / 64.f - ay, 124.f);
        if (dx * dx + dy * dy < 900.f) { cx += dx; cy += dy; n++; }
      }
      cx = wrapf(ax + cx / n, 128.f); cy = wrapf(ay + cy / n, 124.f);
    } else { cx = 64; cy = 62; }
    camDirect(cx, cy, true, 1.8f);
  }
  const float Z = camZ;
  gfxBackground(V.kT / 1.4f);
  // Faint water ripples: dots that drift with the flow, so the solvent reads as "there".
  for (int i = 0; i < 24; i++) {
    float wx = wrapf(i * 37.f + vframe * (0.2f + V.flow * 0.8f), 128.f), wy = wrapf(i * 29.f + sinf(vframe * 0.05f + i) * 2.f, 124.f);
    blendPx((int)camXw(wx), (int)camYw(wy), COLD, 0.12f);
  }
  float sx[N], sy[N];
  for (int i = 0; i < N; i++) { sx[i] = camXw(V.x[i] / 64.f); sy[i] = camYw(V.y[i] / 64.f); }
  // Tails first (thin, darker), then heads on top.
  for (int l = 0; l < NL; l++) {
    int b = 3 * l;
    bool w = fabsf(sx[b] - sx[b + 1]) > 20 * Z || fabsf(sy[b] - sy[b + 1]) > 20 * Z ||
             fabsf(sx[b + 1] - sx[b + 2]) > 20 * Z || fabsf(sy[b + 1] - sy[b + 2]) > 20 * Z;
    if (w) continue;                                   // a lipid straddling the wrap edge
    C3 tc = V.ls[l] == 2 ? C3{210, 190, 120} : V.ls[l] == 1 ? C3{190, 150, 90} : C3{120, 110, 120};
    thick(sx[b], sy[b], sx[b + 1], sy[b + 1], 1.3f * Z, tc); thick(sx[b + 1], sy[b + 1], sx[b + 2], sy[b + 2], 1.3f * Z, tc);
    disc(sx[b + 2], sy[b + 2], 1.0f * Z, tc);
  }
  // Sheet shimmer: a bright wave runs along a formed membrane.
  for (int l = 0; l < NL; l++) {
    int b = 3 * l;
    C3 c = V.ls[l] == 2 ? TEAL : V.ls[l] == 1 ? AMBER : C3{150, 130, 190};
    if (V.ls[l] == 2) c = lerpC(c, WHITE, 0.25f * (0.5f + 0.5f * sinf(vframe * 0.15f - V.x[b] / 64.f * 0.12f)));
    if (glow[l]) c = lerpC(c, WHITE, glow[l] / 8.f);
    float r = (V.ls[l] == 0 ? 2.4f : 3.0f) * Z;
    disc(sx[b], sy[b], r + 0.6f * Z, mulC(c, 0.25f));
    disc(sx[b], sy[b], r, c);
    if (Z > 1.4f) disc(sx[b] - r * 0.35f, sy[b] - r * 0.35f, r * 0.3f, lerpC(c, WHITE, 0.6f), clampf((Z - 1.4f) / 0.7f, 0, 1));
  }
  // Formation clamp ring.
  if (formedF < 16) {
    float t = formedF / 15.f, R = (50.f - 30.f * (1 - (1 - t) * (1 - t))) * Z;
    ring(camXw(formX), camYw(formY), R, WHITE, 1.f - 0.5f * t);
  }
  sparksDraw(true, true);
  gfxGauges(V.kT / 1.4f, V.eps / 1.6f, V.flow, h.paused, h.autopilot);
  ledSet(stateColour(clampf(V.sheetFrac * 1.4f + V.clusterFrac * 0.3f, 0, 1)));
}

const char* const PH[] = {"scatter", "assemble", "melt"};
int debug(const void* view, char* b, int n) {
  const View& V = *(const View*)view;
  return snprintf(b, n, "phase=%s kT=%.2f eps=%.2f flow=%+.2f clustered=%.2f sheet=%.2f", PH[V.phase % 3], V.kT, V.eps, V.flow, V.clusterFrac, V.sheetFrac);
}
}  // namespace

extern const Scene sceneMembrane = {"membrane", 75.f, reset, step, publish, sizeof(View), enterV, draw, debug, 160};
