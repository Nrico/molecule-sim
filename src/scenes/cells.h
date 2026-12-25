// Periodic neighbour grid ("cell list") for a W x H world (default 128 x 124): each particle only checks the
// 9 surrounding cells, so a few hundred beads cost about as much as a few dozen without it.
#pragma once
#include "../sim.h"

template <int MAXN, int GX, int GY>
struct Cells {
  int16_t head[GX * GY], next[MAXN];
  float cw = 128.f / GX, ch = 124.f / GY;
  void setWorld(float W, float H) { cw = W / GX; ch = H / GY; }

  void build(const float* x, const float* y, int n) {
    for (int c = 0; c < GX * GY; c++) head[c] = -1;
    for (int i = 0; i < n; i++) {
      int cx = (int)(x[i] / cw), cy = (int)(y[i] / ch);
      if (cx < 0) cx = 0; if (cx >= GX) cx = GX - 1; if (cy < 0) cy = 0; if (cy >= GY) cy = GY - 1;
      int c = cy * GX + cx;
      next[i] = head[c]; head[c] = i;
    }
  }
  // Calls f(i, j) once for every pair in the same or neighbouring cells (periodic).
  template <class F>
  void pairs(F f) const {
    static const int OFF[4][2] = {{1, 0}, {-1, 1}, {0, 1}, {1, 1}};
    for (int cy = 0; cy < GY; cy++)
      for (int cx = 0; cx < GX; cx++) {
        int c = cy * GX + cx;
        for (int i = head[c]; i >= 0; i = next[i])
          for (int j = next[i]; j >= 0; j = next[j]) f(i, j);
        for (int k = 0; k < 4; k++) {
          int nx = cx + OFF[k][0], ny = cy + OFF[k][1];
          if (nx >= GX) nx -= GX; else if (nx < 0) nx += GX;
          if (ny >= GY) ny -= GY;
          int d = ny * GX + nx;
          if (d == c) continue;
          for (int i = head[c]; i >= 0; i = next[i])
            for (int j = head[d]; j >= 0; j = next[j]) f(i, j);
        }
      }
  }
};
