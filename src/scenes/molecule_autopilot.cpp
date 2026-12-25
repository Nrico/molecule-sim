// Autopilot: loops Fold -> Unfold -> Flow -> Freeze by steering kT, eps and E.
#include "molecule.h"

static uint8_t phase = PH_FOLD;
static float phaseT = 0.f, heldT = 0.f, unfoldStartKT = 1.5f;
static int flowSign = 1;
static uint32_t rng = 0xC0FFEE11;

static void enter(uint8_t p) {
  phase = p; phaseT = 0.f; heldT = 0.f;
  if (p == PH_UNFOLD) unfoldStartKT = P.kT;
  if (p == PH_FLOW) flowSign = (xorshift(rng) & 1) ? 1 : -1;
}

void autopilotReset() { rng ^= simRandom() | 1; enter(PH_FOLD); }
uint8_t autopilotPhase() { return phase; }

static float tiltE() { return tiltDrive() * 3.f; }

void autopilotUpdate(float dt, uint8_t state) {
  int fp = ctl.forcePhase;
  if (fp >= 0) { ctl.forcePhase = -1; enter((uint8_t)(fp & 3)); }

  float tk = P.kT, te = P.eps, tE;
  const float rate = fminf(1.f, 1.3f * dt);

  if (!ctl.autopilot) {
    tE = tiltE();                                  // manual: tilt is the voltage, kT/eps hold
  } else {
    phaseT += dt;
    switch (phase) {
      case PH_FOLD:
        tk = 1.5f; te = 12.f; tE = 0.4f;
        heldT = state == ST_FOLDED ? heldT + dt : 0.f;
        if (heldT >= 4.f || phaseT >= 30.f) enter(PH_UNFOLD);
        break;
      case PH_UNFOLD:
        te = 2.f; tE = 0.f;
        tk = fminf(7.f, unfoldStartKT + 0.35f * phaseT);
        heldT = state == ST_UNFOLDED ? heldT + dt : 0.f;
        if (heldT >= 4.f || phaseT >= 30.f) enter(PH_FLOW);
        break;
      case PH_FLOW:
        tk = 2.2f; te = 5.f;
        tE = 3.f * flowSign * (phaseT >= 7.f ? -1.f : 1.f);
        if (phaseT >= 14.f) enter(PH_FREEZE);
        break;
      default:  // PH_FREEZE
        tk = 0.25f; te = 11.f; tE = 0.f;
        if (phaseT >= 9.f) enter(PH_FOLD);
        break;
    }
    tE = clampf(tE + tiltE(), -3.f, 3.f);          // tilt biases the autopilot's voltage
  }
  P.kT += (tk - P.kT) * rate;
  P.eps += (te - P.eps) * rate;
  P.E += (tE - P.E) * rate;
}
