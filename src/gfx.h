// Drawing toolkit shared by all scenes: RGB565 framebuffer, anti-aliased shapes, a spark pool,
// a zooming camera, the heat background, the gauge strip and the LED wish.
#pragma once
#include "sim.h"

extern uint16_t* fb;               // 128x128 RGB565, row-major, native endian

struct C3 { float r, g, b; };
static inline C3 lerpC(C3 a, C3 b, float t) { return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t}; }
static inline C3 mulC(C3 a, float k) { return {a.r * k, a.g * k, a.b * k}; }
static inline uint16_t rgb565(int r, int g, int b) { return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3); }
static inline uint16_t pack(C3 c) { return rgb565((int)clampf(c.r, 0, 255), (int)clampf(c.g, 0, 255), (int)clampf(c.b, 0, 255)); }

// Shared palette (the same meaning in every scene where it applies).
static const C3 NAVY = {6, 14, 30}, MAROON = {46, 10, 12};
static const C3 CORAL = {236, 84, 72}, AMBER = {240, 160, 60}, TEAL = {50, 205, 155};
static const C3 PALE = {255, 240, 150}, WHITE = {255, 255, 255};
static const C3 ION_P = {242, 100, 70}, ION_N = {76, 158, 244}, VIOLET = {196, 170, 255};
static const C3 COLD = {150, 172, 255}, GREY = {150, 150, 160}, SPARKY = {255, 236, 150};
static const C3 GREEN = {90, 230, 110}, RED = {255, 70, 60}, BLUE = {70, 120, 255};
static inline C3 stateColour(float q) { return q < 0.5f ? lerpC(CORAL, AMBER, q * 2.f) : lerpC(AMBER, TEAL, (q - 0.5f) * 2.f); }

void gfxClip(int h);               // rows the blend helpers may touch (SIM_H for the sim, 128 for all)
void blendPx(int x, int y, C3 c, float a);
void disc(float cx, float cy, float r, C3 c, float a = 1.f);
void ring(float cx, float cy, float r, C3 c, float a = 1.f);
void line(float x0, float y0, float x1, float y1, C3 c, float a = 1.f);
void thick(float x0, float y0, float x1, float y1, float w, C3 c);
void fillRect(int x0, int y0, int w, int h, C3 c);
void gfxBackground(float heat01);  // navy (cold) -> maroon (hot)
void gfxDarken(float k);           // multiply the sim area by k (fade-in after a scene switch)

// Sparks: 60-slot pool, positions in world pixels, damping 0.9, life -0.045 per frame.
void sparkSpawn(float x, float y, float vx, float vy, C3 c, float life = 1.f);
void sparkBurst(float x, float y, int n, float speed, C3 c, float life = 1.f);   // radial burst
void sparkImplode(float x, float y, int n, float radius, C3 c);                  // rush inward
void sparksAdvance();
void sparksDraw(bool wrapX, bool wrapY);
void sparksClear();

// Camera. World coordinates are pixels of the 128x124 sim area; zoom >1 magnifies.
extern float camZ, camX, camY;
static inline float camXs(float wx) { return (wx - camX) * camZ + 64.f; }
static inline float camYs(float wy) { return (wy - camY) * camZ + 62.f; }
static inline float camXw(float wx) { return minImg(wx - camX, 128.f) * camZ + 64.f; }   // periodic x
static inline float camYw(float wy) { return minImg(wy - camY, 124.f) * camZ + 62.f; }   // periodic y
static inline float camInvX(float sx) { return (sx - 64.f) / camZ + camX; }
static inline float camInvY(float sy) { return (sy - 62.f) / camZ + camY; }
void camReset();
void camZoomNow();                 // start a close-up on the next frame
bool camZoomRecent();              // true if a close-up ran within the last ~8 s
// Call once per new physics frame with the point of interest.
void camDirect(float fx, float fy, bool periodic = false, float zoomIn = 2.2f);

// Gauge strip: heat (orange), stickiness/drive (yellow), signed voltage/drive (cyan).
void gfxGauges(float heat01, float stick01, float signed1, bool paused, bool autopilot);

// LED wish: the scene says what colour it wants; flashes override for a few frames.
void ledSet(C3 c);
void ledFlash(C3 c, int frames);
C3 ledResolve(bool paused);        // engine: the colour to show now (full brightness)

void gfxTestPattern();
void gfxSceneDots(int idx, int n, float alpha);   // which scene, as a row of dots (no text)
