#include "sim.h"

Controls ctl = {0.f, 0.f, true, false, false, -1, -1, false};
Event evq[EVQ];
volatile uint32_t evHead = 0, evTail = 0;
uint8_t simArena[ARENA_SIZE] __attribute__((aligned(16)));

float expLut[513];
float gaussLut[2048];

void simInit() {
  for (int i = 0; i <= 512; i++) expLut[i] = expf(-i / 32.f);
  uint32_t r = simRandom() | 1;
  for (int i = 0; i < 2048; i += 2) {   // Box-Muller, once at boot
    float u1 = frand(r) + 1e-7f, u2 = frand(r);
    float m = sqrtf(-2.f * logf(u1));
    gaussLut[i] = m * cosf(6.2831853f * u2);
    gaussLut[i + 1] = m * sinf(6.2831853f * u2);
  }
}


