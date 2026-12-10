#include "global.h"
#include "test/test.h"
#include "test/overworld_script.h"
#include "test/seed_sweep.h"
#include "region_route.h"
#include "main_beats.h"
#include "constants/characters.h"
#include "constants/pokemon.h"
#include "constants/region_map_sections.h"
#include "constants/script_commands.h"
#include "constants/species.h"
#include "data.h"
#include "battle_main.h"
#include "event_data.h"
#include "line_break.h"
#include "npc_talk.h"
#include "plot_stage.h"
#include "region_city.h"
#include "region_county.h"
#include "region_tile.h"
#include "string_util.h"
#include "chapter.h"
#include "text.h"

#define LILYCOVE COUNTY_ID(4, 0)
#define RUSTBORO COUNTY_ID(0, 1)

extern const u8 LilycoveCity_EventScript_Man3Generic[];
extern const u8 LilycoveCity_EventScript_RichBoyGeneric[];
extern const u8 RustboroCity_EventScript_WomanGeneric[];
extern const u8 RustboroCity_EventScript_TwinGeneric[];
extern const u8 Common_EventScript_GenericNpcTalk[];
extern const u8 Common_EventScript_GenericRouteNpcTalk[];
extern const u8 Route117_EventScript_Woman[];
extern const u8 Route101_EventScript_Youngster[];
extern const u8 Route101_EventScript_Boy[];
extern const u8 Route102_EventScript_Boy[];
extern const u8 Route103_EventScript_Boy[];

// The field message window's text area is 208 px wide (lines end at a newline, scroll or clear control code).
static s32 GetWidestLineWidth(const u8 *str)
{
    static EWRAM_DATA u8 sLine[300];
    s32 widest = 0;
    u32 i, n = 0;

    for (i = 0; ; i++)
    {
        u8 c = str[i];

        if (c == EOS || c == CHAR_NEWLINE || c == CHAR_PROMPT_SCROLL || c == CHAR_PROMPT_CLEAR)
        {
            sLine[n] = EOS;
            widest = max(widest, GetStringWidth(FONT_NORMAL, sLine, 0));
            n = 0;
            if (c == EOS)
                break;
        }
        else
        {
            sLine[n++] = c;
        }
    }
    return widest;
}

static bool32 ContainsString(const u8 *haystack, const u8 *needle)
{
    u32 len = StringLength(needle), i, hay = StringLength(haystack);

    for (i = 0; i + len <= hay; i++)
    {
        if (StringCompareN(haystack + i, needle, len) == 0)
            return TRUE;
    }
    return FALSE;
}

static bool32 IsGymType(u32 type)
{
    return type >= TYPE_NORMAL && type <= TYPE_FAIRY && type != TYPE_MYSTERY;
}

TEST("NpcTalk: Every city theme, building role and the thank-yous have text, and every gym type a tip")
{
    u32 n, type;

    for (n = 0; n < NUM_CITY_THEMES; n++)
    {
        EXPECT_GE(GetNpcThemePoolSize(n), 1);
        EXPECT(GetNpcThemeLine(n, 0) != NULL);
    }
    for (n = 0; n < NUM_BUILDING_ROLES; n++)
    {
        EXPECT_GE(GetNpcRolePoolSize(1u << n), 1);
        EXPECT(GetNpcRoleLine(1u << n, 0) != NULL);
    }
    EXPECT_GE(GetNpcThanksPoolSize(), 1);
    for (type = 0; type < NUMBER_OF_MON_TYPES; type++)
        EXPECT_EQ(GetNpcGymTypeTip(type) != NULL, IsGymType(type));
}

TEST("NpcTalk: Roles that are no single building bit have no pool")
{
    EXPECT_EQ(GetNpcRolePoolSize(0), 0);
    EXPECT_EQ(GetNpcRolePoolSize(BUILDING_GYM | BUILDING_MART), 0);
    EXPECT_EQ(GetNpcRolePoolSize(1u << NUM_BUILDING_ROLES), 0);
}

// Each city's own theme and thanks lines plus every role line, with the city expanded, as the game shows them.
TEST("NpcTalk: Every pool line fits the message box with every city's name")
{
    static EWRAM_DATA u8 sText[300];
    u32 county, n, pick, theme;

    for (county = 0; county < NUM_COUNTIES; county++)
    {
        if (!DoesCountyHaveCity(county))
            continue;
        // Every theme, not just the county's own: Kanto's themes are never a county's here.
        for (theme = 0; theme < NUM_CITY_THEMES; theme++)
        {
            for (pick = 0; pick < GetNpcThemePoolSize(theme); pick++)
            {
                ExpandHintTemplate(sText, GetNpcThemeLine(theme, pick), county, &(struct BeatAnchor){BEAT_ANCHOR_NPC, ROUTE_ID_NONE, ROUTE_ID_NONE, BEAT_LOCATION_NONE, 0});
                BreakStringForFieldMessage(sText);
                EXPECT_LE(GetWidestLineWidth(sText), 208);
            }
        }
        for (n = 0; n < NUM_BUILDING_ROLES; n++)
        {
            for (pick = 0; pick < GetNpcRolePoolSize(1u << n); pick++)
            {
                ExpandHintTemplate(sText, GetNpcRoleLine(1u << n, pick), county, &(struct BeatAnchor){BEAT_ANCHOR_NPC, ROUTE_ID_NONE, ROUTE_ID_NONE, BEAT_LOCATION_NONE, 0});
                BreakStringForFieldMessage(sText);
                EXPECT_LE(GetWidestLineWidth(sText), 208);
            }
        }
        for (pick = 0; pick < GetNpcThanksPoolSize(); pick++)
        {
            ExpandHintTemplate(sText, GetNpcThanksLine(pick), county, &(struct BeatAnchor){BEAT_ANCHOR_NPC, ROUTE_ID_NONE, ROUTE_ID_NONE, BEAT_LOCATION_NONE, 0});
            BreakStringForFieldMessage(sText);
            EXPECT_LE(GetWidestLineWidth(sText), 208);
        }
    }
}

// The test build has little spare EWRAM: talk goes to gStringVar4, and this is the one buffer for what it is compared with.
static EWRAM_DATA u8 sExpected[256];

static bool32 DoesLineFit(const u8 *line)
{
    ExpandHintTemplate(sExpected, line, LILYCOVE, &(struct BeatAnchor){BEAT_ANCHOR_NPC, ROUTE_ID_NONE, ROUTE_ID_NONE, BEAT_LOCATION_NONE, 0});
    BreakStringForFieldMessage(sExpected);
    return GetWidestLineWidth(sExpected) <= 208;
}

TEST("NpcTalk: Babble lines fit the message box")
{
    u32 i;

    EXPECT_GE(GetNpcBabblePoolSize(), 1);
    for (i = 0; i < GetNpcBabblePoolSize(); i++)
        EXPECT(DoesLineFit(GetNpcBabbleLine(i)));
}

TEST("NpcTalk: Every Pokémon has a cry line, an owner line only if it has one, and is found by species")
{
    u32 i, pick;

    EXPECT_GE(GetNpcMonTalkCount(), 1);
    for (i = 0; i < GetNpcMonTalkCount(); i++)
    {
        const struct NpcMonTalk *talk = GetNpcMonTalk(i);

        EXPECT(talk->species != SPECIES_NONE);
        EXPECT(talk->cryLine != NULL);
        EXPECT(DoesLineFit(talk->cryLine));
        if (talk->ownerLine != NULL)
            EXPECT(DoesLineFit(talk->ownerLine));
        EXPECT_GE(CountNpcMonTalk(talk->species), 1);
        EXPECT_EQ(PickNpcMonTalk(talk->species, 0)->species, talk->species);
    }
    EXPECT_EQ(CountNpcMonTalk(SPECIES_NONE), 0);
    EXPECT_EQ(PickNpcMonTalk(SPECIES_NONE, 0), NULL);
    // A pick wraps around the species' entries and visits each of them (Zigzagoon has several cries).
    EXPECT_GE(CountNpcMonTalk(SPECIES_ZIGZAGOON), 2);
    for (pick = 0; pick < CountNpcMonTalk(SPECIES_ZIGZAGOON); pick++)
        EXPECT_EQ(PickNpcMonTalk(SPECIES_ZIGZAGOON, pick), PickNpcMonTalk(SPECIES_ZIGZAGOON, pick + CountNpcMonTalk(SPECIES_ZIGZAGOON)));
    EXPECT_NE(PickNpcMonTalk(SPECIES_ZIGZAGOON, 0), PickNpcMonTalk(SPECIES_ZIGZAGOON, 1));
}

static bool32 IsBabbleText(const u8 *text)
{
    u32 i;

    for (i = 0; i < GetNpcBabblePoolSize(); i++)
    {
        ExpandHintTemplate(sExpected, GetNpcBabbleLine(i), LILYCOVE, &(struct BeatAnchor){BEAT_ANCHOR_NPC, ROUTE_ID_NONE, ROUTE_ID_NONE, BEAT_LOCATION_NONE, 0});
        BreakStringForFieldMessage(sExpected);
        if (StringCompare(text, sExpected) == 0)
            return TRUE;
    }
    return FALSE;
}

TEST("NpcTalk: Some city and route NPCs babble, saying a babble line")
{
    struct RegionTilePos pos;
    u32 localId, inCity = 0, onRoute = 0;

    EXPECT_EQ(FindSpecialLocationByMapSec(MAPSEC_ROUTE_117, &pos), TRUE);
    for (localId = 0; localId < 32; localId++)
    {
        if (WriteGenericNpcTalk(gStringVar4, LILYCOVE, 0, localId, 20) == NPC_TALK_BABBLE)
        {
            inCity++;
            EXPECT(IsBabbleText(gStringVar4));
        }
        if (WriteRouteNpcTalk(gStringVar4, pos.x, pos.y, localId, 20) == NPC_TALK_BABBLE)
        {
            onRoute++;
            EXPECT(IsBabbleText(gStringVar4));
        }
    }
    EXPECT_GT(inCity, 0);
    EXPECT_GT(onRoute, 0);
}

// TRUE iff `text` is a line of the topic as an NPC whose nearest city is hintCounty's says it.
static bool32 IsTopicText(const u8 *text, u32 topic, u32 hintCounty)
{
    u32 i, lineTopic;

    for (i = 0; i < GetNpcTutorialLineCount(); i++)
    {
        const u8 *line = GetNpcTutorialLine(i, &lineTopic);

        if (lineTopic != topic)
            continue;
        ExpandHintTemplate(sExpected, line, hintCounty, &(struct BeatAnchor){BEAT_ANCHOR_NPC, ROUTE_ID_NONE, ROUTE_ID_NONE, BEAT_LOCATION_NONE, 0});
        BreakStringForFieldMessage(sExpected);
        if (StringCompare(text, sExpected) == 0)
            return TRUE;
    }
    return FALSE;
}

static u32 GetStoryIdx(u32 county)
{
    return GetCountyHeader(county)->storyIdx; // a bit-field, which EXPECT_* cannot take directly
}

// The topic whose building carrier is (county, role), or NUM_TUTORIAL_TOPICS.
static u32 GetBuildingTopic(u32 county, u32 role)
{
    u32 topic;

    for (topic = 0; topic < NUM_TUTORIAL_TOPICS; topic++)
    {
        struct TutorialCarrier carrier = GetTutorialCarrier(topic);

        if (!carrier.isRoute && carrier.countyA == county && carrier.role == role)
            return topic;
    }
    return NUM_TUTORIAL_TOPICS;
}

static bool32 DoesBuildingNpcSayTopic(u32 topic, u32 mainIndex)
{
    struct TutorialCarrier carrier = GetTutorialCarrier(topic);
    u32 localId;

    for (localId = 0; localId < 4; localId++)
    {
        if (WriteGenericNpcTalk(gStringVar4, carrier.countyA, carrier.role, localId, mainIndex) == NPC_TALK_TUTORIAL
         && IsTopicText(gStringVar4, topic, carrier.countyA))
            return TRUE;
    }
    return FALSE;
}

static bool32 DoesRouteNpcSayTopic(u32 topic, u32 mainIndex)
{
    struct TutorialCarrier carrier = GetTutorialCarrier(topic);
    u32 side, i;

    for (side = 0; side < 2; side++)
    {
        u32 here = side ? carrier.countyB : carrier.countyA;
        u32 there = side ? carrier.countyA : carrier.countyB;

        for (i = 0; i < GetCountyRouteHalfTileCount(here, there); i++)
        {
            struct RegionTilePos pos = GetCountyRouteHalfTile(here, there, i);

            if (WriteRouteNpcTalk(gStringVar4, pos.x, pos.y, 0, mainIndex) == NPC_TALK_TUTORIAL
             && IsTopicText(gStringVar4, topic, GetNearestCityCounty(pos.x, pos.y)))
                return TRUE;
        }
    }
    return FALSE;
}

TEST("NpcTalk: Tutorial lines fit the message box, and every topic has a line and a carrier in the first three counties")
{
    u32 i, topic, lineTopic, seenTopics = 0;

    EXPECT_GE(GetNpcTutorialLineCount(), NUM_TUTORIAL_TOPICS);
    for (i = 0; i < GetNpcTutorialLineCount(); i++)
    {
        ExpandHintTemplate(sExpected, GetNpcTutorialLine(i, &lineTopic), COUNTY_ID(1, 2), &(struct BeatAnchor){BEAT_ANCHOR_NPC, ROUTE_ID_NONE, ROUTE_ID_NONE, BEAT_LOCATION_NONE, 0});
        BreakStringForFieldMessage(sExpected);
        EXPECT_LE(GetWidestLineWidth(sExpected), 208);
        EXPECT_LT(lineTopic, NUM_TUTORIAL_TOPICS);
        seenTopics |= 1u << lineTopic;
    }
    EXPECT_EQ(seenTopics, (1u << NUM_TUTORIAL_TOPICS) - 1);
    for (topic = 0; topic < NUM_TUTORIAL_TOPICS; topic++)
    {
        struct TutorialCarrier carrier = GetTutorialCarrier(topic);

        if (carrier.isRoute)
        {
            EXPECT_EQ(DoCountiesHaveRoute(carrier.countyA, carrier.countyB), TRUE);
            EXPECT_LE(GetStoryIdx(carrier.countyA), 1);
            EXPECT_LE(GetStoryIdx(carrier.countyB), 2);
        }
        else
        {
            EXPECT_LE(GetStoryIdx(carrier.countyA), 1);
            EXPECT_EQ(carrier.role == 0 || DoesCountyCityHaveBuilding(carrier.countyA, carrier.role), TRUE);
            EXPECT_EQ(GetBuildingTopic(carrier.countyA, carrier.role), topic); // one topic per place
        }
    }
}

TEST("NpcTalk: Building NPCs say tutorial talk only at their topic's carrier, and every NPC there says the topic")
{
    static const u32 sRoles[] = {0, BUILDING_HOUSE, BUILDING_MART, BUILDING_POKEMON_CENTER};
    // Houses carry no topic (a generated second city need not have one), so tutorial talk never comes from one.
    u32 county, i, localId;

    for (county = 0; county < NUM_COUNTIES; county++)
    {
        if (!DoesCountyHaveCity(county))
            continue;
        for (i = 0; i < ARRAY_COUNT(sRoles); i++)
        {
            u32 topic = GetBuildingTopic(county, sRoles[i]);

            for (localId = 0; localId < 4; localId++)
            {
                bool32 tutorial = WriteGenericNpcTalk(gStringVar4, county, sRoles[i], localId, 0) == NPC_TALK_TUTORIAL;

                EXPECT_EQ(tutorial, topic != NUM_TUTORIAL_TOPICS);
                if (tutorial)
                    EXPECT_EQ(IsTopicText(gStringVar4, topic, county), TRUE);
            }
        }
    }
}

TEST("NpcTalk: Tutorial talk lasts through main-story block 1 and then gives way to ordinary talk")
{
    u32 topic;

    for (topic = 0; topic < NUM_TUTORIAL_TOPICS; topic++)
    {
        struct TutorialCarrier carrier = GetTutorialCarrier(topic);
        bool32 early = carrier.isRoute ? DoesRouteNpcSayTopic(topic, 7) : DoesBuildingNpcSayTopic(topic, 7);
        bool32 late = carrier.isRoute ? DoesRouteNpcSayTopic(topic, 8) : DoesBuildingNpcSayTopic(topic, 8);

        EXPECT_EQ(early, TRUE);
        EXPECT_EQ(late, FALSE);
    }
}

TEST("NpcTalk: Every tutorial topic is said by some NPC before the first gym on every seed")
{
    u32 i, seed;

    FOR_EACH_SWEEP_SEED(i, seed)
    {
        u32 topic;

        for (topic = 0; topic < NUM_TUTORIAL_TOPICS; topic++)
        {
            struct TutorialCarrier carrier = GetTutorialCarrier(topic);
            u32 firstGym = GetGymSlot(1).block;

            EXPECT_LE(GetStoryIdx(carrier.countyA), firstGym);
            if (carrier.isRoute)
            {
                EXPECT_LE(GetStoryIdx(carrier.countyB), firstGym);
                EXPECT_EQ(DoesRouteNpcSayTopic(topic, 0), TRUE);
            }
            else
            {
                EXPECT_EQ(DoesBuildingNpcSayTopic(topic, 0), TRUE);
            }
        }
    }
}

TEST("NpcTalk: A route NPC anywhere on a route, in a cityless county or not, talks and fits the box")
{
    u32 county, t, localId, mainIndex;

    for (county = 0; county < NUM_COUNTIES; county++)
    {
        for (t = 0; t < GetCountyRouteTileCount(county); t++)
        {
            struct RegionTilePos pos = GetCountyRouteTile(county, t);

            for (localId = 0; localId < 3; localId++)
            {
                for (mainIndex = 0; mainIndex <= MAIN_STORY_INDEX_POSTGAME; mainIndex += MAIN_STORY_INDEX_POSTGAME / 3)
                {
                    WriteRouteNpcTalk(gStringVar4, pos.x, pos.y, localId, mainIndex);
                    EXPECT(gStringVar4[0] != EOS);
                    EXPECT_LE(GetWidestLineWidth(gStringVar4), 208);
                }
            }
        }
    }
}

TEST("NpcTalk: A route NPC in a cityless county names the nearest city")
{
    u32 county, localId, named;

    for (county = 0; county < NUM_COUNTIES; county++)
    {
        struct RegionTilePos pos;
        const u8 *name;
        u32 i;

        if (DoesCountyHaveCity(county) || GetCountyRouteTileCount(county) == 0)
            continue;
        pos = GetCountyRouteTile(county, 0);
        name = GetCountyCityName(GetNearestCityCounty(pos.x, pos.y));
        for (i = 0; name[i] != EOS && name[i] != CHAR_SPACE; i++)
            sExpected[i] = name[i]; // the first word: the line breaker may split a longer name
        sExpected[i] = EOS;
        for (localId = 0, named = 0; localId < 64; localId++)
        {
            WriteRouteNpcTalk(gStringVar4, pos.x, pos.y, localId, 0);
            named += ContainsString(gStringVar4, sExpected);
        }
        EXPECT_GT(named, 0);
    }
}

TEST("NpcTalk: The route talk special writes the talk for the map's route cell, and Route 117's woman is bound to it")
{
    static const u8 sPrefix[] = {SCR_OP_GOTO};
    struct MapHeader saved = gMapHeader;
    struct RegionTilePos pos;
    u32 i, target = 0;

    EXPECT_EQ(FindSpecialLocationByMapSec(MAPSEC_ROUTE_117, &pos), TRUE);
    gMapHeader.regionMapSectionId = MAPSEC_ROUTE_117;
    gSpecialVar_LastTalked = 5;
    gStringVar4[0] = EOS;
    RUN_OVERWORLD_SCRIPT(special ShowRouteNpcTalk;);
    gMapHeader = saved;
    EXPECT_EQ(gSpecialVar_Result, TRUE);
    WriteRouteNpcTalk(sExpected, pos.x, pos.y, 5, GetMainStoryIndex());
    EXPECT(gStringVar4[0] != EOS);
    EXPECT_EQ(StringCompare(gStringVar4, sExpected), 0);

    EXPECT_EQ(Route117_EventScript_Woman[0], sPrefix[0]);
    for (i = 0; i < 4; i++)
        target |= Route117_EventScript_Woman[1 + i] << (8 * i);
    EXPECT_EQ(target, (u32)Common_EventScript_GenericRouteNpcTalk);
}

static bool32 IsBoundToRouteTalk(const u8 *script)
{
    u32 i, target = 0;

    if (script[0] != SCR_OP_GOTO)
        return FALSE;
    for (i = 0; i < 4; i++)
        target |= script[1 + i] << (8 * i);
    return target == (u32)Common_EventScript_GenericRouteNpcTalk;
}

TEST("NpcTalk: Routes 101 to 103 are listed plain routes with a tile, and an unlisted route or a special location is not")
{
    struct RegionTilePos pos;

    EXPECT_EQ(FindPlainRouteByMapSec(MAPSEC_ROUTE_101, &pos), TRUE);
    EXPECT_EQ(FindPlainRouteByMapSec(MAPSEC_ROUTE_102, &pos), TRUE);
    EXPECT_EQ(FindPlainRouteByMapSec(MAPSEC_ROUTE_103, &pos), TRUE);
    EXPECT_EQ(FindPlainRouteByMapSec(MAPSEC_ROUTE_104, &pos), FALSE);
    EXPECT_EQ(FindPlainRouteByMapSec(MAPSEC_ROUTE_117, &pos), FALSE);
    EXPECT_EQ(FindPlainRouteByMapSec(MAPSEC_OLDALE_TOWN, &pos), FALSE);
}

TEST("NpcTalk: Route 103 stands for the second county's end of the route from the start county")
{
    struct RegionTilePos pos;

    EXPECT_EQ(FindPlainRouteByMapSec(MAPSEC_ROUTE_103, &pos), TRUE);
    EXPECT_EQ(GetCountyFromRegionCell(pos.x, pos.y), GetCountyByStoryIdx(1));
}

TEST("NpcTalk: Routes 101 to 103's tutorial NPCs run the route talk and say their route's topic early on")
{
    static const struct { u32 mapSec; u32 topic; } sRoutes[] = {
        {MAPSEC_ROUTE_101, TUTORIAL_TOPIC_GRASS},
        {MAPSEC_ROUTE_102, TUTORIAL_TOPIC_HEALING},
        {MAPSEC_ROUTE_103, TUTORIAL_TOPIC_GRASS},
    };
    struct MapHeader saved = gMapHeader;
    u32 i;

    EXPECT_EQ(IsBoundToRouteTalk(Route101_EventScript_Youngster), TRUE);
    EXPECT_EQ(IsBoundToRouteTalk(Route101_EventScript_Boy), TRUE);
    EXPECT_EQ(IsBoundToRouteTalk(Route102_EventScript_Boy), TRUE);
    EXPECT_EQ(IsBoundToRouteTalk(Route103_EventScript_Boy), TRUE);
    for (i = 0; i < ARRAY_COUNT(sRoutes); i++)
    {
        struct RegionTilePos pos;

        EXPECT_EQ(FindPlainRouteByMapSec(sRoutes[i].mapSec, &pos), TRUE);
        gMapHeader.regionMapSectionId = sRoutes[i].mapSec;
        gSpecialVar_LastTalked = 3;
        RUN_OVERWORLD_SCRIPT(special ShowRouteNpcTalk;);
        EXPECT(IsTopicText(gStringVar4, sRoutes[i].topic, GetNearestCityCounty(pos.x, pos.y)));
    }
    gMapHeader = saved;
}

TEST("NpcTalk: Every gym city's gym talk, in all three shapes, fits the message box")
{
    static EWRAM_DATA u8 sText[300];
    u32 county, localId, found;

    for (county = 0; county < NUM_COUNTIES; county++)
    {
        if (!DoesCountyHaveCity(county) || GetCountyGymOrdinal(county) == 0 || GetCountyGymType(county) == TYPE_NONE)
            continue;
        found = 0;
        for (localId = 0; localId < 40 && found < 6; localId++)
        {
            if (WriteGenericNpcTalk(sText, county, BUILDING_GYM, localId, 0) != NPC_TALK_GYM)
                continue;
            found++;
            EXPECT_LE(GetWidestLineWidth(sText), 208);
        }
        EXPECT_GE(found, 1);
    }
}

TEST("NpcTalk: An NPC says the same thing every time while the main-story-index holds")
{
    static EWRAM_DATA u8 sFirst[300];
    static EWRAM_DATA u8 sSecond[300];
    u32 localId;

    for (localId = 0; localId < 12; localId++)
    {
        u32 kind = WriteGenericNpcTalk(sFirst, RUSTBORO, BUILDING_MART, localId, 5);

        EXPECT_EQ(WriteGenericNpcTalk(sSecond, RUSTBORO, BUILDING_MART, localId, 5), kind);
        EXPECT_EQ(StringCompare(sFirst, sSecond), 0);
    }
}

TEST("NpcTalk: Over the course of the arc an NPC says more than one thing")
{
    static EWRAM_DATA u8 sFirst[300];
    static EWRAM_DATA u8 sText[300];
    u32 localId = 1, index, different = FALSE;

    WriteGenericNpcTalk(sFirst, LILYCOVE, 0, localId, 0);
    for (index = 1; index < MAIN_STORY_INDEX_POSTGAME; index++)
    {
        WriteGenericNpcTalk(sText, LILYCOVE, 0, localId, index);
        different |= StringCompare(sFirst, sText) != 0;
    }
    EXPECT(different);
}

TEST("NpcTalk: Different NPCs of a city say different things")
{
    static EWRAM_DATA u8 sFirst[300];
    static EWRAM_DATA u8 sText[300];
    u32 localId, different = FALSE;

    WriteGenericNpcTalk(sFirst, LILYCOVE, 0, 1, 20);
    for (localId = 2; localId < 40; localId++)
    {
        WriteGenericNpcTalk(sText, LILYCOVE, 0, localId, 20);
        different |= StringCompare(sFirst, sText) != 0;
    }
    EXPECT(different);
}

TEST("NpcTalk: A gym NPC names the leader's type and gives that type's tip")
{
    static EWRAM_DATA u8 sText[300];
    u32 localId, found = 0;
    enum Type type = GetCountyGymType(RUSTBORO);

    for (localId = 0; localId < 40; localId++)
    {
        if (WriteGenericNpcTalk(sText, RUSTBORO, BUILDING_GYM, localId, 0) != NPC_TALK_GYM)
            continue;
        found++;
        EXPECT(ContainsString(sText, gTypesInfo[type].name));
    }
    EXPECT_GE(found, 1);
}

TEST("NpcTalk: Once the arc has passed a county's beats, some of its NPCs thank the player")
{
    static EWRAM_DATA u8 sText[300];
    u32 county, localId, thanks;

    for (county = 0; county < NUM_COUNTIES; county++)
    {
        u32 index, host;
        bool32 hosts = FALSE;

        if (!DoesCountyHaveCity(county))
            continue;
        for (index = 0; index < NUM_MAIN_INDICES; index++)
            hosts |= GetMainBeatHost(index, &host) && host == county;
        thanks = 0;
        for (localId = 0; localId < 16; localId++)
            thanks += WriteGenericNpcTalk(sText, county, 0, localId, MAIN_STORY_INDEX_POSTGAME) == NPC_TALK_THANKS;
        EXPECT_EQ(thanks != 0, hosts);
    }
}

TEST("NpcTalk: Nobody thanks the player before the arc has begun")
{
    static EWRAM_DATA u8 sText[300];
    u32 county, localId;

    for (county = 0; county < NUM_COUNTIES; county++)
    {
        if (!DoesCountyHaveCity(county))
            continue;
        for (localId = 0; localId < 20; localId++)
            EXPECT_NE(WriteGenericNpcTalk(sText, county, 0, localId, 0), NPC_TALK_THANKS);
    }
}

TEST("NpcTalk: The talk special writes the map's county talk for the NPC last talked to and succeeds")
{
    static EWRAM_DATA u8 sExpect[300];
    struct MapHeader saved = gMapHeader;

    gMapHeader.regionMapSectionId = MAPSEC_LILYCOVE_CITY;
    gSpecialVar_LastTalked = 7;
    gStringVar4[0] = EOS;
    RUN_OVERWORLD_SCRIPT(setvar VAR_0x8004, 0; special ShowGenericNpcTalk;);
    gMapHeader = saved;

    EXPECT_EQ(gSpecialVar_Result, TRUE);
    EXPECT(gStringVar4[0] != EOS);
    WriteGenericNpcTalk(sExpect, LILYCOVE, 0, 7, GetMainStoryIndex());
    EXPECT_EQ(StringCompare(gStringVar4, sExpect), 0);
}

// `generic_npc_talk 0` is `setvar VAR_0x8004, 0` then `goto Common_EventScript_GenericNpcTalk`.
static void ExpectBoundToGenericTalk(const u8 *script)
{
    static const u8 sPrefix[] = {SCR_OP_SETVAR, 0x04, 0x80, 0x00, 0x00, SCR_OP_GOTO};
    u32 i, target = 0;

    for (i = 0; i < sizeof(sPrefix); i++)
        EXPECT_EQ(script[i], sPrefix[i]);
    for (i = 0; i < 4; i++)
        target |= script[sizeof(sPrefix) + i] << (8 * i);
    EXPECT_EQ(target, (u32)Common_EventScript_GenericNpcTalk);
}

TEST("NpcTalk: The fallbacks of Lilycove's and Rustboro's hinters are bound to the generic talk")
{
    ExpectBoundToGenericTalk(LilycoveCity_EventScript_Man3Generic);
    ExpectBoundToGenericTalk(LilycoveCity_EventScript_RichBoyGeneric);
    ExpectBoundToGenericTalk(RustboroCity_EventScript_WomanGeneric);
    ExpectBoundToGenericTalk(RustboroCity_EventScript_TwinGeneric);
}
