// A scene = one simulation. step/publish run on core 0, enter/draw on core 1.
#pragma once
#include "sim.h"

// Every published view starts with this header; the scene's own view struct follows.
struct ViewHeader {
  uint32_t frame;                  // physics frame counter (unchanged while paused)
  uint8_t scene;
  uint8_t autopilot, paused, pad;
  float sceneTime;                 // seconds since the scene started (not counting pauses)
};
#define VIEW_MAX 16384

struct Scene {
  const char* name;
  float tourSeconds;               // how long the autopilot tour stays here
  void (*reset)();                 // core 0: fresh start
  void (*step)(float dt);          // core 0: autopilot + one frame of physics
  void (*publish)(void* view);     // core 0, under the view lock: copy what draw needs
  uint16_t viewSize;
  void (*enter)();                 // core 1: reset visual state
  void (*draw)(const ViewHeader& h, const void* view, bool advanced);   // core 1
  int (*debug)(const void* view, char* buf, int n);                     // serial line body
  uint16_t mhz;                    // CPU clock while this scene runs (0 = the 80 MHz default)
};

extern const Scene* const SCENES[];
extern const int NSCENES;
