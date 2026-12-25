#include "gfx.h"

uint16_t* fb = nullptr;
static int clipH = SIM_H;
void gfxClip(int h) { clipH = h; }

HOT void blendPx(int x, int y, C3 c, float a) {
  if ((unsigned)x >= 128u || (unsigned)y >= (unsigned)clipH || a <= 0.004f) return;
  int a8 = a >= 1.f ? 256 : (int)(a * 256.f);
  uint16_t& p = fb[y * 128 + x];
  int pr = (p >> 11) << 3, pg = ((p >> 5) & 63) << 2, pb = (p & 31) << 3;
  pr += (((int)clampf(c.r, 0, 255) - pr) * a8) >> 8;
  pg += (((int)clampf(c.g, 0, 255) - pg) * a8) >> 8;
  pb += (((int)clampf(c.b, 0, 255) - pb) * a8) >> 8;
  p = rgb565(pr, pg, pb);
}

HOT void disc(float cx, float cy, float r, C3 c, float a) {
  if (cx + r < -1 || cx - r > 129 || cy + r < -1 || cy - r > clipH + 1) return;
  int x0 = (int)floorf(cx - r - 1), x1 = (int)ceilf(cx + r + 1);
  int y0 = (int)floorf(cy - r - 1), y1 = (int)ceilf(cy + r + 1);
  if (x0 < 0) x0 = 0; if (x1 > 127) x1 = 127; if (y0 < 0) y0 = 0; if (y1 > clipH - 1) y1 = clipH - 1;
  float lim = r + 0.5f;
  for (int y = y0; y <= y1; y++)
    for (int x = x0; x <= x1; x++) {
      float dx = x + 0.5f - cx, dy = y + 0.5f - cy;
      float d2 = dx * dx + dy * dy;
      if (d2 >= lim * lim) continue;
      float cov = lim - sqrtf(d2);
      blendPx(x, y, c, a * (cov > 1.f ? 1.f : cov));
    }
}

HOT void ring(float cx, float cy, float r, C3 c, float a) {
  if (cx + r < -2 || cx - r > 130 || cy + r < -2 || cy - r > clipH + 2) return;
  int x0 = (int)floorf(cx - r - 2), x1 = (int)ceilf(cx + r + 2);
  int y0 = (int)floorf(cy - r - 2), y1 = (int)ceilf(cy + r + 2);
  if (x0 < 0) x0 = 0; if (x1 > 127) x1 = 127; if (y0 < 0) y0 = 0; if (y1 > clipH - 1) y1 = clipH - 1;
  for (int y = y0; y <= y1; y++)
    for (int x = x0; x <= x1; x++) {
      float dx = x + 0.5f - cx, dy = y + 0.5f - cy;
      float cov = 1.f - fabsf(sqrtf(dx * dx + dy * dy) - r);
      if (cov > 0.f) blendPx(x, y, c, a * cov);
    }
}

HOT void line(float x0, float y0, float x1, float y1, C3 c, float a) {
  float dx = x1 - x0, dy = y1 - y0;
  bool steep = fabsf(dy) > fabsf(dx);
  if (steep) { float t; t = x0; x0 = y0; y0 = t; t = x1; x1 = y1; y1 = t; t = dx; dx = dy; dy = t; }
  if (x0 > x1) { float t; t = x0; x0 = x1; x1 = t; t = y0; y0 = y1; y1 = t; dx = -dx; dy = -dy; }
  float g = dx == 0.f ? 0.f : dy / dx;
  int xs = (int)floorf(x0 + 0.5f), xe = (int)floorf(x1 + 0.5f);
  int lim = steep ? clipH : 128;
  if (xs < -1) xs = -1; if (xe > lim) xe = lim;
  for (int x = xs; x <= xe; x++) {
    float y = y0 + g * (x + 0.5f - x0) - 0.5f;
    int yi = (int)floorf(y);
    float f = y - yi;
    if (steep) { blendPx(yi, x, c, a * (1 - f)); blendPx(yi + 1, x, c, a * f); }
    else { blendPx(x, yi, c, a * (1 - f)); blendPx(x, yi + 1, c, a * f); }
  }
}

HOT void thick(float x0, float y0, float x1, float y1, float w, C3 c) {
  float dx = x1 - x0, dy = y1 - y0, len = sqrtf(dx * dx + dy * dy);
  int n = (int)(len / 0.8f) + 1;
  for (int i = 0; i <= n; i++) { float t = (float)i / n; disc(x0 + dx * t, y0 + dy * t, w * 0.5f, c); }
}

HOT void fillRect(int x0, int y0, int w, int h, C3 c) {
  uint16_t v = pack(c);
  for (int y = y0; y < y0 + h; y++) for (int x = x0; x < x0 + w; x++)
    if ((unsigned)x < 128u && (unsigned)y < 128u) fb[y * 128 + x] = v;
}

HOT void gfxBackground(float heat01) {
  uint16_t v = pack(lerpC(NAVY, MAROON, clampf(heat01, 0.f, 1.f)));
  for (int i = 0; i < 128 * SIM_H; i++) fb[i] = v;
}

HOT void gfxDarken(float k) {
  int m = (int)(clampf(k, 0, 1) * 256.f);
  for (int i = 0; i < 128 * SIM_H; i++) {
    uint16_t p = fb[i];
    int r = ((p >> 11) * m) >> 8, g = (((p >> 5) & 63) * m) >> 8, b = ((p & 31) * m) >> 8;
    fb[i] = (r << 11) | (g << 5) | b;
  }
}

// ---- sparks -------------------------------------------------------------------------------------
struct Spark { float x, y, vx, vy, life; C3 c; };
static Spark sparks[60];
static uint32_t srng = 0x5EED1234;

void sparkSpawn(float x, float y, float vx, float vy, C3 c, float life) {
  int best = 0; float bl = 2.f;
  for (int i = 0; i < 60; i++) {
    if (sparks[i].life <= 0.f) { best = i; break; }
    if (sparks[i].life < bl) { bl = sparks[i].life; best = i; }
  }
  sparks[best] = {x, y, vx, vy, life, c};
}
void sparkBurst(float x, float y, int n, float speed, C3 c, float life) {
  for (int i = 0; i < n; i++) {
    float ang = i * 6.2831853f / n + frand(srng) * 0.5f, sp = speed * (0.7f + frand(srng) * 0.6f);
    sparkSpawn(x, y, cosf(ang) * sp, sinf(ang) * sp, c, life);
  }
}
void sparkImplode(float x, float y, int n, float radius, C3 c) {
  for (int i = 0; i < n; i++) {
    float ang = i * 6.2831853f / n + frand(srng) * 0.5f, R = radius * (0.85f + frand(srng) * 0.3f);
    float ca = cosf(ang), sa = sinf(ang);
    sparkSpawn(x + ca * R, y + sa * R, -ca * R * 0.1f, -sa * R * 0.1f, c);   // 0.9 damping lands it at the centre
  }
}
void sparksAdvance() {
  for (auto& p : sparks) if (p.life > 0.f) { p.x += p.vx; p.y += p.vy; p.vx *= 0.9f; p.vy *= 0.9f; p.life -= 0.045f; }
}
void sparksClear() { for (auto& p : sparks) p.life = 0.f; }
HOT void sparksDraw(bool wrapX, bool wrapY) {
  for (auto& p : sparks) {
    if (p.life <= 0.f) continue;
    float fx = wrapX ? camXw(p.x) : camXs(p.x), fy = wrapY ? camYw(p.y) : camYs(p.y);
    if (camZ > 1.5f) { disc(fx, fy, 0.45f * camZ, p.c, p.life); continue; }
    int x = (int)floorf(fx), y = (int)floorf(fy);
    blendPx(x, y, p.c, p.life);
    if (p.life > 0.5f) {
      float a = (p.life - 0.5f) * 1.4f;
      blendPx(x + 1, y, p.c, a); blendPx(x - 1, y, p.c, a); blendPx(x, y + 1, p.c, a); blendPx(x, y - 1, p.c, a);
    }
  }
}

// ---- camera ---------------------------------------------------------------------------------------
float camZ = 1.f, camX = 64.f, camY = 62.f;
static int zoomHold = 0, zoomIdle = 0;
static bool zoomWanted = false;
static const int ZOOM_EVERY = 780, ZOOM_FRAMES = 180;     // ~26 s between visits, ~6 s close-ups

void camReset() { camZ = 1.f; camX = 64.f; camY = 62.f; zoomHold = 0; zoomIdle = 0; zoomWanted = false; }
void camZoomNow() { zoomWanted = true; }
bool camZoomRecent() { return zoomHold > 0 || zoomIdle < 240; }

void camDirect(float fx, float fy, bool periodic, float zoomIn) {
  if (ctl.zoomReq) { ctl.zoomReq = false; zoomWanted = true; }
  if (zoomWanted) { zoomWanted = false; zoomHold = ZOOM_FRAMES; }
  if (zoomHold > 0) { zoomHold--; zoomIdle = 0; }
  else if (++zoomIdle > ZOOM_EVERY) zoomHold = ZOOM_FRAMES;
  float tz = zoomHold > 0 ? zoomIn : 1.f;
  camZ += (tz - camZ) * 0.05f;
  float k = clampf((camZ - 1.f) / (zoomIn - 1.f), 0.f, 1.f);
  if (periodic) {
    // Periodic worlds: glide along the shortest wrap toward the point, back to centre when out.
    float tx = 64.f + minImg(fx - 64.f, 128.f) * k, ty = 62.f + minImg(fy - 62.f, 124.f) * k;
    camX = wrapf(camX + minImg(tx - camX, 128.f) * 0.15f, 128.f);
    camY = wrapf(camY + minImg(ty - camY, 124.f) * 0.15f, 124.f);
  } else {
    float hx = 64.f / camZ, hy = 62.f / camZ;
    float tx = clampf(64.f + (fx - 64.f) * k, hx, 128.f - hx);
    float ty = clampf(62.f + (fy - 62.f) * k, hy, 124.f - hy);
    camX += (tx - camX) * 0.15f;
    camY += (ty - camY) * 0.15f;
  }
}

// ---- gauges ---------------------------------------------------------------------------------------
void gfxGauges(float heat01, float stick01, float signed1, bool paused, bool autopilot) {
  gfxClip(128);
  float pulse = paused ? 0.5f + 0.5f * sinf(simMillis() * 0.006f) : 0.f;
  fillRect(0, SIM_H, 128, 128 - SIM_H, lerpC({8, 8, 12}, {40, 40, 52}, pulse));
  C3 track = {28, 28, 36};
  fillRect(2, 125, 40, 2, track); fillRect(44, 125, 40, 2, track);
  fillRect(86, 125, 40, 2, autopilot ? track : C3{24, 52, 64});   // manual: the tilt-owned track glows
  int hw = (int)(clampf(heat01, 0, 1) * 40.f + 0.5f);
  int sw = (int)(clampf(stick01, 0, 1) * 40.f + 0.5f);
  int vw = (int)(clampf(fabsf(signed1), 0, 1) * 20.f + 0.5f);
  fillRect(2, 125, hw, 2, {255, 140, 40});
  fillRect(44, 125, sw, 2, {240, 220, 70});
  if (signed1 >= 0) fillRect(106, 125, vw, 2, {60, 220, 240}); else fillRect(106 - vw, 125, vw, 2, {60, 220, 240});
  fb[124 * 128 + 106] = fb[127 * 128 + 106] = pack({110, 110, 120});
  gfxClip(SIM_H);
}

// ---- LED ------------------------------------------------------------------------------------------
static C3 ledWant = {0, 0, 0}, ledFlashC = {0, 0, 0};
static int ledFlashF = 0;
void ledSet(C3 c) { ledWant = c; }
void ledFlash(C3 c, int frames) { ledFlashC = c; ledFlashF = frames; }
C3 ledResolve(bool paused) {
  if (ledFlashF > 0) { ledFlashF--; return ledFlashC; }
  if (paused) return mulC(WHITE, 0.3f + 0.3f * sinf(simMillis() * 0.004f));
  return ledWant;
}

// ---- misc -----------------------------------------------------------------------------------------
void gfxSceneDots(int idx, int n, float alpha) {
  float x0 = 64.f - (n - 1) * 3.f;
  for (int i = 0; i < n; i++) disc(x0 + i * 6.f, 5.f, i == idx ? 1.6f : 1.0f, i == idx ? WHITE : GREY, alpha * (i == idx ? 1.f : 0.6f));
}

void gfxTestPattern() {
  gfxClip(128);
  memset(fb, 0, 32768);
  static const C3 bars[8] = {{255,255,255},{255,255,0},{0,255,255},{0,255,0},{255,0,255},{255,0,0},{0,0,255},{0,0,0}};
  for (int i = 0; i < 8; i++) fillRect(i * 16, 40, 16, 32, bars[i]);
  for (int x = 0; x < 128; x++) { float v = x * 2; fillRect(x, 76, 1, 12, {v, v, v}); }
  fillRect(0, 0, 14, 14, {255, 0, 0});
  fillRect(114, 0, 14, 14, {0, 255, 0});
  fillRect(0, 114, 14, 14, {0, 0, 255});
  fillRect(114, 114, 14, 14, {255, 255, 255});
  for (int i = 0; i < 128; i++) { fb[i] = fb[127 * 128 + i] = fb[i * 128] = fb[i * 128 + 127] = rgb565(255, 0, 255); }
  for (int y = 0; y < 16; y++) for (int x = -y / 2; x <= y / 2; x++) fb[(4 + y) * 128 + 64 + x] = rgb565(255, 220, 0);
  fillRect(62, 20, 5, 12, {255, 220, 0});
  fillRect(16, SIM_H, 96, 4, {0, 200, 220});
  gfxClip(SIM_H);
}
