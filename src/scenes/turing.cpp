// Scene: Turing patterns (Gray-Scott reaction-diffusion). Chemical U is fed in everywhere;
// V eats U to make more V and slowly decays. V diffuses slower than U, so small seeds grow
// into spots, stripes, mazes and dividing "cells" depending on the feed (F) and kill (k)
// rates. The autopilot drifts F and k from recipe to recipe and drops new seeds; tilt makes
// the feed higher on one side; shaking sprinkles seeds.
#include "../scene.h"
#include "fieldview.h"
#include <stdio.h>

using namespace field;
namespace {
#ifndef TU_ITER
#define TU_ITER 10
#endif
const float DU = 0.2f, DV = 0.1f;
struct Recipe { float F, k; };
const Recipe REC[] = {
  {0.0367f, 0.0649f},   // mitosis: spots that grow and split
  {0.0290f, 0.0570f},   // maze
  {0.0545f, 0.0620f},   // coral: branching stripes
  {0.0390f, 0.0580f},   // holes / labyrinth
  {0.0250f, 0.0600f},   // drifting spots
};
const int NREC = sizeof(REC) / sizeof(REC[0]);
const char* const RNAME[] = {"mitosis", "maze", "coral", "holes", "spots"};
enum { EV_SEED = 1, EV_RECIPE };

float* U = (float*)simArena;
float* V = U + GN;
float* U2 = V + GN;
float* V2 = U2 + GN;
Wrap wr;
float F = 0.0367f, K = 0.0649f, tilt = 0.f, meanV = 0.f;
int rec = 0; float recT = 0.f;
uint32_t rng = 1;

struct View { uint8_t v[GN]; float F, K, tilt, meanV; uint8_t rec; };

void seed(int cx, int cy, int r) {
  for (int dy = -r; dy <= r; dy++) for (int dx = -r; dx <= r; dx++) {
    if (dx * dx + dy * dy > r * r) continue;
    int x = (cx + dx + GW) % GW, y = (cy + dy + GH) % GH;
    U[y * GW + x] = 0.5f; V[y * GW + x] = 0.25f + frand(rng) * 0.05f;
  }
  pushEvent(EV_SEED, 0, cx * 2.f + 1.f, cy * 2.f + 1.f);
}

void reset() {
  static_assert(4 * GN * sizeof(float) <= ARENA_SIZE, "arena too small");
  rng ^= simRandom() | 1;
  wr.init();
  for (int i = 0; i < GN; i++) { U[i] = 1.f; V[i] = 0.f; }
  rec = 0; recT = 0.f; F = REC[0].F; K = REC[0].k;
  for (int s = 0; s < 6; s++) seed(xorshift(rng) % GW, xorshift(rng) % GH, 2 + (xorshift(rng) & 1));
}

void autopilot(float dt) {
  if (ctl.forcePhase >= 0) { rec = ctl.forcePhase % NREC; recT = 0.f; ctl.forcePhase = -1; pushEvent(EV_RECIPE, rec, 0, 0); }
  if (ctl.autopilot) {
    recT += dt;
    if (recT > 15.f) {
      rec = (rec + 1) % NREC; recT = 0.f; pushEvent(EV_RECIPE, rec, 0, 0);
      for (int s = 0; s < 3; s++) seed(xorshift(rng) % GW, xorshift(rng) % GH, 2);
    }
  }
  float r = fminf(1.f, 0.5f * dt);
  F = easeTo(F, REC[rec].F, r); K = easeTo(K, REC[rec].k, r);
  tilt = easeTo(tilt, tiltDrive(), fminf(1.f, 1.3f * dt));
  if (ctl.heat > 0.6f && frand(rng) < ctl.heat * 0.15f) seed(xorshift(rng) % GW, xorshift(rng) % GH, 2);
  if (meanV < 0.004f && frand(rng) < 0.05f) seed(xorshift(rng) % GW, xorshift(rng) % GH, 3);   // revive a blank dish
}

HOT void step(float dt) {
  autopilot(dt);
  float Fc[GW];
  for (int x = 0; x < GW; x++) Fc[x] = F + tilt * 0.010f * (x / (float)(GW - 1) - 0.5f) * 2.f;
  float* u = U; float* v = V; float* u2 = U2; float* v2 = V2;
  for (int it = 0; it < TU_ITER; it++) {
    for (int y = 0; y < GH; y++) {
      int row = y * GW, up = wr.ym[y], dn = wr.yp[y];
      for (int x = 0; x < GW; x++) {
        int i = row + x, l = row + wr.xm[x], r = row + wr.xp[x];
        float uu = u[i], vv = v[i];
        float lu = u[l] + u[r] + u[up + x] + u[dn + x] - 4.f * uu;
        float lv = v[l] + v[r] + v[up + x] + v[dn + x] - 4.f * vv;
        float uvv = uu * vv * vv;
        u2[i] = uu + DU * lu - uvv + Fc[x] * (1.f - uu);
        v2[i] = vv + DV * lv + uvv - (Fc[x] + K) * vv;
      }
    }
    float* t = u; u = u2; u2 = t; t = v; v = v2; v2 = t;
  }
  if (u != U) { memcpy(U, u, GN * sizeof(float)); memcpy(V, v, GN * sizeof(float)); }   // even iteration counts skip this
  float s = 0.f; for (int i = 0; i < GN; i += 7) s += V[i];
  meanV = s / (GN / 7);
}

void publish(void* vp) {
  View& W = *(View*)vp;
  for (int i = 0; i < GN; i++) { float t = V[i] * 600.f; W.v[i] = t > 255.f ? 255 : (uint8_t)t; }
  W.F = F; W.K = K; W.tilt = tilt; W.meanV = meanV; W.rec = rec;
}

// ---- drawing ---------------------------------------------------------------------------------------
uint16_t lut[256];
float focX = 64, focY = 62;
uint32_t vframe = 0, dr = 21;
struct Ring { float x, y; uint8_t f; } rings[8];

void enterV() {
  const C3 stops[] = {{6, 10, 34}, {14, 60, 90}, {40, 170, 165}, {250, 200, 110}, {255, 250, 235}};
  buildRamp(lut, stops, 5);
  for (auto& r : rings) r.f = 99;
}

void draw(const ViewHeader& h, const void* view, bool adv) {
  const View& W = *(const View*)view;
  if (adv) {
    vframe++;
    Event e;
    while (popEvent(e)) {
      if (e.type == EV_SEED) { for (auto& r : rings) if (r.f >= 20) { r = {e.x, e.y, 0}; break; } }
      else if (e.type == EV_RECIPE) { ledFlash(AMBER, 6); if (!camZoomRecent()) { focX = frand(dr) * 128.f; focY = frand(dr) * 124.f; camZoomNow(); } }
    }
    for (auto& r : rings) if (r.f < 99) r.f++;
    sparksAdvance();
    camDirect(focX, focY, true, 2.2f);
  }
  drawGrid(W.v, lut);
  for (auto& r : rings) if (r.f < 20) ring(camXw(r.x), camYw(r.y), (2.f + r.f * 0.6f) * camZ, WHITE, 1.f - r.f / 20.f);
  sparksDraw(true, true);
  float q = clampf(W.meanV * 6.f, 0.f, 1.f);
  gfxGauges(clampf((W.K - 0.055f) / 0.012f, 0.f, 1.f), clampf((W.F - 0.02f) / 0.04f, 0.f, 1.f), W.tilt, h.paused, h.autopilot);
  ledSet(stateColour(q));
}

int debug(const void* view, char* b, int n) {
  const View& W = *(const View*)view;
  return snprintf(b, n, "recipe=%s F=%.4f k=%.4f meanV=%.3f iter=%d tilt=%+.2f", RNAME[W.rec % NREC], W.F, W.K, W.meanV, TU_ITER, W.tilt);
}
}  // namespace

extern const Scene sceneTuring = {"turing", 75.f, reset, step, publish, sizeof(View), enterV, draw, debug, 160};
