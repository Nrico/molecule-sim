// Shared helpers for the field scenes (Turing, waves): a 64x62 periodic grid shown at 2x
// through the camera with bilinear smoothing and a 256-entry colour lookup.
#pragma once
#include "../gfx.h"

namespace field {
const int GW = 64, GH = 62, GN = GW * GH;

// Neighbour index tables so the inner loops never take a modulo.
struct Wrap {
  uint16_t xm[GW], xp[GW], ym[GH], yp[GH];
  void init() {
    for (int x = 0; x < GW; x++) { xm[x] = (x + GW - 1) % GW; xp[x] = (x + 1) % GW; }
    for (int y = 0; y < GH; y++) { ym[y] = ((y + GH - 1) % GH) * GW; yp[y] = ((y + 1) % GH) * GW; }
  }
  void initWalls() {   // no-flux edges: the missing neighbour mirrors the cell itself
    for (int x = 0; x < GW; x++) { xm[x] = x ? x - 1 : 0; xp[x] = x < GW - 1 ? x + 1 : GW - 1; }
    for (int y = 0; y < GH; y++) { ym[y] = (y ? y - 1 : 0) * GW; yp[y] = (y < GH - 1 ? y + 1 : GH - 1) * GW; }
  }
};

// Build a 256-entry RGB565 ramp through a list of colour stops.
inline void buildRamp(uint16_t* lut, const C3* stops, int n) {
  for (int i = 0; i < 256; i++) {
    float t = i / 255.f * (n - 1);
    int k = (int)t; if (k >= n - 1) k = n - 2;
    lut[i] = pack(lerpC(stops[k], stops[k + 1], t - k));
  }
}

// Draw grid g (bytes) over the sim area, periodic, through the camera.
static HOT void drawGrid(const uint8_t* g, const uint16_t* lut) {
  const float Z = camZ, inv = 1.f / (2.f * Z);
  for (int sy = 0; sy < SIM_H; sy++) {
    float gy = (camInvY(sy + 0.5f)) * 0.5f - 0.5f;
    gy -= floorf(gy / GH) * GH;
    int y0 = (int)gy; float fy = gy - y0; if (y0 >= GH) y0 -= GH;
    int y1 = y0 + 1 == GH ? 0 : y0 + 1;
    const uint8_t* r0 = g + y0 * GW; const uint8_t* r1 = g + y1 * GW;
    int wy = (int)(fy * 256.f);
    float gx = camInvX(0.5f) * 0.5f - 0.5f;
    gx -= floorf(gx / GW) * GW;
    uint16_t* out = fb + sy * 128;
    for (int sx = 0; sx < 128; sx++) {
      int x0 = (int)gx; if (x0 >= GW) x0 -= GW;
      int x1 = x0 + 1 == GW ? 0 : x0 + 1;
      int wx = (int)((gx - (int)gx) * 256.f);
      int a = r0[x0] * 256 + (r0[x1] - r0[x0]) * wx;
      int b = r1[x0] * 256 + (r1[x1] - r1[x0]) * wx;
      int v = (a * 256 + (b - a) * wy) >> 16;
      out[sx] = lut[v < 0 ? 0 : v > 255 ? 255 : v];
      gx += inv; if (gx >= GW) gx -= GW;
    }
  }
}
}  // namespace field
