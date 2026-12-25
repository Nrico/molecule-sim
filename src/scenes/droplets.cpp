// Scene: droplets inside cells (liquid-liquid phase separation). Slightly sticky particles
// nucleate droplets that wobble, coarsen and merge; heat dissolves them again. Membraneless
// compartments. Periodic 128 x 124 world.
#include "../scene.h"
#include "../gfx.h"
#include "cells.h"
#include <stdio.h>

namespace {
const int N = 130;
const float SIG = 3.4f, WR = 3.2f;         // particle size, attraction width
const float DT = 0.05f; const int SUB = 6;
const int MINDROP = 6;                     // particles that count as a droplet
enum { PH_DISSOLVE, PH_CONDENSE, PH_HEAT };
enum { EV_NUCLEATE = 1, EV_MERGE, EV_SPLIT, EV_GONE };

float x[N], y[N];
int16_t lab[N], prevDrop[N];               // cluster label; droplet index of last frame (-1 none)
int16_t parent[N];
float kT = 1.2f, eps = 0.5f, flow = 0.f;
uint8_t phase = PH_DISSOLVE; float phaseT = 0.f;
int nDrop = 0, biggest = 0, merges = 0;
float dropFrac = 0.f, focusX = 64, focusY = 62;
uint32_t rng = 7;
int evCool = 0;                            // frames until the next merge/split may be shown
Cells<N, 16, 15> cells;

struct View {
  int16_t x[N], y[N];
  int8_t drop[N];                          // droplet index (0..31) or -1
  uint8_t dropSize[32];
  float kT, eps, flow, dropFrac, focusX, focusY;
  uint8_t phase, nDrop;
  uint16_t merges;
};

void enter(uint8_t p) { phase = p; phaseT = 0.f; }

void reset() {
  rng ^= simRandom() | 1;
  for (int i = 0; i < N; i++) { x[i] = frand(rng) * 128.f; y[i] = frand(rng) * 124.f; prevDrop[i] = -1; }
  kT = 1.2f; eps = 0.5f; merges = 0;
  enter(PH_DISSOLVE);
}

void autopilot(float dt) {
  if (ctl.forcePhase >= 0) { enter((uint8_t)(ctl.forcePhase % 3)); ctl.forcePhase = -1; }
  float tk = kT, te = eps;
  if (ctl.autopilot) {
    phaseT += dt;
    switch (phase) {
      case PH_DISSOLVE: tk = 1.2f; te = 0.5f; if (phaseT > 5.f) enter(PH_CONDENSE); break;
      case PH_CONDENSE: tk = 0.4f; te = fminf(2.4f, 0.5f + phaseT * 0.25f); if (phaseT > 34.f) enter(PH_HEAT); break;
      default: tk = fminf(1.4f, 0.4f + phaseT * 0.14f); te = 1.2f; if (phaseT > 9.f) enter(PH_CONDENSE); break;
    }
  }
  float r = fminf(1.f, 1.3f * dt);
  kT = easeTo(kT, tk, r); eps = easeTo(eps, te, r); flow = easeTo(flow, tiltDrive(), r);
}

int find(int a) { while (parent[a] != a) { parent[a] = parent[parent[a]]; a = parent[a]; } return a; }

void cluster() {
  if (evCool > 0) evCool--;
  for (int i = 0; i < N; i++) parent[i] = i;
  cells.build(x, y, N);
  const float rb = (SIG + 1.6f) * (SIG + 1.6f);
  cells.pairs([&](int i, int j) {
    float dx = minImg(x[j] - x[i], 128.f), dy = minImg(y[j] - y[i], 124.f);
    if (dx * dx + dy * dy < rb) { int a = find(i), b = find(j); if (a != b) parent[a] = b; }
  });
  static int16_t size[N], dropOf[N];
  memset(size, 0, sizeof size);
  for (int i = 0; i < N; i++) size[find(i)]++;
  for (int i = 0; i < N; i++) dropOf[i] = -1;
  nDrop = 0; biggest = 0;
  int inDrops = 0;
  for (int i = 0; i < N; i++) {
    int r = find(i);
    if (size[r] >= MINDROP) {
      if (dropOf[r] < 0 && nDrop < 32) dropOf[r] = nDrop++;
      lab[i] = dropOf[r]; inDrops++;
      if (size[r] > biggest) biggest = size[r];
    } else lab[i] = -1;
  }
  dropFrac = easeTo(dropFrac, (float)inDrops / N, 0.1f);

  // Lineage: which old droplets fed each new one, and where each old one went.
  static uint32_t fromMask[32], toMask[32];
  static float cxs[32], cys[32], ax[32], ay[32]; static int cn[32], dsz[32];
  memset(fromMask, 0, sizeof fromMask); memset(toMask, 0, sizeof toMask); memset(cn, 0, sizeof cn); memset(dsz, 0, sizeof dsz);
  for (int i = 0; i < N; i++) {
    int d = lab[i];
    if (d < 0) continue;
    if (prevDrop[i] >= 0) { fromMask[d] |= 1u << prevDrop[i]; toMask[prevDrop[i]] |= 1u << d; }
    if (!cn[d]) { ax[d] = x[i]; ay[d] = y[i]; cxs[d] = cys[d] = 0; }
    cxs[d] += minImg(x[i] - ax[d], 128.f); cys[d] += minImg(y[i] - ay[d], 124.f); cn[d]++; dsz[d]++;
  }
  int bigD = -1, bigN = 0;
  for (int d = 0; d < nDrop; d++) {
    float cx = wrapf(ax[d] + cxs[d] / cn[d], 128.f), cy = wrapf(ay[d] + cys[d] / cn[d], 124.f);
    int parents = __builtin_popcount(fromMask[d]);
    if (parents >= 2 && dsz[d] >= 12 && evCool == 0) { pushEvent(EV_MERGE, (int8_t)dsz[d], cx, cy); merges++; evCool = 15; }
    else if (parents == 0) pushEvent(EV_NUCLEATE, 0, cx, cy);
    if (cn[d] > bigN) { bigN = cn[d]; bigD = d; focusX = cx; focusY = cy; }
  }
  for (int d = 0; d < 32 && evCool == 0; d++) if (__builtin_popcount(toMask[d]) >= 2) {
    // An old droplet tore into several: mark it at the first fragment.
    for (int e = 0; e < nDrop; e++) if (toMask[d] & (1u << e)) {
      pushEvent(EV_SPLIT, 0, wrapf(ax[e] + cxs[e] / cn[e], 128.f), wrapf(ay[e] + cys[e] / cn[e], 124.f)); evCool = 15; break;
    }
  }
  (void)bigD;
  for (int i = 0; i < N; i++) prevDrop[i] = lab[i];
}

HOT void step(float dt) {
  autopilot(dt);
  float T = kT + ctl.heat * 0.3f, sg = sqrtf(2.f * T * DT);
  static float fx[N], fy[N];
  const float rc2 = (SIG + WR) * (SIG + WR);
  for (int s = 0; s < SUB; s++) {
    memset(fx, 0, sizeof fx); memset(fy, 0, sizeof fy);
    cells.build(x, y, N);
    cells.pairs([&](int i, int j) {
      float dx = minImg(x[j] - x[i], 128.f), dy = minImg(y[j] - y[i], 124.f);
      float r2 = dx * dx + dy * dy;
      if (r2 >= rc2) return;
      float r = sqrtf(r2) + 1e-4f, f;
      if (r < SIG) f = -12.f * (SIG - r);
      else { float t = (r - SIG) / WR; f = eps * 4.f * t * (1.f - t); }
      f /= r;
      fx[i] += f * dx; fy[i] += f * dy; fx[j] -= f * dx; fy[j] -= f * dy;
    });
    for (int i = 0; i < N; i++) {
      x[i] = wrapf(x[i] + (clampf(fx[i], -40, 40) + flow * 2.f) * DT + sg * simGauss(rng), 128.f);
      y[i] = wrapf(y[i] + clampf(fy[i], -40, 40) * DT + sg * simGauss(rng), 124.f);
    }
  }
  cluster();
}

void publish(void* v) {
  View& V = *(View*)v;
  memset(V.dropSize, 0, sizeof V.dropSize);
  for (int i = 0; i < N; i++) {
    V.x[i] = (int16_t)(x[i] * 64.f); V.y[i] = (int16_t)(y[i] * 64.f); V.drop[i] = (int8_t)lab[i];
    if (lab[i] >= 0 && V.dropSize[lab[i]] < 255) V.dropSize[lab[i]]++;
  }
  V.kT = kT + ctl.heat * 0.3f; V.eps = eps; V.flow = flow; V.dropFrac = dropFrac;
  V.focusX = focusX; V.focusY = focusY; V.phase = phase; V.nDrop = (uint8_t)nDrop; V.merges = (uint16_t)merges;
}

// ---- drawing ---------------------------------------------------------------------------------------
struct Flash { float x, y; int f; };
Flash rings[6];
uint32_t vframe = 0;
void enterV() { for (auto& r : rings) r.f = 99; }

void draw(const ViewHeader& h, const void* view, bool adv) {
  const View& V = *(const View*)view;
  if (adv) {
    vframe++;
    Event e;
    while (popEvent(e)) {
      if (e.type == EV_MERGE) {              // two droplets fuse: white ring + spark burst
        for (auto& r : rings) if (r.f >= 20) { r = {e.x, e.y, 0}; break; }
        sparkBurst(e.x, e.y, 8, 2.f, SPARKY);
        ledFlash(WHITE, 4);
        if (!camZoomRecent() && e.dir > 25) camZoomNow();
      } else if (e.type == EV_NUCLEATE) sparkBurst(e.x, e.y, 3, 0.9f, WHITE, 0.6f);
      else if (e.type == EV_SPLIT) sparkImplode(e.x, e.y, 6, 12.f, COLD);
    }
    for (auto& r : rings) if (r.f < 99) r.f++;
    sparksAdvance();
    camDirect(V.focusX, V.focusY, true, 2.0f);
  }
  const float Z = camZ;
  gfxBackground(V.kT / 1.4f);
  float sx[N], sy[N];
  for (int i = 0; i < N; i++) { sx[i] = camXw(V.x[i] / 64.f); sy[i] = camYw(V.y[i] / 64.f); }
  // Droplet "skin": a soft halo behind every member blends them into one wobbling blob.
  for (int i = 0; i < N; i++) if (V.drop[i] >= 0) {
    float q = clampf((V.dropSize[V.drop[i]] - MINDROP) / 40.f, 0.f, 1.f);
    disc(sx[i], sy[i], 4.4f * Z, lerpC(AMBER, TEAL, q), 0.22f);
  }
  for (int i = 0; i < N; i++) {
    if (V.drop[i] >= 0) {
      float q = clampf((V.dropSize[V.drop[i]] - MINDROP) / 40.f, 0.f, 1.f);
      C3 c = lerpC(AMBER, TEAL, q);
      disc(sx[i], sy[i], 1.9f * Z, c);
      if (Z > 1.4f) disc(sx[i] - 0.6f * Z, sy[i] - 0.6f * Z, 0.6f * Z, lerpC(c, WHITE, 0.6f), clampf((Z - 1.4f) / 0.6f, 0, 1));
    } else disc(sx[i], sy[i], 1.3f * Z, C3{150, 130, 190}, 0.85f);   // free, dissolved
  }
  for (auto& r : rings) if (r.f < 20) ring(camXw(r.x), camYw(r.y), (4.f + r.f * 0.9f) * Z, WHITE, 1.f - r.f / 20.f);
  sparksDraw(true, true);
  gfxGauges(V.kT / 1.4f, V.eps / 2.4f, V.flow, h.paused, h.autopilot);
  ledSet(stateColour(clampf(V.dropFrac, 0, 1)));
}

const char* const PH[] = {"dissolve", "condense", "heat"};
int debug(const void* view, char* b, int n) {
  const View& V = *(const View*)view;
  return snprintf(b, n, "phase=%s kT=%.2f eps=%.2f flow=%+.2f droplets=%d in_drops=%.2f merges=%u",
                  PH[V.phase % 3], V.kT, V.eps, V.flow, V.nDrop, V.dropFrac, V.merges);
}
}  // namespace

extern const Scene sceneDroplets = {"droplets", 60.f, reset, step, publish, sizeof(View), enterV, draw, debug};
