// Mac harness: runs a scene with its autopilot and writes frames as PPM, plus the debug line.
// Build: tools/host/build.sh    Run: tools/host/run SCENE FRAMES EVERY OUTDIR [cmd@frame ...]
// Commands: zoom@N  shake@N  phase=K@N  tilt=X@N  manual@N
#include "../../src/sim.h"
#include "../../src/scene.h"
#include "../../src/gfx.h"
#include <stdio.h>
#include <stdlib.h>
#include <chrono>

static uint32_t hostRng = 0x2545F491, hostFrame = 0;
uint32_t simRandom() { return xorshift(hostRng); }
uint32_t simMillis() { return hostFrame * 30; }

static uint16_t frameBuf[128 * 128];
static uint8_t view[sizeof(ViewHeader) + VIEW_MAX];

static void writePpm(const char* path) {
  FILE* f = fopen(path, "wb");
  fprintf(f, "P6 128 128 255\n");
  for (int i = 0; i < 128 * 128; i++) {
    uint16_t v = frameBuf[i];
    uint8_t rgb[3] = {(uint8_t)((v >> 11) * 255 / 31), (uint8_t)(((v >> 5) & 63) * 255 / 63), (uint8_t)((v & 31) * 255 / 31)};
    fwrite(rgb, 1, 3, f);
  }
  fclose(f);
}

int main(int argc, char** argv) {
  if (argc < 5) { fprintf(stderr, "usage: run SCENE FRAMES EVERY OUTDIR [cmd@frame ...]\n"); return 1; }
  int sc = atoi(argv[1]), frames = atoi(argv[2]), every = atoi(argv[3]);
  const char* out = argv[4];
  if (getenv("SEED")) hostRng = atoi(getenv("SEED")) | 1;
  fb = frameBuf;
  simInit();
  const Scene* S = SCENES[sc];
  S->reset(); camReset(); sparksClear(); S->enter();
  double physMs = 0, drawMs = 0;
  for (int f = 0; f < frames; f++) {
    hostFrame = f;
    ctl.heat *= expf(-0.03f);
    for (int a = 5; a < argc; a++) {
      const char* at = strchr(argv[a], '@');
      if (!at || atoi(at + 1) != f) continue;
      if (!strncmp(argv[a], "zoom", 4)) ctl.zoomReq = true;
      else if (!strncmp(argv[a], "shake", 5)) ctl.heat = 4.f;
      else if (!strncmp(argv[a], "phase=", 6)) ctl.forcePhase = atoi(argv[a] + 6);
      else if (!strncmp(argv[a], "tilt=", 5)) ctl.tiltX = atof(argv[a] + 5);
      else if (!strncmp(argv[a], "manual", 6)) ctl.autopilot = false;
    }
    auto t0 = std::chrono::steady_clock::now();
    S->step(0.03f);
    auto t1 = std::chrono::steady_clock::now();
    ViewHeader* h = (ViewHeader*)view;
    h->frame = f + 1; h->scene = sc; h->autopilot = ctl.autopilot; h->paused = 0; h->sceneTime = f * 0.03f;
    S->publish(view + sizeof(ViewHeader));
    gfxClip(SIM_H);
    S->draw(*h, view + sizeof(ViewHeader), true);
    auto t2 = std::chrono::steady_clock::now();
    physMs += std::chrono::duration<double, std::milli>(t1 - t0).count();
    drawMs += std::chrono::duration<double, std::milli>(t2 - t1).count();
    if (every > 0 && f % every == 0) { char p[256]; snprintf(p, sizeof p, "%s/f%05d.ppm", out, f); writePpm(p); }
    if (f % 33 == 0) { char b[256]; S->debug(view + sizeof(ViewHeader), b, sizeof b); printf("t=%5.1f %s\n", f * 0.03f, b); }
  }
  printf("host avg: phys %.3f ms, draw %.3f ms per frame (Mac)\n", physMs / frames, drawMs / frames);
  return 0;
}
