#ifndef GUARD_NPC_TALK_H
#define GUARD_NPC_TALK_H

/**
 * Generic NPC talk (design_city_npcs.md, "NPC dialogue"): what a city NPC with no story text of its own says.
 *
 * WriteGenericNpcTalk() picks one line from the text pools for (county, building role, NPC local id, main-story-
 * index) and stores nothing: the choice is an identity hash of those four, so an NPC says the same thing every
 * time while the main-story-index holds, and a different NPC (or state) may say something else. In order:
 *
 * 0. Tutorial talk: while the main-story-index is in block 0 or 1, every NPC at a topic's carrier place (see
 *    GetTutorialCarrier: the first two routes, and places of the first two cities) says one of the topic's
 *    lines (vanilla's Oldale NPCs'), so the topics stay in the first counties however the rest is shuffled.
 * 1. Thank-you: once the main-story-index is past every beat the county hosts, some NPCs thank the player.
 * 2. Gym talk: an NPC in a GYM names the leader and type and gives a tip for that type.
 * 3. Building talk: an NPC in a building says a line of that building role's pool.
 * 4. Babble: one in three of the rest says a line of the babble pool (no place or story named).
 * 5. Theme talk: an NPC outdoors (or one in four of those in buildings) says a line of the city's theme pool.
 *
 * Arc hints are not here: each Pokémon Center's news NPC (`Common_EventScript_PokemonCenterNews`) gives them.
 *
 * Every pool is complete: a role or theme without lines asserts, rather than falling back to silence. Lines may
 * use {HINT_CITY}; output is line-broken for the field message box.
 */

#include "global.h"

enum NpcTalkKind
{
    NPC_TALK_THANKS,
    NPC_TALK_TUTORIAL,
    NPC_TALK_GYM,
    NPC_TALK_ROLE,
    NPC_TALK_THEME,
    NPC_TALK_BABBLE,
};

// What a Pokémon says (`cryLine`, "SPECIES: cry") and, for some, what its owner says (`ownerLine`, else NULL).
// A species has one entry per distinct cry (Emerald has six Zigzagoon cries), each with its own optional owner. A
// generated map places the pair as one generic NPC with a follower; nothing places them yet.
struct NpcMonTalk
{
    u16 species;
    const u8 *ownerLine;
    const u8 *cryLine;
};

u32 GetNpcMonTalkCount(void);
const struct NpcMonTalk *GetNpcMonTalk(u32 index);
u32 CountNpcMonTalk(u32 species); // 0 for a species with none
const struct NpcMonTalk *PickNpcMonTalk(u32 species, u32 pick); // entry pick % count, or NULL when there is none

// Pools, for tests and tools. Sizes are 0 for an index without a pool. A theme or role pool is its hand-written
// lines, then the Kanto and Hoenn ones extracted by tools/misc/extract_npc_talk.py; the babble pool (lines that name no
// place, said by any NPC with no better text) is all extracted.
u32 GetNpcBabblePoolSize(void);
const u8 *GetNpcBabbleLine(u32 pick);
u32 GetNpcThemePoolSize(u32 theme);
const u8 *GetNpcThemeLine(u32 theme, u32 pick);
u32 GetNpcRolePoolSize(u32 role); // role is one BuildingRole bit
const u8 *GetNpcRoleLine(u32 role, u32 pick);
u32 GetNpcTutorialLineCount(void);
const u8 *GetNpcTutorialLine(u32 index, u32 *topic); // enum TutorialTopic
u32 GetNpcThanksPoolSize(void);
const u8 *GetNpcThanksLine(u32 pick);
const u8 *GetNpcGymTypeTip(u32 type); // NULL for a type no gym uses

// Writes the talk of the NPC and returns its enum NpcTalkKind. `role` is the BuildingRole bit of the building
// the NPC stands in, 0 outdoors. The county must have a city.
u32 WriteGenericNpcTalk(u8 *dst, u32 county, u32 role, u32 localId, u32 mainIndex);

// As WriteGenericNpcTalk for an NPC standing on the route tile at region cell (x, y), which has no city and
// may be in a cityless county: the pool is the route county's (the nearest city's, for a cityless one) and
// {HINT_CITY} is the nearest city. Never NPC_TALK_GYM or NPC_TALK_ROLE.
u32 WriteRouteNpcTalk(u8 *dst, u32 x, u32 y, u32 localId, u32 mainIndex);

// The how-to-play topics, in the order the player needs them (design_city_npcs.md, "Tutorial topics").
enum TutorialTopic
{
    TUTORIAL_TOPIC_GRASS,
    TUTORIAL_TOPIC_HEALING,
    TUTORIAL_TOPIC_POTION,
    TUTORIAL_TOPIC_PARTY_ORDER,
    TUTORIAL_TOPIC_LEVELLING,
    TUTORIAL_TOPIC_PC,
    NUM_TUTORIAL_TOPICS,
};

// Where a topic is said: every NPC of the place says it while the tutorial lasts. A route carrier is the
// route between countyA and countyB; a building carrier is countyA's building of `role` (0 outdoors).
struct TutorialCarrier
{
    u8 isRoute;
    u8 countyA;
    u8 countyB;
    u16 role;
};

// A pure function of the region header (the counties of story indices 0 to 2), so it is the same on every seed.
struct TutorialCarrier GetTutorialCarrier(u32 topic);

#endif // GUARD_NPC_TALK_H
