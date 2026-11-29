#ifndef GUARD_SCENE_INTERNAL_H
#define GUARD_SCENE_INTERNAL_H

// Scene runner state shared between src/story/scene*.c; private to those files, never include it elsewhere.

#include "scene.h"

extern bool8 sAnchorSet;
extern s16 sAnchorX, sAnchorY; // the running scene's anchor door, in object (MAP_OFFSET) coordinates
extern u8 sAnchorWarp;
extern u8 sFaceScript[SCENE_MAX_ACTORS][2];
extern const char *const sStepKindNames[SCENE_STEP_KIND_COUNT];

#endif // GUARD_SCENE_INTERNAL_H
