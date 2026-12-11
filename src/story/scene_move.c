#include "global.h"
#include "assertf.h"
#include "event_object_movement.h"
#include "field_player_avatar.h"
#include "fieldmap.h"
#include "metatile_behavior.h"
#include "script_movement.h"
#include "scene.h"
#include "scene_internal.h"
#include "sound.h"
#include "constants/event_object_movement.h"
#include "constants/event_objects.h"
#include "constants/songs.h"

static EWRAM_DATA u8 sWalkDirs[SCENE_MAX_PATH] = {0}; // one walker's path at a time
static EWRAM_DATA u8 sWalkScript[SCENE_MAX_ACTORS][SCENE_MAX_PATH + 3] = {0};
static EWRAM_DATA u8 sJumpScript[SCENE_MAX_ACTORS][5] = {0};
static EWRAM_DATA u8 sFaceScript[SCENE_MAX_ACTORS][2] = {0};
struct WalkSearch
{
    struct ObjectEvent *mover;
    u32 ignoredObjects; // bitmask of object event ids that may be walking out of the way (parallel walks)
};

static bool32 CanWalkerStep(void *context, s16 x, s16 y, enum Direction dir)
{
    struct WalkSearch *search = context;
    struct ObjectEvent *mover = search->mover;
    s16 nx = x, ny = y;
    enum Collision collision;
    u32 other;

    MoveCoords(dir, &nx, &ny);
    // A door's own tile is blocked by the map grid (the player enters it through its warp), but a scene's walkers
    // may step onto its anchor door.
    if (sAnchor.set && nx == sAnchor.x && ny == sAnchor.y)
        return TRUE;
    collision = GetCollisionAtCoords(mover, nx, ny, dir);
    if (collision == COLLISION_NONE)
        return TRUE;
    if (collision != COLLISION_OBJECT_EVENT)
        return FALSE;
    other = GetObjectObjectCollidesWith(mover, nx, ny, FALSE);
    return other < OBJECT_EVENTS_COUNT && (search->ignoredObjects & (1u << other)) != 0;
}

// Check before indexing a per-slot script buffer: an unlisted slot (SCENE_ACTOR_ANCHOR) is past their end.
static bool32 HasActorSlot(const struct Scene *scene, u32 slot)
{
    assertf(slot <= scene->numNpcs, "scene %s uses actor slot %d but lists only %d actors besides the player; did you mean to add it to Scene.npcs and numNpcs?", scene->name, slot, scene->numNpcs)
    {
        return FALSE;
    }
    return TRUE;
}

SceneLocalId GetActorLocalId(const struct Scene *scene, u32 slot)
{
    if (!HasActorSlot(scene, slot) || slot == SCENE_ACTOR_PLAYER)
        return LOCALID_PLAYER;
    return scene->npcs[slot - 1];
}

struct ObjectEvent *GetActorObject(const struct Scene *scene, u32 slot)
{
    SceneLocalId localId = GetActorLocalId(scene, slot);
    u8 id =GetObjectEventIdByLocalId(localId);

    assertf(id < OBJECT_EVENTS_COUNT, "scene %s: actor slot %d (local id %d) is not on the map; did you mean to run the scene on the map that has it, or to place it first?", scene->name, slot, localId)
    {
        return &gObjectEvents[gPlayerAvatar.objectEventId];
    }
    return &gObjectEvents[id];
}

void GetTargetTile(const struct Scene *scene, const struct SceneTarget *target, s16 *x, s16 *y)
{
    struct ObjectEvent *object;

    if (target->actor == SCENE_ACTOR_ANCHOR)
    {
        assertf(sAnchor.set && target->side != SCENE_SIDE_HOME, "scene %s targets its anchor door%s; did you mean to start it from a trigger in sSceneTriggers, and a side other than HOME?", scene->name, sAnchor.set ? " by HOME" : ", but a script started it, so it has none")
        {
            *x = sAnchor.x;
            *y = sAnchor.y;
            return;
        }
        SceneResolveSide(sAnchor.x, sAnchor.y, sAnchor.facing, target->side, x, y);
        return;
    }
    object = GetActorObject(scene, target->actor);
    if (target->side == SCENE_SIDE_HOME)
    {
        *x = object->initialCoords.x;
        *y = object->initialCoords.y;
        return;
    }
    SceneResolveSide(object->currentCoords.x, object->currentCoords.y, object->facingDirection, target->side, x, y);
}

// Starts nothing and returns FALSE if a goal cannot be reached; walks starts once every path is found.
bool32 StartWalks(const struct Scene *scene, const struct SceneStep *step, u32 stepIndex)
{
    struct SceneWalk single;
    const struct SceneWalk *walks = step->walks;
    u32 numWalks = step->numWalks, i;
    u32 lengths[SCENE_MAX_ACTORS];
    u32 ignored = 0;
    bool32 started = FALSE;

    if (step->kind == SCENE_STEP_WALK)
    {
        single.actor = step->actor;
        single.goal = step->target;
        single.slide = step->slide;
        walks = &single;
        numWalks = 1;
    }
    assertf(numWalks <= SCENE_MAX_ACTORS && walks != NULL, "scene %s step %d (%s) lists %d walks; at most %d, and the list must not be NULL", scene->name, stepIndex, sStepKindNames[step->kind], numWalks, SCENE_MAX_ACTORS)
    {
        return FALSE;
    }
    if (step->kind == SCENE_STEP_PARALLEL_WALK)
    {
        for (i = 0; i < numWalks; i++)
            ignored |= 1u << (GetActorObject(scene, walks[i].actor) - gObjectEvents);
    }

    for (i = 0; i < numWalks; i++)
    {
        struct ObjectEvent *mover = GetActorObject(scene, walks[i].actor);
        struct WalkSearch search = {mover, ignored & ~(1u << (mover - gObjectEvents))};
        s16 goalX, goalY;

        u8 rangeX = mover->range.rangeX, rangeY = mover->range.rangeY;

        GetTargetTile(scene, &walks[i].goal, &goalX, &goalY);
        // Scripted walks ignore an NPC's wander range (applymovement does), but the collision check does not.
        mover->range.rangeX = mover->range.rangeY = 0;
        lengths[i] = SceneFindPath(mover->currentCoords.x, mover->currentCoords.y, goalX, goalY, CanWalkerStep, &search, sWalkDirs);
        mover->range.rangeX = rangeX;
        mover->range.rangeY = rangeY;
        assertf(lengths[i] != SCENE_PATH_NONE, "scene %s step %d (%s): actor slot %d at (%d, %d) cannot reach (%d, %d) (goal collision %d) within %d steps and the on-screen window; did you mean a goal side that is open, or a closer actor?", scene->name, stepIndex, sStepKindNames[step->kind], walks[i].actor, mover->currentCoords.x, mover->currentCoords.y, goalX, goalY, GetCollisionAtCoords(mover, goalX, goalY, SceneDirectionToward(mover->currentCoords.x, mover->currentCoords.y, goalX, goalY)), SCENE_MAX_PATH)
        {
            return FALSE;
        }
        // Built now, while the path is in the shared buffer; nothing starts until every walker has a path.
        if (lengths[i] != 0)
            SceneBuildWalkScript(sWalkScript[i], sWalkDirs, lengths[i], walks[i].slide);
    }
    for (i = 0; i < numWalks; i++)
    {
        if (lengths[i] == 0)
            continue;
        ScriptMovement_StartObjectMovementScript(GetActorLocalId(scene, walks[i].actor), gSaveBlock1Ptr->location.mapNum, gSaveBlock1Ptr->location.mapGroup, sWalkScript[i]);
        started = TRUE;
    }
    return started;
}

static s32 RingTileScore(void *context, s16 x, s16 y)
{
    struct ObjectEvent *mover = context;
    u32 behavior;

    if (GetCollisionAtCoords(mover, x, y, DIR_NORTH) != COLLISION_NONE)
        return -1;
    behavior = MapGridGetMetatileBehaviorAt(x, y);
    return MetatileBehavior_IsTallGrass(behavior) || MetatileBehavior_IsLongGrass(behavior) ? 1 : 0;
}

// The leader and chaser each walk to a tile of a ring found about halfway between the leader and the target, the
// chaser `lag` tiles behind, then run laps of it. Starts nothing and returns FALSE on failure.
bool32 StartChaseLoop(const struct Scene *scene, const struct SceneStep *step, u32 stepIndex)
{
    struct ObjectEvent *objects[2] = {GetActorObject(scene, step->actor), GetActorObject(scene, step->chaser)};
    struct SceneRing ring;
    u32 startIndex[2], length, i, nearest = 0, nearestDistance = 0xFFFF;
    s16 avoidX, avoidY;
    bool32 ok;
    u8 rangeX[2], rangeY[2];

    GetTargetTile(scene, &step->target, &avoidX, &avoidY);
    for (i = 0; i < 2; i++)
    {
        rangeX[i] = objects[i]->range.rangeX;
        rangeY[i] = objects[i]->range.rangeY;
        // Scripted walks ignore the wander range, but the collision check does not.
        objects[i]->range.rangeX = objects[i]->range.rangeY = 0;
    }
    ok = SceneFindRing((objects[0]->currentCoords.x + avoidX) / 2, (objects[0]->currentCoords.y + avoidY) / 2, 3, avoidX, avoidY, step->avoidRadius, RingTileScore, objects[0], &ring);
    assertf(ok, "scene %s step %d (chase_loop): no free ring of 3x3 to 4x3 tiles within 3 tiles of the midpoint between actor slot %d and (%d, %d), more than %d tiles from it; did you mean an open area there? (route generation must guarantee one)", scene->name, stepIndex, step->actor, avoidX, avoidY, step->avoidRadius)
    {
        ok = FALSE;
    }
    if (ok)
    {
        length = SceneRingLength(&ring);
        for (i = 0; i < length; i++)
        {
            s16 x, y;
            u32 distance;

            SceneRingTile(&ring, i, &x, &y);
            distance = AbsDiff(x, objects[0]->currentCoords.x) + AbsDiff(y, objects[0]->currentCoords.y);
            if (distance < nearestDistance)
            {
                nearestDistance = distance;
                nearest = i;
            }
        }
        startIndex[0] = nearest;
        startIndex[1] = (nearest + length - step->lag % length) % length;
    }
    for (i = 0; ok && i < 2; i++)
    {
        struct WalkSearch search = {objects[i], 1u << (objects[1 - i] - gObjectEvents)};
        s16 goalX, goalY;
        u32 approach, total;

        SceneRingTile(&ring, startIndex[i], &goalX, &goalY);
        approach = SceneFindPath(objects[i]->currentCoords.x, objects[i]->currentCoords.y, goalX, goalY, CanWalkerStep, &search, sWalkDirs);
        total = approach == SCENE_PATH_NONE ? 0 : approach + step->laps * length;
        assertf(approach != SCENE_PATH_NONE && total <= SCENE_MAX_PATH, "scene %s step %d (chase_loop): actor at (%d, %d) cannot reach its ring tile (%d, %d), or needs more than %d steps with %d laps of %d; did you mean fewer laps or a closer ring?", scene->name, stepIndex, objects[i]->currentCoords.x, objects[i]->currentCoords.y, goalX, goalY, SCENE_MAX_PATH, step->laps, length)
        {
            ok = FALSE;
            break;
        }
        SceneRingDirs(&ring, startIndex[i], step->laps * length, sWalkDirs + approach);
        SceneBuildWalkScript(sWalkScript[i], sWalkDirs, total, FALSE);
    }
    if (ok)
    {
        ScriptMovement_StartObjectMovementScript(GetActorLocalId(scene, step->actor), gSaveBlock1Ptr->location.mapNum, gSaveBlock1Ptr->location.mapGroup, sWalkScript[0]);
        ScriptMovement_StartObjectMovementScript(GetActorLocalId(scene, step->chaser), gSaveBlock1Ptr->location.mapNum, gSaveBlock1Ptr->location.mapGroup, sWalkScript[1]);
    }
    for (i = 0; i < 2; i++)
    {
        objects[i]->range.rangeX = rangeX[i];
        objects[i]->range.rangeY = rangeY[i];
    }
    return ok;
}

static void StartFaceAction(const struct Scene *scene, u32 slot, u8 action)
{
    sFaceScript[slot][0] = action;
    sFaceScript[slot][1] = MOVEMENT_ACTION_STEP_END;
    ScriptMovement_StartObjectMovementScript(GetActorLocalId(scene, slot), gSaveBlock1Ptr->location.mapNum, gSaveBlock1Ptr->location.mapGroup, sFaceScript[slot]);
}

bool32 StartFace(const struct Scene *scene, const struct SceneStep *step)
{
    struct ObjectEvent *object;
    s16 x, y;
    enum Direction dir;

    if (!HasActorSlot(scene, step->actor))
        return FALSE;
    object = GetActorObject(scene, step->actor);
    GetTargetTile(scene, &step->target, &x, &y);
    dir = SceneDirectionToward(object->currentCoords.x, object->currentCoords.y, x, y);
    if (dir == DIR_NONE)
        return FALSE;
    StartFaceAction(scene, step->actor, GetFaceDirectionMovementAction(dir));
    return TRUE;
}

bool32 StartFaceOriginal(const struct Scene *scene, const struct SceneStep *step)
{
    if (!HasActorSlot(scene, step->actor))
        return FALSE;
    StartFaceAction(scene, step->actor, MOVEMENT_ACTION_FACE_ORIGINAL_DIRECTION);
    return TRUE;
}

bool32 StartJump(const struct Scene *scene, const struct SceneStep *step)
{
    u8 *script;

    if (!HasActorSlot(scene, step->actor))
        return FALSE;
    script = sJumpScript[step->actor];
    *script++ = MOVEMENT_ACTION_DELAY_8;
    *script++ = MOVEMENT_ACTION_DISABLE_JUMP_LANDING_GROUND_EFFECT;
    *script++ = GetJumpInPlaceMovementAction(GetActorObject(scene, step->actor)->facingDirection);
    *script++ = MOVEMENT_ACTION_DELAY_8;
    *script = MOVEMENT_ACTION_STEP_END;
    ScriptMovement_StartObjectMovementScript(GetActorLocalId(scene, step->actor), gSaveBlock1Ptr->location.mapNum, gSaveBlock1Ptr->location.mapGroup, sJumpScript[step->actor]);
    return TRUE;
}

bool32 StartHop(const struct Scene *scene, const struct SceneStep *step)
{
    u8 *script;

    if (!HasActorSlot(scene, step->actor))
        return FALSE;
    script = sJumpScript[step->actor]; // a hop and a jump are never in flight for one actor together
    PlaySE(SE_LEDGE);
    *script++ = GetJumpMovementAction(step->direction);
    *script++ = MOVEMENT_ACTION_DELAY_16;
    *script++ = MOVEMENT_ACTION_DELAY_16;
    *script++ = MOVEMENT_ACTION_DELAY_16;
    *script = MOVEMENT_ACTION_STEP_END;
    ScriptMovement_StartObjectMovementScript(GetActorLocalId(scene, step->actor), gSaveBlock1Ptr->location.mapNum, gSaveBlock1Ptr->location.mapGroup, sJumpScript[step->actor]);
    return TRUE;
}

void PlaceActor(const struct Scene *scene, const struct SceneStep *step)
{
    SceneLocalId localId = GetActorLocalId(scene, step->actor);
    u8 mapNum = gSaveBlock1Ptr->location.mapNum, mapGroup = gSaveBlock1Ptr->location.mapGroup;
    s16 x, y;

    if (GetObjectEventIdByLocalId(localId) >= OBJECT_EVENTS_COUNT)
    {
        // The spawn ignores the object's hide flag, like the addobject command.
        TrySpawnObjectEvent(localId, mapNum, mapGroup);
        assertf(GetObjectEventIdByLocalId(localId) < OBJECT_EVENTS_COUNT, "scene %s: place could not spawn local id %d; did you mean an object that this map's template list has?", scene->name, localId)
        {
            return;
        }
    }
    GetTargetTile(scene, &step->target, &x, &y);
    TryMoveObjectEventToMapCoords(localId, mapNum, mapGroup, x - MAP_OFFSET, y - MAP_OFFSET);
}
