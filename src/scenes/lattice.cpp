// Scene: protein folding on a grid (the HP model). A 20-residue chain lives on a square lattice;
// H (water-avoiding) residues gain energy -1 for every H-H contact that is not along the chain.
// Monte Carlo moves (end flips, corner flips, crankshafts) with Metropolis acceptance at
// temperature T. Cooling anneals it into a compact H core; heating melts it.
#include "../scene.h"
#include "../gfx.h"
#include <stdio.h>

namespace {
const char* SEQ = "HPHPPHHPHPPHPHHPPHPH";          // classic 20-mer, best energy -9
const int NR = 20, GW = 21, GH = 20;
const float CELL = 6.f, OX = 3.f, OY = 4.f;         // lattice spacing and origin in world px
const int TARGET = -7;                              // counts as folded
enum { PH_ANNEAL, PH_HOLD, PH_MELT };
enum { EV_FOLDED = 1, EV_BEST, EV_MELTED, EV_CONTACT };

int8_t gx[NR], gy[NR];
uint8_t occ[GW * GH];                               // residue index + 1, 0 = empty
bool isH[NR];
float T = 2.f, tug = 0.f;
int E = 0, best = 0;
uint8_t phase = PH_ANNEAL; float phaseT = 0.f;
bool folded = false;
uint32_t rng = 9, accepted = 0;

struct View {
  int8_t gx[NR], gy[NR];
  uint8_t nC, ca[16], cb[16];                       // H-H contacts
  float T, tug;
  int8_t E, best;
  uint8_t phase, folded;
};

inline bool freeCell(int x, int y) { return x >= 0 && y >= 0 && x < GW && y < GH && !occ[y * GW + x]; }
inline bool adj(int a, int b) { return abs(gx[a] - gx[b]) + abs(gy[a] - gy[b]) == 1; }

int energy() {
  int e = 0;
  for (int i = 0; i < NR; i++) if (isH[i]) for (int j = i + 3; j < NR; j += 2) if (isH[j] && adj(i, j)) e--;
  return e;   // contacts on a square lattice are always an odd number of steps apart
}

void enter(uint8_t p) { phase = p; phaseT = 0.f; }

void reset() {
  rng ^= simRandom() | 1;
  memset(occ, 0, sizeof occ);
  for (int i = 0; i < NR; i++) {            // a zigzag stretched across the middle
    gx[i] = 0 + i; gy[i] = 9 + (i & 1);
    if (gx[i] >= GW) gx[i] = GW - 1;
    occ[gy[i] * GW + gx[i]] = i + 1; isH[i] = SEQ[i] == 'H';
  }
  E = energy(); best = E; T = 2.f; folded = false;
  enter(PH_ANNEAL);
}

void autopilot(float dt) {
  if (ctl.forcePhase >= 0) { enter((uint8_t)(ctl.forcePhase % 3)); ctl.forcePhase = -1; }
  float tT = T;
  if (ctl.autopilot) {
    phaseT += dt;
    switch (phase) {
      case PH_ANNEAL: tT = fmaxf(0.3f, 1.6f - phaseT * 0.06f); if ((folded && phaseT > 8.f) || phaseT > 32.f) enter(PH_HOLD); break;
      case PH_HOLD: tT = 0.3f; if (phaseT > 7.f) enter(PH_MELT); break;
      default: tT = 2.6f; if (phaseT > 7.f) { enter(PH_ANNEAL); best = E; } break;
    }
  }
  float r = fminf(1.f, 1.3f * dt);
  T = easeTo(T, tT, r);
  tug = easeTo(tug, tiltDrive(), r);
}

// Try to move residue i to (nx, ny); for crankshafts also residue j to (mx, my).
bool tryMove(int i, int nx, int ny, int j = -1, int mx = 0, int my = 0) {
  int ox = gx[i], oy = gy[i], ojx = j >= 0 ? gx[j] : 0, ojy = j >= 0 ? gy[j] : 0;
  occ[oy * GW + ox] = 0; if (j >= 0) occ[ojy * GW + ojx] = 0;
  if (!freeCell(nx, ny) || (j >= 0 && (!freeCell(mx, my) || (mx == nx && my == ny)))) {
    occ[oy * GW + ox] = i + 1; if (j >= 0) occ[ojy * GW + ojx] = j + 1; return false;
  }
  gx[i] = nx; gy[i] = ny; if (j >= 0) { gx[j] = mx; gy[j] = my; }
  int e2 = energy();
  float Teff = fmaxf(0.05f, T + ctl.heat * 0.5f);
  float dE = (float)(e2 - E);
  // Tilt tugs the last residue sideways (an extra energy term, like optical tweezers).
  dE -= tug * 0.8f * ((i == NR - 1 ? nx - ox : 0) + (j == NR - 1 ? mx - ojx : 0));
  if (dE <= 0.f || frand(rng) < simExpNeg(dE / Teff)) {
    occ[ny * GW + nx] = i + 1; if (j >= 0) occ[my * GW + mx] = j + 1;
    E = e2; accepted++; return true;
  }
  gx[i] = ox; gy[i] = oy; if (j >= 0) { gx[j] = ojx; gy[j] = ojy; }
  occ[oy * GW + ox] = i + 1; if (j >= 0) occ[ojy * GW + ojx] = j + 1;
  return false;
}

void mcStep() {
  static const int DX[4] = {1, -1, 0, 0}, DY[4] = {0, 0, 1, -1};
  int i = xorshift(rng) % NR;
  if (i == 0 || i == NR - 1) {              // end move: swing around its neighbour
    int n = i == 0 ? 1 : NR - 2, d = xorshift(rng) & 3;
    tryMove(i, gx[n] + DX[d], gy[n] + DY[d]);
    return;
  }
  int ax = gx[i - 1], ay = gy[i - 1], bx = gx[i + 1], by = gy[i + 1];
  if (ax != bx && ay != by) {               // corner flip
    int cx = ax + bx - gx[i], cy = ay + by - gy[i];
    tryMove(i, cx, cy);
  } else if (i + 2 < NR && (xorshift(rng) & 1)) {   // crankshaft: i, i+1 form a U with i-1, i+2
    int j = i + 1, k = i + 2;
    if (abs(gx[i - 1] - gx[k]) + abs(gy[i - 1] - gy[k]) == 1) {
      int vx = gx[i] - gx[i - 1], vy = gy[i] - gy[i - 1];
      tryMove(i, gx[i - 1] - vx, gy[i - 1] - vy, j, gx[k] - vx, gy[k] - vy);
    }
  }
}

HOT void step(float dt) {
  autopilot(dt);
  int before = E;
  for (int k = 0; k < 40; k++) mcStep();
  if (E < best) { best = E; if (E <= -4) pushEvent(EV_BEST, (int8_t)E, 0, 0); }
  if (E < before) pushEvent(EV_CONTACT, 0, 0, 0);
  if (!folded && E <= TARGET) { folded = true; pushEvent(EV_FOLDED, 0, 0, 0); }
  if (folded && E >= -3) { folded = false; pushEvent(EV_MELTED, 0, 0, 0); }
}

void publish(void* v) {
  View& V = *(View*)v;
  memcpy(V.gx, gx, NR); memcpy(V.gy, gy, NR);
  V.nC = 0;
  for (int i = 0; i < NR; i++) if (isH[i]) for (int j = i + 3; j < NR; j += 2)
    if (isH[j] && adj(i, j) && V.nC < 16) { V.ca[V.nC] = i; V.cb[V.nC] = j; V.nC++; }
  V.T = T + ctl.heat * 0.5f; V.tug = tug; V.E = (int8_t)E; V.best = (int8_t)best; V.phase = phase; V.folded = folded;
}

// ---- drawing ---------------------------------------------------------------------------------------
float px[NR], py[NR];                       // displayed positions glide toward the lattice sites
int foldF = 99, meltF = 99, jit = 0;
uint32_t vframe = 0, jr = 77;
bool first = true;
void enterV() { first = true; foldF = meltF = 99; }

void draw(const ViewHeader& h, const void* view, bool adv) {
  const View& V = *(const View*)view;
  float cx = 0, cy = 0;
  for (int i = 0; i < NR; i++) { float tx = OX + V.gx[i] * CELL, ty = OY + V.gy[i] * CELL; if (first) { px[i] = tx; py[i] = ty; } cx += tx; cy += ty; }
  first = false; cx /= NR; cy /= NR;
  if (adv) {
    vframe++;
    Event e;
    while (popEvent(e)) {
      if (e.type == EV_FOLDED) { foldF = 0; jit = 16; sparkBurst(cx, cy, 14, 3.f, SPARKY); ledFlash(TEAL, 6); if (!camZoomRecent()) camZoomNow(); }
      else if (e.type == EV_MELTED) { meltF = 0; sparkImplode(cx, cy, 10, 30.f, COLD); }
      else if (e.type == EV_BEST) sparkBurst(cx, cy, 5, 1.5f, WHITE, 0.8f);
    }
    for (int i = 0; i < NR; i++) { px[i] = easeTo(px[i], OX + V.gx[i] * CELL, 0.35f); py[i] = easeTo(py[i], OY + V.gy[i] * CELL, 0.35f); }
    if (foldF < 99) foldF++;
    if (meltF < 99) meltF++;
    if (jit) jit--;
    sparksAdvance();
    camDirect(cx, cy, false, 2.0f);
  }
  const float Z = camZ;
  gfxBackground(V.T / 2.6f);
  // Faint lattice points.
  for (int gyy = 0; gyy < GH; gyy++) for (int gxx = 0; gxx < GW; gxx++)
    blendPx((int)camXs(OX + gxx * CELL), (int)camYs(OY + gyy * CELL), {90, 100, 130}, 0.35f);
  float q = clampf(-V.E / 9.f, 0.f, 1.f);
  C3 cc = stateColour(q);
  float sx[NR], sy[NR];
  for (int i = 0; i < NR; i++) {
    float j = jit ? frands(jr) * 1.2f : 0.f;
    sx[i] = camXs(px[i]) + j * Z; sy[i] = camYs(py[i]) + j * Z;
  }
  // H core glow: warm halo behind H residues that have contacts.
  uint8_t nc[NR] = {0};
  for (int k = 0; k < V.nC; k++) { nc[V.ca[k]]++; nc[V.cb[k]]++; }
  for (int i = 0; i < NR; i++) if (nc[i]) disc(sx[i], sy[i], (3.f + nc[i]) * Z, {255, 170, 60}, 0.12f * nc[i]);
  for (int i = 0; i + 1 < NR; i++) thick(sx[i], sy[i], sx[i + 1], sy[i + 1], 1.3f * Z, mulC(cc, 0.7f));
  for (int k = 0; k < V.nC; k++) {          // H-H contacts blink
    int a = V.ca[k], b = V.cb[k];
    bool on = ((vframe + a * 3 + b * 7) / 5) & 1;
    line(sx[a], sy[a], sx[b], sy[b], PALE, on ? 1.f : 0.35f);
  }
  for (int i = 0; i < NR; i++) {
    bool hres = SEQ[i] == 'H';
    C3 c = hres ? C3{205, 110, 40} : C3{140, 200, 245};
    if (foldF < 7) c = lerpC(c, WHITE, 1.f - foldF / 7.f);
    float r = (hres ? 2.3f : 1.8f) * Z;
    disc(sx[i], sy[i], r + 0.6f * Z, mulC(cc, 0.35f));
    disc(sx[i], sy[i], r, c);
    if (Z > 1.4f) disc(sx[i] - r * 0.35f, sy[i] - r * 0.35f, r * 0.3f, lerpC(c, WHITE, 0.6f), clampf((Z - 1.4f) / 0.6f, 0, 1));
  }
  if (foldF < 16) { float t = foldF / 15.f; ring(camXs(cx), camYs(cy), (34.f - 22.f * (1 - (1 - t) * (1 - t))) * Z, WHITE, 1.f - 0.5f * t); }
  sparksDraw(false, false);
  gfxGauges(V.T / 2.6f, q, V.tug, h.paused, h.autopilot);
  ledSet(cc);
}

const char* const PH[] = {"anneal", "hold", "melt"};
int debug(const void* view, char* b, int n) {
  const View& V = *(const View*)view;
  return snprintf(b, n, "phase=%s T=%.2f E=%d best=%d contacts=%d folded=%d tug=%+.2f", PH[V.phase % 3], V.T, V.E, V.best, V.nC, V.folded, V.tug);
}
}  // namespace

extern const Scene sceneLattice = {"lattice", 60.f, reset, step, publish, sizeof(View), enterV, draw, debug};
