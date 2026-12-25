// Scene registry, in autopilot tour order.
#include "scene.h"

extern const Scene sceneMolecule, sceneMembrane, sceneDroplets, sceneChannel, sceneRatchet, sceneZipper, sceneLattice, sceneMicrotubules, sceneChemotaxis, sceneTuring, sceneWaves;

const Scene* const SCENES[] = {
  &sceneMolecule,
  &sceneMembrane,
  &sceneDroplets,
  &sceneChannel,
  &sceneRatchet,
  &sceneZipper,
  &sceneLattice,
  &sceneMicrotubules,
  &sceneChemotaxis,
  &sceneTuring,
  &sceneWaves,
};
const int NSCENES = sizeof(SCENES) / sizeof(SCENES[0]);
