// Wordless drawing of the folding chain + ions, and the scene registration.
#include "molecule.h"
#include "../gfx.h"
#include <stdio.h>

static uint32_t rrng = 0x1234567;
static uint32_t vframe = 0;
static float dashX[16];
static float trailX[NI][7], trailY[NI][7];
static uint8_t trailN[NI];
static int foldF = 99, unfoldF = 99;
static float jitX[NB], jitY[NB];

// Chain centre and radius of gyration, in world pixels.
static void chainCentre(const MolView& s, float& cx, float& cy, float& rg) {
  cx = cy = 0;
  for (int i = 0; i < NB; i++) { cx += s.bx[i]; cy += s.by[i]; }
  cx /= NB; cy /= NB;
  float r2 = 0;
  for (int i = 0; i < NB; i++) { float dx = s.bx[i] - cx, dy = s.by[i] - cy; r2 += dx * dx + dy * dy; }
  rg = sqrtf(r2 / NB) * SCALE;
  cx *= SCALE; cy *= SCALE;
}

void moleculeEnter() {
  memset(trailN, 0, sizeof(trailN));
  foldF = unfoldF = 99;
  for (int i = 0; i < 16; i++) dashX[i] = (i * 53) % 128;
  for (int i = 0; i < NB; i++) jitX[i] = jitY[i] = 0;
}

static void handleEvents(const MolView& s) {
  Event e;
  while (popEvent(e)) {
    float x = e.x * SCALE, y = e.y * SCALE;
    switch (e.type) {
      case EV_FOLD: {                  // heat released: yellow-white burst outward, and a close-up
        foldF = 0;
        if (!camZoomRecent()) camZoomNow();
        float cx, cy, rg; chainCentre(s, cx, cy, rg);
        for (int i = 0; i < 14; i++) {
          float ang = i * 6.2831853f / 14 + frand(rrng) * 0.4f, sp = 2.4f + frand(rrng) * 1.6f;
          float ca = cosf(ang), sa = sinf(ang);
          sparkSpawn(cx + ca * rg * 0.6f, cy + sa * rg * 0.6f, ca * sp, sa * sp, (i & 1) ? SPARKY : WHITE);
        }
      } break;
      case EV_UNFOLD: {                // heat absorbed: blue sparks rush inward
        unfoldF = 0;
        float cx, cy, rg; chainCentre(s, cx, cy, rg);
        sparkImplode(cx, cy, 10, 27.f, COLD);
      } break;
      case EV_PAIR_ON:
        for (int i = 0; i < 4; i++) { float ang = i * 1.5708f + 0.785f; sparkSpawn(x, y, cosf(ang) * 1.3f, sinf(ang) * 1.3f, WHITE, 0.9f); }
        break;
      case EV_PAIR_OFF:
        for (int i = 0; i < 6; i++) { float ang = frand(rrng) * 6.2831853f, sp = 0.4f + frand(rrng) * 0.6f; sparkSpawn(x, y, cosf(ang) * sp, sinf(ang) * sp, GREY, 0.7f); }
        break;
      case EV_CROSS: {                 // burst at the edge the ion enters from, spraying along its travel
        float ex = e.dir > 0 ? 1.f : 126.f;
        for (int i = 0; i < 3; i++) sparkSpawn(ex, y, e.dir * (1.2f + frand(rrng) * 1.2f), frands(rrng), SPARKY);
        ledFlash({255, 210, 0}, 4);
      } break;
    }
  }
}

static void advance(const MolView& s) {
  vframe++;
  for (auto& d : dashX) d = wrapf(d + s.E * 0.5f, 128.f);
  for (int k = 0; k < NI; k++) {
    float x = s.ix[k] * SCALE, y = s.iy[k] * SCALE;
    if (s.wrapped[k] || (trailN[k] && fabsf(x - trailX[k][0]) > 64.f)) trailN[k] = 0;   // break the trail at the wrap
    for (int j = 6; j > 0; j--) { trailX[k][j] = trailX[k][j - 1]; trailY[k][j] = trailY[k][j - 1]; }
    trailX[k][0] = x; trailY[k][0] = y;
    if (trailN[k] < 7) trailN[k]++;
  }
  sparksAdvance();
  if (foldF < 99) foldF++;
  if (unfoldF < 99) unfoldF++;
  for (int i = 0; i < NB; i++) {
    jitX[i] = foldF < 18 ? frands(rrng) * 1.5f : 0.f;
    jitY[i] = foldF < 18 ? frands(rrng) * 1.5f : 0.f;
  }
  float cx, cy, rg; chainCentre(s, cx, cy, rg);
  camDirect(cx, cy);
}

void moleculeDraw(const ViewHeader& h, const void* view, bool advanced) {
  const MolView& s = *(const MolView*)view;
  if (advanced) { handleEvents(s); advance(s); }
  const float Z = camZ;

  gfxBackground(s.kT / 7.f);

  // Voltage: drifting dashes and electrode strips (red on +, blue on -), fixed on screen.
  float ae = fabsf(s.E) / 3.f;
  for (int i = 0; i < 16; i++) {
    int y = 4 + (i * 15) / 2 % SIM_H;
    for (int k = 0; k < 3; k++) blendPx(((int)dashX[i] + k) & 127, y, WHITE, 0.06f + 0.12f * ae);
  }
  if (ae > 0.01f) {
    C3 left = s.E > 0 ? RED : BLUE, right = s.E > 0 ? BLUE : RED;
    for (int y = 0; y < SIM_H; y++) {
      blendPx(0, y, left, ae); blendPx(1, y, left, ae * 0.6f);
      blendPx(127, y, right, ae); blendPx(126, y, right, ae * 0.6f);
    }
  }

  // Ion trails (fading, broken at the x wrap).
  for (int k = 0; k < NI; k++) {
    C3 c = s.iq[k] > 0 ? ION_P : ION_N;
    for (int j = 0; j + 1 < trailN[k]; j++) {
      if (fabsf(trailX[k][j] - trailX[k][j + 1]) > 64.f) break;
      float x0 = camXw(trailX[k][j]), x1 = camXw(trailX[k][j + 1]);
      if (fabsf(x0 - x1) > 64.f * Z) break;
      line(x0, camYs(trailY[k][j]), x1, camYs(trailY[k][j + 1]), c, 0.45f * (1.f - j / 6.f));
    }
  }

  // Bonded ion pairs: blinking link + halo.
  for (int p = 0; p < s.nPair; p++) {
    int a = s.pa[p], b = s.pb[p];
    float dx = minImg(s.ix[b] - s.ix[a], WW);
    float ax = camXw(s.ix[a] * SCALE), ay = camYs(s.iy[a] * SCALE);
    float bxp = ax + dx * SCALE * Z, byp = camYs(s.iy[b] * SCALE);
    bool on = ((vframe + a * 3 + b * 5) / 5) & 1;
    float al = on ? 0.95f : 0.3f;
    line(ax, ay, bxp, byp, WHITE, al);
    ring((ax + bxp) * 0.5f, (ay + byp) * 0.5f, 4.6f * Z, PALE, al * 0.8f);
  }

  // Chain.
  C3 cc = stateColour(s.qs);
  float sx[NB], sy[NB];
  for (int i = 0; i < NB; i++) { sx[i] = camXs(s.bx[i] * SCALE) + jitX[i] * Z; sy[i] = camYs(s.by[i] * SCALE) + jitY[i] * Z; }
  C3 bondC = mulC(cc, 0.5f);
  for (int i = 0; i < NB - 1; i++) {
    if (Z > 1.3f) thick(sx[i], sy[i], sx[i + 1], sy[i + 1], 0.8f * Z, bondC);
    else line(sx[i], sy[i], sx[i + 1], sy[i + 1], bondC, 1.f);
  }
  float swell = unfoldF < 24 ? 1.4f * sinf(3.14159f * unfoldF / 24.f) : 0.f;
  C3 beadC = foldF < 7 ? lerpC(cc, WHITE, 1.f - foldF / 7.f) : cc;
  C3 outline = mulC(cc, 0.22f);
  for (int i = 0; i < NB; i++) disc(sx[i], sy[i], (2.7f + swell) * Z, outline);
  for (int i = 0; i < NB; i++) disc(sx[i], sy[i], (2.f + swell) * Z, beadC);
  if (Z > 1.4f) {                       // close-up: a glossy highlight makes the beads read as balls
    float ha = clampf((Z - 1.4f) / 0.7f, 0.f, 1.f), hr = (2.f + swell) * Z;
    C3 hc = lerpC(beadC, WHITE, 0.55f);
    for (int i = 0; i < NB; i++) disc(sx[i] - hr * 0.35f, sy[i] - hr * 0.35f, hr * 0.32f, hc, ha);
  }
  // Contacts on top of the beads: pale yellow, blinking per pair, brighter when stickier.
  float ca = clampf(s.eps / 12.f, 0.12f, 1.f) * 0.85f;
  for (int n = 0; n < s.nCont; n++) {
    int i = s.ci[n], j = s.cj[n];
    if ((((vframe + i * 7 + j * 13) / 6) & 1) == 0) continue;
    line(sx[i], sy[i], sx[j], sy[j], PALE, ca);
  }

  // Ions (violet tint + fading ring while repelling).
  for (int k = 0; k < NI; k++) {
    float x = camXw(s.ix[k] * SCALE), y = camYs(s.iy[k] * SCALE);
    C3 c = s.iq[k] > 0 ? ION_P : ION_N;
    float rp = s.repel[k] / 10.f;
    if (rp > 0) { c = lerpC(c, VIOLET, rp); ring(x, y, 4.f * Z, VIOLET, rp); }
    disc(x, y, 2.f * Z, c);
    if (Z > 1.4f) disc(x - 0.7f * Z, y - 0.7f * Z, 0.6f * Z, lerpC(c, WHITE, 0.5f), clampf((Z - 1.4f) / 0.7f, 0.f, 1.f));
  }

  // Fold clamp: white ring shrinking onto the chain with 4 clamp ticks.
  if (foldF < 16) {
    float cx, cy, rg; chainCentre(s, cx, cy, rg);
    cx = camXs(cx); cy = camYs(cy); rg *= Z;
    float t = foldF / 15.f, e = 1.f - (1.f - t) * (1.f - t);
    float R0 = rg + 16.f * Z, R1 = rg + 3.f * Z;
    float R = R0 + (R1 - R0) * e;
    float al = 1.f - 0.5f * t;
    ring(cx, cy, R, WHITE, al);
    int tick = (int)(3.f * Z);
    for (int q = 0; q < 4; q++) {
      float ang = 0.785f + q * 1.5708f, ca2 = cosf(ang), sa2 = sinf(ang);
      for (int d = 0; d < tick; d++) {
        int px = (int)floorf(cx + ca2 * (R - d)), py = (int)floorf(cy + sa2 * (R - d));
        blendPx(px, py, WHITE, al); blendPx(px + 1, py, WHITE, al * 0.6f);
      }
    }
  }

  sparksDraw(true, false);
  gfxGauges(s.kT / 7.f, s.eps / 12.f, s.E / 3.f, h.paused, h.autopilot);
  ledSet(cc);
}

// ---- scene glue ------------------------------------------------------------------------------------
static void molReset() { physicsReset(); autopilotReset(); }
static void molStep(float dt) { autopilotUpdate(dt, physicsState()); physicsFrame(); }
static void molPublish(void* v) { physicsPublish(*(MolView*)v); }
static const char* const PHASE_NAME[] = {"fold", "unfold", "flow", "freeze"};
static const char* const STATE_NAME[] = {"LOOSE", "FOLDED", "UNFOLDED"};
static int molDebug(const void* view, char* b, int n) {
  const MolView& s = *(const MolView*)view;
  return snprintf(b, n, "phase=%s kT=%.2f eps=%.1f E=%+.2f contacts=%d state=%s pairs=%d crossings=%ld I=%+ld",
                  PHASE_NAME[s.phase & 3], s.kT, s.eps, s.E, s.nCont, STATE_NAME[s.state % 3], s.nPair,
                  (long)s.crossings, (long)s.current);
}

extern const Scene sceneMolecule = {"molecule", 80.f, molReset, molStep, molPublish, sizeof(MolView),
                                    moleculeEnter, moleculeDraw, molDebug};
