// Scene 0: the original folding chain + ions (world 260 x 252 units, screen scale 128/260).
#pragma once
#include "../scene.h"

#define NB 14
#define NI 12
#define NCONT_MAX 55
#define NPAIR_MAX 24
static const float WW = 260.f, WH = 252.f;
static const float SCALE = 128.f / 260.f;

enum { ST_LOOSE = 0, ST_FOLDED = 1, ST_UNFOLDED = 2 };
enum { PH_FOLD = 0, PH_UNFOLD, PH_FLOW, PH_FREEZE };
enum { EV_FOLD = 1, EV_UNFOLD, EV_PAIR_ON, EV_PAIR_OFF, EV_CROSS };

struct Params { float kT, eps, E; };
extern Params P;

struct MolView {
  float bx[NB], by[NB];
  float ix[NI], iy[NI];
  int8_t iq[NI];
  uint8_t wrapped[NI];
  uint8_t repel[NI];
  uint8_t nCont, ci[NCONT_MAX], cj[NCONT_MAX];
  uint8_t nPair, pa[NPAIR_MAX], pb[NPAIR_MAX];
  float kT, eps, E, qs;
  uint8_t state, phase;
  int32_t crossings, current;
};

// physics (molecule_physics.cpp)
void physicsReset();
void physicsFrame();
void physicsPublish(MolView& v);
uint8_t physicsState();
// autopilot (molecule_autopilot.cpp)
void autopilotReset();
void autopilotUpdate(float dt, uint8_t state);
uint8_t autopilotPhase();
// drawing (molecule_draw.cpp)
void moleculeEnter();
void moleculeDraw(const ViewHeader& h, const void* view, bool advanced);
