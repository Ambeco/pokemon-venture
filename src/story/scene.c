#include "global.h"
#include "assertf.h"
#include "battle_setup.h"
#include "list_menu.h"
#include "malloc.h"
#include "scene.h"
#include "scene_internal.h"
#include "chapter.h"
#include "event_data.h"
#include "event_object_movement.h"
#include "field_door.h"
#include "field_player_avatar.h"
#include "field_screen_effect.h"
#include "fieldmap.h"
#include "metatile_behavior.h"
#include "overworld.h"
#include "script.h"
#include "script_menu.h"
#include "script_movement.h"
#include "script_pokemon_util.h"
#include "sound.h"
#include "rival.h"
#include "string_util.h"
#include "text.h"
#include "constants/battle_setup.h"
#include "constants/event_objects.h"
#include "constants/event_object_movement.h"
#include "constants/flags.h"
#include "constants/maps.h"
#include "constants/songs.h"
#include "constants/map_event_ids.h"
#include "constants/scenes.h"
#include "constants/items.h"
#include "constants/script_menu.h"
#include "constants/vars.h"
#include "region_county.h"

extern const u8 Scene_EventScript_RunTriggered[];

u32 SceneGetStage(u16 stageVar)
{
    if (stageVar & SCENE_STAGE_CHAPTER_FLAG)
        return GetCountySlotStage((stageVar >> 4) & 0xFF, stageVar & 0xF);
    return VarGet(stageVar);
}

void SceneSetStage(u16 stageVar, u32 value)
{
    if (stageVar & SCENE_STAGE_CHAPTER_FLAG)
        SetCountySlotStage((stageVar >> 4) & 0xFF, stageVar & 0xF, value);
    else
        VarSet(stageVar, value);
}

#include "data/scenes.h"

EWRAM_DATA u8 sFaceScript[SCENE_MAX_ACTORS][2] = {0};
struct SceneFrame
{
    const struct SceneStep *steps;
    u8 numSteps;
    u8 index; // the next step to run
};

static EWRAM_DATA const struct Scene *sScene = NULL;
static EWRAM_DATA struct SceneFrame sFrames[SCENE_MAX_DEPTH] = {0}; // [0] is the scene's list; a branch pushes one
static EWRAM_DATA u8 sDepth = 0;
static EWRAM_DATA const struct SceneStep *sPendingStep = NULL; // the ask, give, battle or custom step the driver is running
static EWRAM_DATA bool8 sPauseActive = FALSE;
static EWRAM_DATA u8 sPauseLeft = 0;
static EWRAM_DATA bool8 sPlayerLocked = FALSE;
static EWRAM_DATA bool8 sArrivalPending = FALSE;
static EWRAM_DATA struct SceneAnchor sNextAnchor = {0}; // chosen by a trigger for the scene it is about to start
EWRAM_DATA struct SceneAnchor sAnchor = {0};

const char *const sStepKindNames[SCENE_STEP_KIND_COUNT] =
{
    [SCENE_STEP_LOCK_PLAYER] = "lock_player",
    [SCENE_STEP_UNLOCK_PLAYER] = "unlock_player",
    [SCENE_STEP_FACE] = "face",
    [SCENE_STEP_FACE_ORIGINAL] = "face_original",
    [SCENE_STEP_WALK] = "walk",
    [SCENE_STEP_PARALLEL_WALK] = "parallel_walk",
    [SCENE_STEP_SAY] = "say",
    [SCENE_STEP_HIDE] = "hide",
    [SCENE_STEP_SHOW] = "show",
    [SCENE_STEP_JUMP] = "jump",
    [SCENE_STEP_ADVANCE] = "advance",
    [SCENE_STEP_DOOR_OPEN] = "door_open",
    [SCENE_STEP_DOOR_CLOSE] = "door_close",
    [SCENE_STEP_WARP] = "warp",
    [SCENE_STEP_PLACE] = "place",
    [SCENE_STEP_SET_FLAG] = "set_flag",
    [SCENE_STEP_CLEAR_FLAG] = "clear_flag",
    [SCENE_STEP_HOP] = "hop",
    [SCENE_STEP_PAUSE] = "pause",
    [SCENE_STEP_CHASE_LOOP] = "chase_loop",
    [SCENE_STEP_ASK_YES_NO] = "ask_yes_no",
    [SCENE_STEP_ASK_CHOICE] = "ask_choice",
    [SCENE_STEP_GIVE] = "give",
    [SCENE_STEP_BATTLE] = "battle",
    [SCENE_STEP_MUSIC] = "music",
    [SCENE_STEP_CUSTOM] = "custom",
};

const struct Scene *GetScene(u32 sceneId)
{
    assertf(sceneId < SCENE_COUNT, "scene id %d is not a scene (there are %d); did you set VAR_0x8004 before calling Scene_EventScript_Run?", sceneId, SCENE_COUNT)
    {
        return NULL;
    }
    return sScenes[sceneId];
}

const struct SceneTrigger *SceneFindTriggerAt(u32 mapGroup, u32 mapNum, s16 playerX, s16 playerY, bool32 mapJustLoaded)
{
    return SceneFindTrigger(sSceneTriggers, ARRAY_COUNT(sSceneTriggers), mapGroup, mapNum, playerX, playerY, mapJustLoaded);
}

const struct SceneTrigger *SceneGetTriggers(u32 *count)
{
    *count = ARRAY_COUNT(sSceneTriggers);
    return sSceneTriggers;
}

void SceneNotifyMapLoaded(void)
{
    sArrivalPending = TRUE;
}

const struct SceneTrigger *SceneArmTrigger(const struct SceneTrigger *table, u32 count, bool32 mapJustLoaded)
{
    struct ObjectEvent *player = &gObjectEvents[gPlayerAvatar.objectEventId];
    const struct SceneTrigger *trigger;
    const struct WarpEvent *door;

    trigger = SceneFindTrigger(table, count, gSaveBlock1Ptr->location.mapGroup, gSaveBlock1Ptr->location.mapNum, player->currentCoords.x, player->currentCoords.y, mapJustLoaded);
    if (trigger == NULL)
        return NULL;
    if (!SceneTriggerHasDoor(trigger->kind))
    {
        sNextAnchor.set = FALSE;
    }
    else
    {
        door = &gMapHeader.events->warps[trigger->doorWarp];
        sNextAnchor = (struct SceneAnchor){
            .x = door->x + MAP_OFFSET,
            .y = door->y + MAP_OFFSET,
            .warp = trigger->doorWarp,
            .facing = trigger->doorFacing,
            .set = TRUE,
        };
    }
    return trigger;
}

bool8 SceneTryStartTrigger(bool32 tookStep)
{
    const struct SceneTrigger *trigger;
    bool32 mapJustLoaded = sArrivalPending;

    if (!tookStep && !sArrivalPending)
        return FALSE;
    sArrivalPending = FALSE;
    trigger = SceneArmTrigger(sSceneTriggers, ARRAY_COUNT(sSceneTriggers), mapJustLoaded);
    if (trigger == NULL)
        return FALSE;
    gSpecialVar_0x8004 = trigger->sceneId;
    ScriptContext_SetupScript(Scene_EventScript_RunTriggered);
    return TRUE;
}

static void WarpThroughAnchor(const struct Scene *scene, bool32 silent)
{
    const struct WarpEvent *door;

    assertf(sAnchor.set && sAnchor.warp < gMapHeader.events->warpCount, "scene %s: warp needs an anchor door; did you mean to start it from a trigger in sSceneTriggers?", scene->name)
    {
        return;
    }
    door = &gMapHeader.events->warps[sAnchor.warp];
    SetWarpDestination(door->mapGroup, door->mapNum, door->warpId, -1, -1);
    if (silent)
        DoDiveWarp();
    else
        DoWarp();
    ResetInitialPlayerAvatarState();
}

static bool32 IsOnSceneMap(const struct Scene *scene)
{
    u32 map;

    if (scene->map == SCENE_MAP_NONE)
        return TRUE;
    map = SCENE_MAP_ID(scene->map);
    return gSaveBlock1Ptr->location.mapGroup == MAP_GROUP(map) && gSaveBlock1Ptr->location.mapNum == MAP_NUM(map);
}

static void BeginScene(const struct Scene *scene)
{
    if (scene != NULL)
    {
        assertf(IsOnSceneMap(scene), "scene %s began on map %d.%d, but its actors are on map %d.%d; did you mean to start it there, or to change Scene.map?",
                scene->name, gSaveBlock1Ptr->location.mapGroup, gSaveBlock1Ptr->location.mapNum, MAP_GROUP(SCENE_MAP_ID(scene->map)), MAP_NUM(SCENE_MAP_ID(scene->map)))
        {
            scene = NULL;
        }
    }
    sScene = scene;
    sDepth = 0;
    if (scene != NULL)
    {
        sFrames[0].steps = scene->steps;
        sFrames[0].numSteps = scene->numSteps;
        sFrames[0].index = 0;
    }
    sPendingStep = NULL;
    sPlayerLocked = FALSE;
    sPauseActive = FALSE;
    sAnchor = sNextAnchor;
    sNextAnchor.set = FALSE;
}

void SceneBegin(void)
{
    BeginScene(GetScene(gSpecialVar_0x8004));
}

void SceneBeginScene(const struct Scene *scene)
{
    BeginScene(scene);
}

// The number of the step being run in the current frame, for failure messages.
#define STEP_NUMBER() (sFrames[sDepth].index - 1)

static void PushBranch(const struct SceneBranch *branch)
{
    if (branch->numSteps == 0)
        return;
    assertf(sDepth + 1 < SCENE_MAX_DEPTH, "scene %s nests branches deeper than SCENE_MAX_DEPTH (%d); did you mean to flatten a branch or raise the limit?", sScene->name, SCENE_MAX_DEPTH)
    {
        return;
    }
    sDepth++;
    sFrames[sDepth].steps = branch->steps;
    sFrames[sDepth].numSteps = branch->numSteps;
    sFrames[sDepth].index = 0;
}

// Ends the scene where it stands, without advancing it (a branch pushed afterwards still runs).
static void AbortScene(void)
{
    sDepth = 0;
    sFrames[0].index = sFrames[0].numSteps;
}

static u32 StartAsk(const struct Scene *scene, const struct SceneStep *step)
{
    u32 i;

    if (step->kind == SCENE_STEP_ASK_YES_NO)
    {
        assertf(step->numBranches == 2 && step->branches != NULL, "scene %s step %d (ask_yes_no) has %d branches; it needs exactly 2, yes then no (use SCENE_EMPTY_BRANCH for one that does nothing)", scene->name, STEP_NUMBER(), step->numBranches)
        {
            return SCENE_RESULT_NEXT;
        }
        StringExpandPlaceholders(gStringVar4, step->text);
        sPendingStep = step;
        return SCENE_RESULT_ASK_YES_NO;
    }
    assertf(step->numBranches >= 2 && step->numBranches <= SCENE_MAX_CHOICES && step->branches != NULL, "scene %s step %d (ask_choice) has %d choices; it needs 2 to %d (for one, use `say`)", scene->name, STEP_NUMBER(), step->numBranches, SCENE_MAX_CHOICES)
    {
        return SCENE_RESULT_NEXT;
    }
    StringExpandPlaceholders(gStringVar4, step->text);
    for (i = 0; i < step->numBranches; i++)
    {
        struct ListMenuItem item;
        u8 *name;

        assertf(step->branches[i].label != NULL, "scene %s step %d (ask_choice): choice %d has no label; did you mean SCENE_BRANCH(label, steps) or SCENE_EMPTY_BRANCH(label)?", scene->name, STEP_NUMBER(), i)
        {
            if (i > 0)
                MultichoiceDynamic_DestroyStack(); // the labels pushed so far
            return SCENE_RESULT_NEXT;
        }
        name = Alloc(100); // like dynmultipush's copy, the menu owns it

        StringExpandPlaceholders(name, step->branches[i].label);
        item.name = name;
        item.id = i;
        MultichoiceDynamic_PushElement(item);
    }
    sPendingStep = step;
    return SCENE_RESULT_ASK_CHOICE;
}

void SceneTakeAnswer(void)
{
    const struct SceneStep *step = sPendingStep;
    u32 answer = gSpecialVar_Result;

    sPendingStep = NULL;
    assertf(step != NULL, "SceneTakeAnswer ran with no ask or give pending; did you call it outside Scene_EventScript_Run?")
    {
        return;
    }
    switch (step->kind)
    {
    case SCENE_STEP_ASK_YES_NO:
        PushBranch(&step->branches[answer ? 0 : 1]);
        break;
    case SCENE_STEP_ASK_CHOICE:
        assertf(answer < step->numBranches, "scene %s ask_choice answered %d but has %d choices; did the menu allow B (answer %d)?", sScene->name, answer, step->numBranches, MULTI_B_PRESSED)
        {
            AbortScene();
            break;
        }
        PushBranch(&step->branches[answer]);
        break;
    case SCENE_STEP_GIVE:
        if (gSpecialVar_0x8007 == TRUE)
            break;
        // The item was not received, so nothing after this may advance the stage, or the item would be lost for good:
        // the bag-full branch (if any) is the last thing the scene runs.
        AbortScene();
        if (step->numBranches > 0 && step->branches != NULL)
            PushBranch(&step->branches[0]);
        break;
    default:
        assertf(FALSE, "SceneTakeAnswer ran for step kind %d, which asks nothing", step->kind)
        {
            break;
        }
    }
}

static u32 StartGive(const struct SceneStep *step)
{
    gSpecialVar_0x8000 = step->item;
    gSpecialVar_0x8001 = step->quantity;
    sPendingStep = step;
    return SCENE_RESULT_GIVE;
}

static u32 PrepareBattle(const struct Scene *scene, const struct SceneStep *step)
{
    if (step->species != 0)
    {
        CreateScriptedWildMon(step->species, step->level, ITEM_NONE);
    }
    else
    {
        assertf(step->text != NULL, "scene %s step %d (battle) has trainer %d but no defeat text; did you mean SCENE_BATTLE_TRAINER(trainer, text)?", scene->name, STEP_NUMBER(), step->trainer)
        {
            return SCENE_RESULT_NEXT;
        }
    }
    sPendingStep = step;
    return SCENE_RESULT_BATTLE;
}

void SceneLoadGive(void)
{
    const struct SceneStep *step = sPendingStep;

    assertf(step != NULL && step->kind == SCENE_STEP_GIVE, "SceneLoadGive ran with no give step pending; did you call it outside Scene_EventScript_Run?")
    {
        return;
    }
    gSpecialVar_0x8000 = step->item;
    gSpecialVar_0x8001 = step->quantity;
}

void SceneStartBattle(void)
{
    const struct SceneStep *step = sPendingStep;

    sPendingStep = NULL;
    assertf(step != NULL && step->kind == SCENE_STEP_BATTLE, "SceneStartBattle ran with no battle step pending; did you call it outside Scene_EventScript_Run?")
    {
        return;
    }
    if (step->species != 0)
    {
        BattleSetup_StartScriptedWildBattle();
        return;
    }
    InitTrainerBattleParameter();
    TRAINER_BATTLE_PARAM.mode = TRAINER_BATTLE_SINGLE_NO_INTRO_TEXT;
    TRAINER_BATTLE_PARAM.playMusicA = TRUE;
    TRAINER_BATTLE_PARAM.opponentA = step->rival ? GetRivalTrainer(step->trainer) : step->trainer;
    TRAINER_BATTLE_PARAM.defeatTextA = (u8 *)step->text;
    PlayTrainerEncounterMusic();
    BattleSetup_StartTrainerBattle();
}

void SceneCallCustom(struct ScriptContext *ctx)
{
    const struct SceneStep *step = sPendingStep;

    sPendingStep = NULL;
    assertf(step != NULL && step->script != NULL, "scene custom step has no script; did you mean SCENE_CUSTOM(EventScript_Name)?")
    {
        return;
    }
    ScriptCall(ctx, step->script);
}

static u32 RunStep(const struct Scene *scene, const struct SceneStep *step)
{
    switch (step->kind)
    {
    case SCENE_STEP_LOCK_PLAYER:
        sPlayerLocked = TRUE;
        return SCENE_RESULT_LOCK;
    case SCENE_STEP_UNLOCK_PLAYER:
        sPlayerLocked = FALSE;
        return SCENE_RESULT_UNLOCK;
    case SCENE_STEP_FACE:
        return StartFace(scene, step) ? SCENE_RESULT_WAIT_MOVEMENT : SCENE_RESULT_NEXT;
    case SCENE_STEP_FACE_ORIGINAL:
        sFaceScript[step->actor][0] = MOVEMENT_ACTION_FACE_ORIGINAL_DIRECTION;
        sFaceScript[step->actor][1] = MOVEMENT_ACTION_STEP_END;
        ScriptMovement_StartObjectMovementScript(GetActorLocalId(scene, step->actor), gSaveBlock1Ptr->location.mapNum, gSaveBlock1Ptr->location.mapGroup, sFaceScript[step->actor]);
        return SCENE_RESULT_WAIT_MOVEMENT;
    case SCENE_STEP_WALK:
    case SCENE_STEP_PARALLEL_WALK:
        return StartWalks(scene, step, STEP_NUMBER()) ? SCENE_RESULT_WAIT_MOVEMENT : SCENE_RESULT_NEXT;
    case SCENE_STEP_JUMP:
        StartJump(scene, step);
        return SCENE_RESULT_WAIT_MOVEMENT;
    case SCENE_STEP_SAY:
        StringExpandPlaceholders(gStringVar4, step->text);
        return SCENE_RESULT_SAY;
    case SCENE_STEP_HIDE:
    case SCENE_STEP_SHOW:
        GetActorObject(scene, step->actor)->invisible = step->kind == SCENE_STEP_HIDE;
        return SCENE_RESULT_NEXT;
    case SCENE_STEP_ADVANCE:
        SceneSetStage(scene->stageVar, step->stage);
        return SCENE_RESULT_NEXT;
    case SCENE_STEP_SET_FLAG:
        FlagSet(step->flag);
        return SCENE_RESULT_NEXT;
    case SCENE_STEP_CLEAR_FLAG:
        FlagClear(step->flag);
        return SCENE_RESULT_NEXT;
    case SCENE_STEP_PLACE:
        PlaceActor(scene, step);
        return SCENE_RESULT_NEXT;
    case SCENE_STEP_PAUSE:
        if (!sPauseActive)
        {
            sPauseActive = TRUE;
            sPauseLeft = step->pause;
        }
        if (sPauseLeft == 0)
        {
            sPauseActive = FALSE;
            return SCENE_RESULT_NEXT;
        }
        sPauseLeft--;
        sFrames[sDepth].index--; // stay on this step until the wait is over
        return SCENE_RESULT_DELAY;
    case SCENE_STEP_MUSIC:
        if (step->song != 0)
        {
            Overworld_SetSavedMusic(step->song);
            PlayNewMapMusic(step->song);
        }
        else
        {
            Overworld_ChangeMusicToDefault();
        }
        return SCENE_RESULT_NEXT;
    case SCENE_STEP_CHASE_LOOP:
        return StartChaseLoop(scene, step, STEP_NUMBER()) ? SCENE_RESULT_WAIT_MOVEMENT : SCENE_RESULT_NEXT;
    case SCENE_STEP_HOP:
        StartHop(scene, step);
        return SCENE_RESULT_WAIT_MOVEMENT;
    case SCENE_STEP_DOOR_OPEN:
    case SCENE_STEP_DOOR_CLOSE:
    {
        s16 x, y;
        struct SceneTarget door = {SCENE_ACTOR_ANCHOR, SCENE_SIDE_SELF};

        GetTargetTile(scene, &door, &x, &y);
        if (step->kind == SCENE_STEP_DOOR_OPEN)
        {
            PlaySE(GetDoorSoundEffect(x, y));
            FieldAnimateDoorOpen(x, y);
        }
        else
        {
            FieldAnimateDoorClose(x, y);
        }
        return SCENE_RESULT_WAIT_DOOR;
    }
    case SCENE_STEP_WARP:
        WarpThroughAnchor(scene, step->silent);
        return SCENE_RESULT_WARP;
    case SCENE_STEP_ASK_YES_NO:
    case SCENE_STEP_ASK_CHOICE:
        return StartAsk(scene, step);
    case SCENE_STEP_GIVE:
        return StartGive(step);
    case SCENE_STEP_BATTLE:
        return PrepareBattle(scene, step);
    case SCENE_STEP_CUSTOM:
        sPendingStep = step;
        return SCENE_RESULT_CUSTOM;
    default:
        assertf(FALSE, "scene %s step %d: step kind %s is unknown; did you mean one of enum SceneStepKind, or `custom` for a one-off?", scene->name, STEP_NUMBER(), step->kind < SCENE_STEP_KIND_COUNT ? sStepKindNames[step->kind] : "(unknown)")
        {
            return SCENE_RESULT_NEXT;
        }
    }
    return SCENE_RESULT_NEXT;
}

void SceneNextStep(void)
{
    struct SceneFrame *frame;

    if (sScene == NULL)
    {
        gSpecialVar_Result = SCENE_RESULT_END;
        return;
    }
    while (sDepth > 0 && sFrames[sDepth].index >= sFrames[sDepth].numSteps)
        sDepth--;
    frame = &sFrames[sDepth];
    if (frame->index >= frame->numSteps)
    {
        // A scene that locks the player must unlock before it ends; do it here rather than leave them stuck.
        gSpecialVar_Result = sPlayerLocked ? SCENE_RESULT_UNLOCK : SCENE_RESULT_END;
        sPlayerLocked = FALSE;
        return;
    }
    gSpecialVar_Result = RunStep(sScene, &frame->steps[frame->index++]);
}
