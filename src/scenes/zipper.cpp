// Scene: a DNA zipper. Two bead strands joined by weak rungs (G-C pairs a bit stronger than A-T).
// Neighbouring intact rungs stack and help each other, so heat frays the free end first and then
// the whole duplex melts; cooling zips it back. A helicase ring then runs along one strand,
// pulling it through and prising the other away — a travelling bubble. Tilt pulls on the free
// end of the lower strand (force unzipping).
#include "../scene.h"
#include "../gfx.h"
#include <stdio.h>

namespace {
const int NBP = 18;
const float SP = 6.f, RUNG = 12.f;          // backbone spacing, rung rest length
const float YA = 56.f, YB = 68.f, X0 = 12.f;
const float DT = 0.05f; const int SUB = 8;
enum { PH_ANNEAL, PH_MELT, PH_COOL, PH_HELICASE };
enum { EV_BREAK = 1, EV_FORM, EV_ZIPPED, EV_MELTED, EV_ATP };

float ax[NBP], ay[NBP], bx[NBP], by[NBP];
uint8_t intact[NBP], gc[NBP];
float kT = 0.3f, pull = 0.f;
float ringX = -20.f; bool ringOn = false; float ringY = YA, atpT = 0.f;
uint8_t phase = PH_ANNEAL; float phaseT = 0.f;
bool zippedAll = true, meltedAll = false;
uint32_t rng = 3;

struct View {
  float ax[NBP], ay[NBP], bx[NBP], by[NBP];
  uint8_t intact[NBP], gc[NBP];
  float kT, pull, ringX, ringY, frac;
  uint8_t ringOn, phase;
};

void enter(uint8_t p) {
  phase = p; phaseT = 0.f;
  if (p == PH_HELICASE) { ringOn = true; ringX = X0 - 8.f; ringY = YA; }
}

void reset() {
  rng ^= simRandom() | 1;
  for (int i = 0; i < NBP; i++) {
    ax[i] = bx[i] = X0 + i * SP; ay[i] = YA; by[i] = YB; intact[i] = 1;
    gc[i] = (xorshift(rng) & 1);
  }
  kT = 0.3f; ringOn = false; ringX = -20.f; zippedAll = true; meltedAll = false;
  enter(PH_ANNEAL);
}

void autopilot(float dt) {
  if (ctl.forcePhase >= 0) { enter((uint8_t)(ctl.forcePhase % 4)); ctl.forcePhase = -1; }
  float tk = kT;
  if (ctl.autopilot) {
    phaseT += dt;
    switch (phase) {
      case PH_ANNEAL: tk = 0.3f; if (phaseT > 6.f) enter(PH_MELT); break;
      case PH_MELT: tk = fminf(3.2f, 0.3f + phaseT * 0.25f); if (meltedAll || phaseT > 14.f) enter(PH_COOL); break;
      case PH_COOL: tk = 0.25f; if ((zippedAll && phaseT > 5.f) || phaseT > 18.f) enter(PH_HELICASE); break;
      default: tk = 0.3f; if (!ringOn && phaseT > 4.f) enter(PH_ANNEAL); break;
    }
  }
  float r = fminf(1.f, 1.3f * dt);
  kT = easeTo(kT, tk, r);
  pull = easeTo(pull, -tiltDrive(), r);       // tilt pulls the lower strand's free end
  if (ringOn) {
    ringX += 7.f * dt;                        // ~7 px/s along strand A
    atpT += dt;
    if (atpT > 0.35f) { atpT = 0.f; pushEvent(EV_ATP, 0, ringX, ringY); }
    if (ringX > X0 + NBP * SP + 8.f) ringOn = false;
  }
}

inline void spring(float& x1, float& y1, float& x2, float& y2, float r0, float k, float* f1x, float* f1y, float* f2x, float* f2y) {
  float dx = x2 - x1, dy = y2 - y1, r = sqrtf(dx * dx + dy * dy) + 1e-4f, f = k * (r - r0) / r;
  *f1x += f * dx; *f1y += f * dy; *f2x -= f * dx; *f2y -= f * dy;
}

HOT void step(float dt) {
  autopilot(dt);
  float T = kT + ctl.heat * 0.5f, sg = sqrtf(2.f * T * DT);
  float fax[NBP], fay[NBP], fbx[NBP], fby[NBP];
  for (int s = 0; s < SUB; s++) {
    memset(fax, 0, sizeof fax); memset(fay, 0, sizeof fay); memset(fbx, 0, sizeof fbx); memset(fby, 0, sizeof fby);
    for (int i = 0; i + 1 < NBP; i++) {
      spring(ax[i], ay[i], ax[i + 1], ay[i + 1], SP, 6.f, &fax[i], &fay[i], &fax[i + 1], &fay[i + 1]);
      spring(bx[i], by[i], bx[i + 1], by[i + 1], SP, 6.f, &fbx[i], &fby[i], &fbx[i + 1], &fby[i + 1]);
    }
    for (int i = 0; i + 2 < NBP; i++) {     // stiffness
      spring(ax[i], ay[i], ax[i + 2], ay[i + 2], 2 * SP, 1.2f, &fax[i], &fay[i], &fax[i + 2], &fay[i + 2]);
      spring(bx[i], by[i], bx[i + 2], by[i + 2], 2 * SP, 1.2f, &fbx[i], &fby[i], &fbx[i + 2], &fby[i + 2]);
    }
    for (int i = 0; i < NBP; i++) {
      if (intact[i]) {                        // rung: stronger for G-C, stacked by intact neighbours
        int nb = (i > 0 && intact[i - 1]) + (i + 1 < NBP && intact[i + 1]);
        float k = (gc[i] ? 1.5f : 1.0f) * (0.6f + 0.5f * nb);
        spring(ax[i], ay[i], bx[i], by[i], RUNG, k, &fax[i], &fay[i], &fbx[i], &fby[i]);
      } else {
        // Unpaired partners: a weak search pull when cool, pushed apart when hot (entropy wins).
        float a = 0.3f * (1.f - (kT + ctl.heat * 0.5f) / 1.4f);
        float dx = bx[i] - ax[i], dy = by[i] - ay[i], r = sqrtf(dx * dx + dy * dy) + 1e-4f;
        if (r < 34.f) { float f = clampf(a, -0.4f, 0.3f) * (r - RUNG) / r; if (a < 0) f = a * 2.f / r; fax[i] += f * dx; fay[i] += f * dy; fbx[i] -= f * dx; fby[i] -= f * dy; }
      }
      for (int j = 0; j < NBP; j++) {         // strands don't pass through each other
        float dx = bx[j] - ax[i], dy = by[j] - ay[i], r2 = dx * dx + dy * dy;
        if (r2 < 49.f) { float r = sqrtf(r2) + 1e-4f, f = -3.f * (7.f - r) / r; fax[i] += f * dx; fay[i] += f * dy; fbx[j] -= f * dx; fby[j] -= f * dy; }
      }
    }
    // Ends of both strands are anchored loosely at the left.
    fax[0] += (X0 - ax[0]) * 4.f; fay[0] += (YA - ay[0]) * 4.f;
    fbx[0] += (X0 - bx[0]) * 4.f; fby[0] += (YB - by[0]) * 4.f;
    fby[NBP - 1] += pull * 6.f;               // force unzipping from the free end
    if (ringOn) {
      // The ring threads strand A through its middle and shoves strand B out of the way.
      float sy = 0; int n = 0;
      for (int i = 0; i < NBP; i++) if (fabsf(ax[i] - ringX) < 7.f) { fay[i] += (ringY - ay[i]) * 3.f; sy += ay[i]; n++; }
      if (n) ringY = easeTo(ringY, sy / n, 0.05f);
      for (int j = 0; j < NBP; j++) {
        float dx = bx[j] - ringX, dy = by[j] - ringY, r2 = dx * dx + dy * dy;
        if (r2 < 144.f) { float r = sqrtf(r2) + 1e-4f, f = 6.f * (12.f - r) / r; fbx[j] += f * dx; fby[j] += f * dy; }
      }
    }
    for (int i = 0; i < NBP; i++) {
      ax[i] = clampf(ax[i] + clampf(fax[i], -40, 40) * DT + sg * simGauss(rng), 4.f, 124.f);
      ay[i] = clampf(ay[i] + clampf(fay[i], -40, 40) * DT + sg * simGauss(rng), 4.f, 120.f);
      bx[i] = clampf(bx[i] + clampf(fbx[i], -40, 40) * DT + sg * simGauss(rng), 4.f, 124.f);
      by[i] = clampf(by[i] + clampf(fby[i], -40, 40) * DT + sg * simGauss(rng), 4.f, 120.f);
    }
  }
  // Rungs break when stretched; re-form when the bases come back close enough.
  int n = 0;
  for (int i = 0; i < NBP; i++) {
    float dx = bx[i] - ax[i], dy = by[i] - ay[i], r2 = dx * dx + dy * dy;
    bool ringHere = ringOn && fabsf(ax[i] - ringX) < 7.f;
    int nb = (i > 0 && intact[i - 1]) + (i + 1 < NBP && intact[i + 1]);
    float Eb = (gc[i] ? 2.0f : 1.4f) * (1.f + 0.6f * nb);           // stacking: neighbours hold it
    bool thermal = frand(rng) < 0.08f * simExpNeg(Eb / fmaxf(0.05f, kT + ctl.heat * 0.5f));
    if (intact[i] && (r2 > 17.f * 17.f || ringHere || thermal)) { intact[i] = 0; pushEvent(EV_BREAK, 0, (ax[i] + bx[i]) * 0.5f, (ay[i] + by[i]) * 0.5f); }
    else if (!intact[i] && !ringHere && r2 < 13.5f * 13.5f && dy > 6.f && frand(rng) < 0.25f) { intact[i] = 1; pushEvent(EV_FORM, 0, (ax[i] + bx[i]) * 0.5f, (ay[i] + by[i]) * 0.5f); }
    n += intact[i];
  }
  if (!zippedAll && n == NBP) { zippedAll = true; pushEvent(EV_ZIPPED, 0, ax[NBP / 2], (ay[NBP / 2] + by[NBP / 2]) * 0.5f); }
  if (n < NBP - 2) zippedAll = false;
  if (!meltedAll && n <= 3) { meltedAll = true; pushEvent(EV_MELTED, 0, ax[NBP / 2], (ay[NBP / 2] + by[NBP / 2]) * 0.5f); }
  if (n > 8) meltedAll = false;
}

void publish(void* v) {
  View& V = *(View*)v;
  memcpy(V.ax, ax, sizeof ax); memcpy(V.ay, ay, sizeof ay); memcpy(V.bx, bx, sizeof bx); memcpy(V.by, by, sizeof by);
  memcpy(V.intact, intact, NBP); memcpy(V.gc, gc, NBP);
  int n = 0; for (int i = 0; i < NBP; i++) n += intact[i];
  V.kT = kT + ctl.heat * 0.5f; V.pull = pull; V.ringX = ringX; V.ringY = ringY; V.frac = (float)n / NBP; V.ringOn = ringOn; V.phase = phase;
}

// ---- drawing ---------------------------------------------------------------------------------------
float pairQ[NBP];                           // smoothed "paired" per base, for strand colour
int zipF = 99;
float zipX = 64, zipY = 62, ringSpin = 0.f;
uint32_t vframe = 0;
void enterV() { for (auto& q : pairQ) q = 1.f; zipF = 99; }

void draw(const ViewHeader& h, const void* view, bool adv) {
  const View& V = *(const View*)view;
  if (adv) {
    vframe++;
    Event e;
    while (popEvent(e)) {
      switch (e.type) {
        case EV_BREAK: sparkBurst(e.x, e.y, 3, 0.7f, GREY, 0.6f); break;
        case EV_FORM: sparkBurst(e.x, e.y, 2, 0.9f, WHITE, 0.7f); break;
        case EV_ZIPPED: zipF = 0; zipX = e.x; zipY = e.y; sparkBurst(e.x, e.y, 14, 3.f, SPARKY); ledFlash(TEAL, 6); if (!camZoomRecent()) camZoomNow(); break;
        case EV_MELTED: sparkImplode(e.x, e.y, 10, 28.f, COLD); break;
        case EV_ATP: sparkSpawn(e.x, e.y - 7.f, frands(vframe) * 0.6f, -1.3f, {255, 230, 80}, 0.8f); break;
      }
    }
    for (int i = 0; i < NBP; i++) pairQ[i] = easeTo(pairQ[i], V.intact[i] ? 1.f : 0.f, 0.15f);
    if (zipF < 99) zipF++;
    if (V.ringOn) ringSpin += 0.3f;
    sparksAdvance();
    float fx = V.ringOn ? V.ringX : 0.f, fy = 62.f;
    if (!V.ringOn) {                          // focus: the fraying front (first broken rung from the free end)
      int k = NBP - 1; while (k > 0 && !V.intact[k]) k--;
      fx = V.ax[k]; fy = (V.ay[k] + V.by[k]) * 0.5f;
    }
    camDirect(fx, fy, false, 2.2f);
  }
  const float Z = camZ;
  gfxBackground(V.kT / 3.2f);
  float sax[NBP], say[NBP], sbx[NBP], sby[NBP];
  for (int i = 0; i < NBP; i++) { sax[i] = camXs(V.ax[i]); say[i] = camYs(V.ay[i]); sbx[i] = camXs(V.bx[i]); sby[i] = camYs(V.by[i]); }
  // Rungs: blinking bars (G-C teal, A-T amber); broken bases show a short stub toward the partner.
  for (int i = 0; i < NBP; i++) {
    C3 c = V.gc[i] ? TEAL : AMBER;
    if (V.intact[i]) {
      bool on = ((vframe + i * 5) / 4) & 1;
      float mx = (sax[i] + sbx[i]) * 0.5f, my = (say[i] + sby[i]) * 0.5f;
      line(sax[i], say[i], mx, my, c, on ? 1.f : 0.55f);
      line(mx, my, sbx[i], sby[i], lerpC(c, WHITE, 0.3f), on ? 1.f : 0.55f);
      if (V.gc[i] && Z > 1.4f) line(sax[i] + Z, say[i], sbx[i] + Z, sby[i], c, 0.5f);   // the extra G-C bond
    } else {
      float dx = sbx[i] - sax[i], dy = sby[i] - say[i], m = sqrtf(dx * dx + dy * dy) + 1e-3f;
      float st = 3.f * Z;
      line(sax[i], say[i], sax[i] + dx / m * st, say[i] + dy / m * st, c, 0.8f);
      line(sbx[i], sby[i], sbx[i] - dx / m * st, sby[i] - dy / m * st, c, 0.8f);
    }
  }
  // Backbones: teal where paired, coral where single-stranded.
  for (int i = 0; i + 1 < NBP; i++) {
    C3 c = stateColour(clampf((pairQ[i] + pairQ[i + 1]) * 0.5f, 0, 1));
    thick(sax[i], say[i], sax[i + 1], say[i + 1], 1.2f * Z, c);
    thick(sbx[i], sby[i], sbx[i + 1], sby[i + 1], 1.2f * Z, mulC(c, 0.85f));
  }
  for (int i = 0; i < NBP; i++) {
    C3 c = stateColour(pairQ[i]);
    disc(sax[i], say[i], 1.7f * Z, c); disc(sbx[i], sby[i], 1.7f * Z, mulC(c, 0.85f));
  }
  // Helicase ring around strand A, with an ATP-driven spinning highlight.
  if (V.ringOn) {
    float rx = camXs(V.ringX), ry = camYs(V.ringY), R = 6.f * Z;
    ring(rx, ry, R, {200, 120, 255}, 1.f); ring(rx, ry, R - 1.f, {120, 60, 200}, 0.8f);
    for (int k = 0; k < 3; k++) { float a = ringSpin + k * 2.094f; disc(rx + cosf(a) * R, ry + sinf(a) * R, 0.9f * Z, {255, 230, 80}); }
  }
  if (fabsf(V.pull) > 0.05f) {               // pulling arrow on the free end
    float px = sbx[NBP - 1], py = sby[NBP - 1], d = V.pull > 0 ? 1.f : -1.f, a = clampf(fabsf(V.pull), 0, 1);
    line(px, py, px, py + d * 8.f, RED, a); line(px, py + d * 8.f, px - 2, py + d * 5.f, RED, a); line(px, py + d * 8.f, px + 2, py + d * 5.f, RED, a);
  }
  if (zipF < 16) { float t = zipF / 15.f; ring(camXs(zipX), camYs(zipY), (60.f - 50.f * (1 - (1 - t) * (1 - t))) * Z, WHITE, 1.f - 0.5f * t); }
  sparksDraw(false, false);
  gfxGauges(V.kT / 3.2f, V.frac, V.pull, h.paused, h.autopilot);
  ledSet(stateColour(V.frac));
}

const char* const PH[] = {"anneal", "melt", "cool", "helicase"};
int debug(const void* view, char* b, int n) {
  const View& V = *(const View*)view;
  int k = 0; for (int i = 0; i < NBP; i++) k += V.intact[i];
  return snprintf(b, n, "phase=%s kT=%.2f paired=%d/%d ring=%s x=%.0f pull=%+.2f", PH[V.phase % 4], V.kT, k, NBP, V.ringOn ? "on" : "off", V.ringX, V.pull);
}
}  // namespace

extern const Scene sceneZipper = {"zipper", 60.f, reset, step, publish, sizeof(View), enterV, draw, debug};
