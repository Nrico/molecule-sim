// Overdamped Langevin dynamics for a 14-bead chain and 12 ions. Runs on core 0.
#include "molecule.h"

Params P = {1.5f, 12.f, 0.4f};

static const float DT = 0.05f;
static const int SUBSTEPS = 8;

static uint32_t prng = 0x9E3779B9;
static inline float gauss() { return simGauss(prng); }
static inline float expNeg(float u) { return simExpNeg(u); }

// ---- state ---------------------------------------------------------------------------------
static float bx[NB], by[NB], ix[NI], iy[NI];
static int8_t iq[NI];
static uint8_t wrapped[NI], repelT[NI];
static uint8_t pairCnt[NI][NI];
static uint8_t nCont, ci[NCONT_MAX], cj[NCONT_MAX];
static float qs = 0.f;
static uint8_t state = ST_LOOSE;
static int32_t crossings = 0, current = 0;

static inline float minImage(float dx) { return minImg(dx, WW); }

void physicsReset() {
  prng ^= simRandom() | 1;
  // Chain: a loose zigzag across the middle.
  for (int i = 0; i < NB; i++) {
    bx[i] = WW * 0.5f + (i - (NB - 1) * 0.5f) * 11.5f;
    by[i] = WH * 0.5f + ((i & 1) ? 4.f : -4.f);
  }
  // Ions: scattered above and below the chain, not overlapping each other.
  for (int k = 0; k < NI; k++) {
    iq[k] = (k & 1) ? -1 : 1;
    for (int tries = 0; tries < 200; tries++) {
      float x = 10.f + frand(prng) * (WW - 20.f);
      float y = 10.f + frand(prng) * (WH - 20.f);
      if (fabsf(y - WH * 0.5f) < 24.f) continue;
      bool ok = true;
      for (int m = 0; m < k && ok; m++) {
        float dx = minImage(x - ix[m]), dy = y - iy[m];
        if (dx * dx + dy * dy < 400.f) ok = false;
      }
      ix[k] = x; iy[k] = y;
      if (ok) break;
    }
    wrapped[k] = 0; repelT[k] = 0;
  }
  memset(pairCnt, 0, sizeof(pairCnt));
  nCont = 0; qs = 0.f; state = ST_LOOSE;
  crossings = 0; current = 0;
}

uint8_t physicsState() { return state; }

HOT void physicsFrame() {
  float kT = P.kT + ctl.heat;
  if (kT < 0.f) kT = 0.f;
  const float sigma = sqrtf(2.f * kT * DT) * 1.4f;
  const float eps = P.eps, E = P.E;
  memset(wrapped, 0, sizeof(wrapped));

  for (int s = 0; s < SUBSTEPS; s++) {
    float fbx[NB] = {0}, fby[NB] = {0}, fix[NI] = {0}, fiy[NI] = {0};

    // Harmonic bonds: F = 2*(r-12), positive pulls the pair together.
    for (int i = 0; i < NB - 1; i++) {
      float dx = bx[i + 1] - bx[i], dy = by[i + 1] - by[i];
      float r = sqrtf(dx * dx + dy * dy) + 1e-6f;
      float f = 2.f * (r - 12.f) / r;
      fbx[i] += f * dx; fby[i] += f * dy; fbx[i + 1] -= f * dx; fby[i + 1] -= f * dy;
    }
    // Non-adjacent beads: hard core, plus a Gaussian-well attraction scaled by eps.
    for (int i = 0; i < NB - 2; i++) {
      for (int j = i + 2; j < NB; j++) {
        float dx = bx[j] - bx[i], dy = by[j] - by[i];
        float r2 = dx * dx + dy * dy;
        if (r2 >= 2025.f) continue;                   // r < 45
        float r = sqrtf(r2) + 1e-6f, f = 0.f;
        if (r < 11.f) f = -4.f * (11.f - r);
        if (j > i + 2) { float d = r - 15.f; f += eps * d / 36.f * expNeg(d * d / 72.f); }
        f /= r;
        fbx[i] += f * dx; fby[i] += f * dy; fbx[j] -= f * dx; fby[j] -= f * dy;
      }
    }
    // Ions: field push, screened Coulomb between ions, hard core against beads.
    for (int a = 0; a < NI; a++) {
      fix[a] += iq[a] * E * 2.f;
      for (int b = a + 1; b < NI; b++) {
        float dx = minImage(ix[b] - ix[a]), dy = iy[b] - iy[a];
        float r2 = dx * dx + dy * dy;
        if (r2 >= 3600.f) continue;                   // r < 60
        if (r2 < 1.f) r2 = 1.f;
        float r = sqrtf(r2);
        float f = -(float)(iq[a] * iq[b]) * 300.f / r2 * expNeg(r / 25.f);
        if (r < 9.f) f -= 4.f * (9.f - r);
        f = clampf(f, -20.f, 20.f) / r;
        fix[a] += f * dx; fiy[a] += f * dy; fix[b] -= f * dx; fiy[b] -= f * dy;
      }
      for (int i = 0; i < NB; i++) {
        float dx = minImage(bx[i] - ix[a]), dy = by[i] - iy[a];
        float r2 = dx * dx + dy * dy;
        if (r2 >= 121.f) continue;                    // r < 11
        float r = sqrtf(r2) + 1e-6f;
        float f = -4.f * (11.f - r) / r;
        fix[a] += f * dx; fiy[a] += f * dy; fbx[i] -= f * dx; fby[i] -= f * dy;
      }
    }
    // Integrate: x += F*DT + sigma*gauss()
    for (int i = 0; i < NB; i++) {
      bx[i] = clampf(bx[i] + fbx[i] * DT + sigma * gauss(), 8.f, WW - 8.f);
      by[i] = clampf(by[i] + fby[i] * DT + sigma * gauss(), 8.f, WH - 8.f);
    }
    for (int a = 0; a < NI; a++) {
      ix[a] += fix[a] * DT + sigma * gauss();
      iy[a] = clampf(iy[a] + fiy[a] * DT + sigma * gauss(), 6.f, WH - 6.f);
      if (ix[a] >= WW) {
        ix[a] -= WW; current += iq[a]; crossings++; wrapped[a] = 1;
        pushEvent(EV_CROSS, 1, 0.f, iy[a]);
      } else if (ix[a] < 0.f) {
        ix[a] += WW; current -= iq[a]; crossings++; wrapped[a] = 1;
        pushEvent(EV_CROSS, -1, WW, iy[a]);
      }
    }
  }

  // ---- state detection -------------------------------------------------------------------
  nCont = 0;
  for (int i = 0; i < NB; i++)
    for (int j = i + 4; j < NB; j++) {
      float dx = bx[j] - bx[i], dy = by[j] - by[i];
      if (dx * dx + dy * dy < 289.f) { ci[nCont] = i; cj[nCont] = j; nCont++; }
    }
  float q = nCont / 10.f; if (q > 1.f) q = 1.f;
  qs += (q - qs) * 0.04f;

  float cx = 0, cy = 0;
  for (int i = 0; i < NB; i++) { cx += bx[i]; cy += by[i]; }
  cx /= NB; cy /= NB;
  if (state == ST_LOOSE) {
    if (qs > 0.85f) { state = ST_FOLDED; pushEvent(EV_FOLD, 0, cx, cy); }
    else if (qs < 0.2f) { state = ST_UNFOLDED; pushEvent(EV_UNFOLD, 0, cx, cy); }
  } else if (state == ST_FOLDED) {
    if (qs < 0.55f) state = ST_LOOSE;
  } else {
    if (qs > 0.42f) state = ST_LOOSE;
  }

  // Ion pairs and like-charge repulsion.
  for (int a = 0; a < NI; a++) if (repelT[a]) repelT[a]--;
  for (int a = 0; a < NI; a++)
    for (int b = a + 1; b < NI; b++) {
      float dx = minImage(ix[b] - ix[a]), dy = iy[b] - iy[a];
      float r2 = dx * dx + dy * dy;
      if (iq[a] != iq[b]) {
        uint8_t& c = pairCnt[a][b];
        if (r2 < 196.f) {
          if (c < 255) c++;
          if (c == 10) {
            float mx = ix[a] + dx * 0.5f; if (mx >= WW) mx -= WW; if (mx < 0) mx += WW;
            pushEvent(EV_PAIR_ON, 0, mx, iy[a] + dy * 0.5f);
          }
        } else {
          if (c >= 10) {
            float mx = ix[a] + dx * 0.5f; if (mx >= WW) mx -= WW; if (mx < 0) mx += WW;
            pushEvent(EV_PAIR_OFF, 0, mx, iy[a] + dy * 0.5f);
          }
          c = 0;
        }
      } else if (r2 < 380.f) {
        repelT[a] = repelT[b] = 10;
      }
    }
}

void physicsPublish(MolView& S) {
  memcpy(S.bx, bx, sizeof(bx)); memcpy(S.by, by, sizeof(by));
  memcpy(S.ix, ix, sizeof(ix)); memcpy(S.iy, iy, sizeof(iy));
  memcpy(S.iq, iq, sizeof(iq)); memcpy(S.wrapped, wrapped, sizeof(wrapped));
  memcpy(S.repel, repelT, sizeof(repelT));
  S.nCont = nCont; memcpy(S.ci, ci, nCont); memcpy(S.cj, cj, nCont);
  S.nPair = 0;
  for (int a = 0; a < NI; a++)
    for (int b = a + 1; b < NI; b++)
      if (iq[a] != iq[b] && pairCnt[a][b] >= 10 && S.nPair < NPAIR_MAX) { S.pa[S.nPair] = a; S.pb[S.nPair] = b; S.nPair++; }
  S.kT = P.kT + ctl.heat; S.eps = P.eps; S.E = P.E; S.qs = qs;
  S.state = state; S.phase = autopilotPhase();
  S.crossings = crossings; S.current = current;
}
