// Scene: bacterial chemotaxis. Run-and-tumble swimmers can't sense direction, only whether
// food smells stronger now than a moment ago (a short memory). Getting better -> keep running;
// getting worse -> tumble sooner and pick a random new heading. That biased random walk climbs
// the gradient to a food blob, which the autopilot moves around and sometimes removes. Tilt is
// a flow that pushes everyone sideways; shaking scatters them.
#include "../scene.h"
#include "../gfx.h"
#include <stdio.h>

namespace {
const int NB = 36;
const float W = 128.f, H = 120.f;
const float SPEED = 22.f, TUMBLE_T = 0.18f, TAU = 0.9f, GAIN = 25.f, BASE = 1.1f;
enum { PH_FEED, PH_MOVE, PH_STARVE };
enum { EV_FOOD = 1, EV_ARRIVE, EV_GONE };

float bx[NB], by[NB], bth[NB], mem[NB], tumT[NB];
float fx = 90, fy = 40, ftx = 90, fty = 40, amp = 1.f, ampT = 1.f, sig = 24.f, flow = 0.f;
uint8_t phase = PH_FEED; float phaseT = 0.f;
uint32_t rng = 5; bool arrived = false; int tumbles = 0;

struct View {
  float x[NB], y[NB], th[NB];
  int8_t mood[NB];               // recent improvement, -100..100
  uint64_t tumbling;
  float fx, fy, amp, sig, flow, near;
  uint8_t phase;
  uint16_t tumbles;
};

inline float smell(float x, float y) {
  float dx = x - fx, dy = y - fy;
  float c = amp * simExpNeg((dx * dx + dy * dy) / (2.f * sig * sig));
  return c / (c + 0.25f);        // receptors saturate: a log-like response
}

void enter(uint8_t p) { phase = p; phaseT = 0.f; }

void pickFood() {
  float ox = ftx, oy = fty;
  for (int k = 0; k < 8; k++) {
    ftx = 18.f + frand(rng) * (W - 36.f); fty = 16.f + frand(rng) * (H - 32.f);
    if ((ftx - ox) * (ftx - ox) + (fty - oy) * (fty - oy) > 60.f * 60.f) break;
  }
}

void reset() {
  rng ^= simRandom() | 1;
  for (int i = 0; i < NB; i++) {
    bx[i] = 6.f + frand(rng) * (W - 12.f); by[i] = 6.f + frand(rng) * (H - 12.f);
    bth[i] = frand(rng) * 6.2831853f; mem[i] = 0.f; tumT[i] = 0.f;
  }
  pickFood(); fx = ftx; fy = fty; amp = 0.f; ampT = 1.f; arrived = false; tumbles = 0;
  enter(PH_FEED);
}

void autopilot(float dt) {
  if (ctl.forcePhase >= 0) { enter((uint8_t)(ctl.forcePhase % 3)); ctl.forcePhase = -1; if (phase == PH_MOVE) pickFood(); }
  if (ctl.autopilot) {
    phaseT += dt;
    switch (phase) {
      case PH_FEED:  ampT = 1.f; if (phaseT > 20.f) { enter(PH_MOVE); pickFood(); arrived = false; pushEvent(EV_FOOD, 0, ftx, fty); } break;
      case PH_MOVE:  ampT = 1.f; if (phaseT > 18.f) { enter(PH_STARVE); pushEvent(EV_GONE, 0, fx, fy); } break;
      default:       ampT = 0.f; if (phaseT > 9.f) { enter(PH_FEED); pickFood(); fx = ftx; fy = fty; arrived = false; pushEvent(EV_FOOD, 0, ftx, fty); } break;
    }
  }
  float r = fminf(1.f, 1.0f * dt);
  amp = easeTo(amp, ampT, r);
  fx = easeTo(fx, ftx, 0.25f * dt); fy = easeTo(fy, fty, 0.25f * dt);   // the blob drifts slowly
  flow = easeTo(flow, tiltDrive(), fminf(1.f, 1.3f * dt));
}

HOT void step(float dt) {
  autopilot(dt);
  float agit = ctl.heat;
  int nearN = 0;
  for (int i = 0; i < NB; i++) {
    float c = smell(bx[i], by[i]);
    float d = c - mem[i];
    mem[i] += (c - mem[i]) * fminf(1.f, dt / TAU);
    if (tumT[i] > 0.f) {
      tumT[i] -= dt;
      bth[i] += frands(rng) * 0.9f;                      // spinning in place
      if (tumT[i] <= 0.f) bth[i] = frand(rng) * 6.2831853f;
    } else {
      float rate = BASE * simExpNeg(fmaxf(0.f, GAIN * d * 10.f)) + (d < 0.f ? -d * 80.f : 0.f) + agit * 0.6f;
      if (frand(rng) < rate * dt) { tumT[i] = TUMBLE_T; tumbles++; }
      bth[i] += simGauss(rng) * 0.25f * sqrtf(dt * 30.f) * 0.3f;   // rotational diffusion
      bx[i] += cosf(bth[i]) * SPEED * dt; by[i] += sinf(bth[i]) * SPEED * dt;
    }
    bx[i] += flow * 9.f * dt + simGauss(rng) * agit * 0.4f;
    by[i] += simGauss(rng) * agit * 0.4f;
    // Walls: reflect the heading.
    if (bx[i] < 3.f) { bx[i] = 3.f; bth[i] = 3.14159f - bth[i]; }
    if (bx[i] > W - 3.f) { bx[i] = W - 3.f; bth[i] = 3.14159f - bth[i]; }
    if (by[i] < 3.f) { by[i] = 3.f; bth[i] = -bth[i]; }
    if (by[i] > H - 3.f) { by[i] = H - 3.f; bth[i] = -bth[i]; }
    float dx = bx[i] - fx, dy = by[i] - fy;
    if (dx * dx + dy * dy < sig * sig * 0.8f) nearN++;
  }
  if (amp > 0.5f && !arrived && nearN > NB * 2 / 5) { arrived = true; pushEvent(EV_ARRIVE, 0, fx, fy); }
}

void publish(void* v) {
  View& V = *(View*)v;
  V.tumbling = 0;
  int nearN = 0;
  for (int i = 0; i < NB; i++) {
    V.x[i] = bx[i]; V.y[i] = by[i]; V.th[i] = bth[i];
    float d = smell(bx[i], by[i]) - mem[i];
    V.mood[i] = (int8_t)clampf(d * 900.f, -100.f, 100.f);
    if (tumT[i] > 0.f) V.tumbling |= 1ull << i;
    float dx = bx[i] - fx, dy = by[i] - fy;
    if (dx * dx + dy * dy < sig * sig * 0.8f) nearN++;
  }
  V.fx = fx; V.fy = fy; V.amp = amp; V.sig = sig; V.flow = flow; V.near = nearN / (float)NB;
  V.phase = phase; V.tumbles = tumbles;
}

// ---- drawing ---------------------------------------------------------------------------------------
const int TL = 7;
float trX[NB][TL], trY[NB][TL];
uint8_t trHead = 0;
float smood[NB];
uint32_t vframe = 0;
uint64_t wasTum = 0;

void enterV() { vframe = 0; wasTum = 0; memset(trX, 0, sizeof trX); memset(trY, 0, sizeof trY); memset(smood, 0, sizeof smood); }

void draw(const ViewHeader& h, const void* view, bool adv) {
  const View& V = *(const View*)view;
  float cx = 0, cy = 0;
  for (int i = 0; i < NB; i++) { cx += V.x[i]; cy += V.y[i]; }
  cx /= NB; cy /= NB;
  if (adv) {
    if (vframe == 0) for (int i = 0; i < NB; i++) for (int k = 0; k < TL; k++) { trX[i][k] = V.x[i]; trY[i][k] = V.y[i]; }
    vframe++;
    Event e;
    while (popEvent(e)) {
      if (e.type == EV_FOOD) { sparkBurst(e.x, e.y, 12, 1.8f, GREEN, 1.f); ledFlash(GREEN, 6); }
      else if (e.type == EV_ARRIVE) { sparkImplode(e.x, e.y, 12, 26.f, AMBER); ledFlash(AMBER, 6); if (!camZoomRecent()) camZoomNow(); }
      else if (e.type == EV_GONE) { sparkBurst(e.x, e.y, 10, 1.2f, GREY, 1.f); }
    }
    for (int i = 0; i < NB; i++) {
      bool t = V.tumbling & (1ull << i);
      if (t && !(wasTum & (1ull << i))) sparkSpawn(V.x[i], V.y[i], 0, 0, WHITE, 0.35f);
      smood[i] = easeTo(smood[i], V.mood[i] / 100.f, 0.15f);
    }
    wasTum = V.tumbling;
    if ((vframe & 3) == 0) {
      trHead = (trHead + 1) % TL;
      for (int i = 0; i < NB; i++) { trX[i][trHead] = V.x[i]; trY[i][trHead] = V.y[i]; }
    }
    sparksAdvance();
    camDirect(V.amp > 0.3f ? (cx + V.fx) * 0.5f : cx, V.amp > 0.3f ? (cy + V.fy) * 0.5f : cy, false, 2.0f);
  }
  const float Z = camZ;
  gfxBackground(clampf(h.sceneTime * 0.f + 0.25f + 0.3f * V.near, 0.f, 1.f));
  // Food blob: soft concentric glow, breathing slightly.
  if (V.amp > 0.02f) {
    float br = 1.f + 0.05f * sinf(vframe * 0.08f);
    float sx = camXs(V.fx), sy = camYs(V.fy);
    for (int k = 3; k >= 1; k--) disc(sx, sy, V.sig * 0.42f * k * br * Z, {70, 160, 80}, 0.12f * V.amp);
    disc(sx, sy, 2.5f * Z, {170, 255, 150}, 0.8f * V.amp);
  }
  // Flow: drifting streak marks when tilted.
  if (fabsf(V.flow) > 0.05f) {
    for (int k = 0; k < 10; k++) {
      float yy = 8.f + k * 11.f, xx = fmodf(vframe * V.flow * 0.9f + k * 37.f + 1280.f, 128.f);
      float sx = camXs(xx), sy = camYs(yy);
      line(sx, sy, sx - V.flow * 6.f * Z, sy, {140, 170, 220}, 0.35f * fabsf(V.flow));
    }
  }
  // Trails.
  for (int i = 0; i < NB; i++) {
    for (int k = 1; k < TL; k++) {
      int a = (trHead + TL - k + 1) % TL, b = (trHead + TL - k) % TL;
      line(camXs(trX[i][a]), camYs(trY[i][a]), camXs(trX[i][b]), camYs(trY[i][b]), {120, 130, 170}, 0.32f * (1.f - k / (float)TL));
    }
  }
  // Bacteria: capsules coloured by mood (getting better = teal, worse = coral), wiggling flagella.
  for (int i = 0; i < NB; i++) {
    float ux = cosf(V.th[i]), uy = sinf(V.th[i]);
    bool t = V.tumbling & (1ull << i);
    C3 c = stateColour(0.5f + 0.5f * clampf(smood[i], -1.f, 1.f));
    if (V.amp < 0.1f) c = lerpC(c, GREY, 0.5f);
    float sx = camXs(V.x[i]), sy = camYs(V.y[i]);
    float hl = 2.2f * Z;
    thick(sx - ux * hl, sy - uy * hl, sx + ux * hl, sy + uy * hl, 1.6f * Z, t ? WHITE : c);
    disc(sx + ux * hl, sy + uy * hl, 0.9f * Z, lerpC(c, WHITE, 0.4f));
    // Flagella: a bundle trailing behind while running; splayed out while tumbling.
    float nx = -uy, ny = ux;
    if (!t) {
      float px = sx - ux * hl, py = sy - uy * hl;
      for (int k = 1; k <= 4; k++) {
        float wv = sinf(vframe * 0.9f + i + k * 1.3f) * 0.9f;
        float qx = sx - ux * (hl + k * 1.4f * Z) + nx * wv * Z, qy = sy - uy * (hl + k * 1.4f * Z) + ny * wv * Z;
        line(px, py, qx, qy, PALE, 0.6f); px = qx; py = qy;
      }
    } else {
      for (int s = -1; s <= 1; s += 2)
        line(sx - ux * hl, sy - uy * hl, sx - ux * hl * 1.8f + s * nx * 3.f * Z, sy - uy * hl * 1.8f + s * ny * 3.f * Z, PALE, 0.7f);
      ring(sx, sy, 3.2f * Z, WHITE, 0.25f);
    }
  }
  sparksDraw(false, false);
  float good = 0; for (int i = 0; i < NB; i++) good += smood[i];
  gfxGauges(V.amp, V.near, V.flow, h.paused, h.autopilot);
  ledSet(stateColour(V.near));
  (void)good;
}

const char* const PH[] = {"feed", "move", "starve"};
int debug(const void* view, char* b, int n) {
  const View& V = *(const View*)view;
  int nt = 0; float md = 0; for (int i = 0; i < NB; i++) { if (V.tumbling & (1ull << i)) nt++; md += sqrtf((V.x[i]-V.fx)*(V.x[i]-V.fx)+(V.y[i]-V.fy)*(V.y[i]-V.fy)); }
  return snprintf(b, n, "dist=%.0f phase=%s food=%.2f at=(%.0f,%.0f) near=%.2f tumbling=%d tumbles=%d flow=%+.2f",
                  md / NB, PH[V.phase % 3], V.amp, V.fx, V.fy, V.near, nt, V.tumbles, V.flow);
}
}  // namespace

extern const Scene sceneChemotaxis = {"chemotaxis", 55.f, reset, step, publish, sizeof(View), enterV, draw, debug};
