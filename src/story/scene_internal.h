#ifndef GUARD_SCENE_INTERNAL_H
#define GUARD_SCENE_INTERNAL_H

// Scene runner state and movement starters shared between src/story/scene*.c; private to those files, never include it elsewhere.

#include "scene.h"

// A scene's anchor door; the other fields are stale unless `set`.
struct SceneAnchor
{
    s16 x, y;   // in object (MAP_OFFSET) coordinates
    u8 warp;    // index in the map's warps
    u8 facing;  // enum Direction; DIR_NONE counts as south
    bool8 set;
};

extern struct SceneAnchor sAnchor; // the running scene's
extern const char *const sStepKindNames[SCENE_STEP_KIND_COUNT];

static inline s32 AbsDiff(s32 a, s32 b)
{
    return a > b ? a - b : b - a;
}

// The movement starters in scene_move.c, called by the interpreter in scene.c and by each other.
SceneLocalId GetActorLocalId(const struct Scene *scene, u32 slot);
struct ObjectEvent *GetActorObject(const struct Scene *scene, u32 slot);
void GetTargetTile(const struct Scene *scene, const struct SceneTarget *target, s16 *x, s16 *y);
bool32 StartWalks(const struct Scene *scene, const struct SceneStep *step, u32 stepIndex);
bool32 StartChaseLoop(const struct Scene *scene, const struct SceneStep *step, u32 stepIndex);
bool32 StartFace(const struct Scene *scene, const struct SceneStep *step);
bool32 StartFaceOriginal(const struct Scene *scene, const struct SceneStep *step);
bool32 StartJump(const struct Scene *scene, const struct SceneStep *step);
bool32 StartHop(const struct Scene *scene, const struct SceneStep *step);
void PlaceActor(const struct Scene *scene, const struct SceneStep *step);

#endif // GUARD_SCENE_INTERNAL_H
