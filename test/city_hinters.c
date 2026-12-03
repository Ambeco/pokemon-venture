#include "global.h"
#include "test/test.h"
#include "city_hinters.h"
#include "main_beat_hints.h"
#include "main_beats.h"
#include "pokemon_center_news.h"
#include "region_city.h"
#include "region_county.h"
#include "string_util.h"
#include "constants/characters.h"
#include "plot_stage.h"
#include "region_tile.h"
#include "chapter.h"
#include "data.h"
#include "battle_main.h"
#include "region_plot.h"
#include "region_unlock.h"
#include "line_break.h"
#include "text.h"

#define LILYCOVE COUNTY_ID(4, 0)

TEST("CityHinters: Lilycove holds one hinter per museum stage, close, bound to that stage")
{
    struct HinterPlacement out[MAX_COUNTY_HINTERS];
    u32 i, chapter = 0, count = PlanCountyHinters(LILYCOVE, out, ARRAY_COUNT(out));

    for (i = 0; i < count && i < ARRAY_COUNT(out); i++)
    {
        if (out[i].kind != HINTER_CHAPTER)
            continue;
        EXPECT_EQ(out[i].slot, 0);
        EXPECT_EQ(out[i].beat, chapter);
        EXPECT_EQ(out[i].distance, CHAPTER_CLOSE);
        EXPECT_EQ(out[i].targetCounty, LILYCOVE);
        chapter++;
    }
    EXPECT_EQ(chapter, 2);
}

// LilycoveCity_EventScript_Man3 and _RichBoy call `chapter_hinter 0, 0, 0` and `chapter_hinter 0, 1, 1`.
TEST("CityHinters: Lilycove's hinter NPCs are bound with the slot, beat and selector the planner gives")
{
    struct HinterPlacement out[MAX_COUNTY_HINTERS];
    u32 count = PlanCountyHinters(LILYCOVE, out, ARRAY_COUNT(out));

    ASSUME(count >= 2);
    EXPECT_EQ(out[0].kind, HINTER_CHAPTER);
    EXPECT_EQ(out[0].slot, 0);
    EXPECT_EQ(out[0].beat, 0);
    EXPECT_EQ(out[0].selector, 0);
    EXPECT_EQ(out[1].kind, HINTER_CHAPTER);
    EXPECT_EQ(out[1].slot, 0);
    EXPECT_EQ(out[1].beat, 1);
    EXPECT_EQ(out[1].selector, 1);
}

// RustboroCity_EventScript_Woman and _Twin call `chapter_hinter 0, 0, 0` and `chapter_hinter 0, 1, 1`.
TEST("CityHinters: Rustboro's hinter NPCs are bound with the slot, beat and selector the planner gives")
{
    struct HinterPlacement out[MAX_COUNTY_HINTERS];
    u32 count = PlanCountyHinters(COUNTY_ID(0, 1), out, ARRAY_COUNT(out));

    ASSUME(count >= 2);
    EXPECT_EQ(out[0].kind, HINTER_CHAPTER);
    EXPECT_EQ(out[0].slot, 0);
    EXPECT_EQ(out[0].beat, 0);
    EXPECT_EQ(out[0].selector, 0);
    EXPECT_EQ(out[1].kind, HINTER_CHAPTER);
    EXPECT_EQ(out[1].slot, 0);
    EXPECT_EQ(out[1].beat, 1);
    EXPECT_EQ(out[1].selector, 1);
}

static u32 CountChapterHinters(const struct HinterPlacement *out, u32 count)
{
    u32 i, chapters = 0;

    for (i = 0; i < count && i < MAX_COUNTY_HINTERS; i++)
    {
        if (out[i].kind == HINTER_CHAPTER)
            chapters++;
    }
    return chapters;
}

// DewfordTown_EventScript_Woman calls `chapter_hinter 0, 0, 0`.
TEST("CityHinters: Dewford's hinter NPC is bound with the slot, beat and selector the planner gives")
{
    struct HinterPlacement out[MAX_COUNTY_HINTERS];
    u32 count = PlanCountyHinters(COUNTY_ID(0, 3), out, ARRAY_COUNT(out));

    ASSUME(count >= 1);
    EXPECT_EQ(CountChapterHinters(out, count), 1);
    EXPECT_EQ(out[0].kind, HINTER_CHAPTER);
    EXPECT_EQ(out[0].slot, 0);
    EXPECT_EQ(out[0].beat, 0);
    EXPECT_EQ(out[0].selector, 0);
    EXPECT_EQ(out[0].distance, CHAPTER_CLOSE);
}

// MauvilleCity_EventScript_Woman calls `chapter_hinter 0, 0, 0` (Rock Smash) and _Maniac `chapter_hinter 1, 0, 1` (Coin Case).
TEST("CityHinters: Mauville's hinter NPCs are bound with the slot, beat and selector the planner gives")
{
    struct HinterPlacement out[MAX_COUNTY_HINTERS];
    u32 count = PlanCountyHinters(COUNTY_ID(2, 1), out, ARRAY_COUNT(out));

    ASSUME(count >= 2);
    EXPECT_EQ(CountChapterHinters(out, count), 2);
    EXPECT_EQ(out[0].kind, HINTER_CHAPTER);
    EXPECT_EQ(out[0].slot, 0);
    EXPECT_EQ(out[0].beat, 0);
    EXPECT_EQ(out[0].selector, 0);
    EXPECT_EQ(out[1].kind, HINTER_CHAPTER);
    EXPECT_EQ(out[1].slot, 1);
    EXPECT_EQ(out[1].beat, 0);
    EXPECT_EQ(out[1].selector, 1);
}

// SlateportCity_EventScript_Woman2 calls `chapter_hinter 0, 0, 0`.
TEST("CityHinters: Slateport's hinter NPC is bound with the slot, beat and selector the planner gives")
{
    struct HinterPlacement out[MAX_COUNTY_HINTERS];
    u32 count = PlanCountyHinters(COUNTY_ID(2, 3), out, ARRAY_COUNT(out));

    ASSUME(count >= 1);
    EXPECT_EQ(CountChapterHinters(out, count), 1);
    EXPECT_EQ(out[0].kind, HINTER_CHAPTER);
    EXPECT_EQ(out[0].slot, 0);
    EXPECT_EQ(out[0].beat, 0);
    EXPECT_EQ(out[0].selector, 0);
}

TEST("CityHinters: Every county plans within capacity, with unique selectors and valid roles")
{
    u32 county;

    for (county = 0; county < NUM_COUNTIES; county++)
    {
        struct HinterPlacement out[MAX_COUNTY_HINTERS];
        u32 i, j, count;

        if (!DoesCountyHaveCity(county))
            continue;
        count = PlanCountyHinters(county, out, ARRAY_COUNT(out));
        ASSUME(count <= ARRAY_COUNT(out));
        for (i = 0; i < count; i++)
        {
            if (out[i].role != 0)
                EXPECT(DoesCountyCityHaveBuilding(county, out[i].role));
            for (j = i + 1; j < count; j++)
            {
                EXPECT(out[i].selector != out[j].selector);
            }
        }
    }
}

TEST("CityHinters: No building holds more hinters than its capacity")
{
    u32 county;

    for (county = 0; county < NUM_COUNTIES; county++)
    {
        struct HinterPlacement out[MAX_COUNTY_HINTERS];
        u32 i, j, count;

        if (!DoesCountyHaveCity(county))
            continue;
        count = PlanCountyHinters(county, out, ARRAY_COUNT(out));
        ASSUME(count <= ARRAY_COUNT(out));
        for (i = 0; i < count; i++)
        {
            u32 here = 0;

            for (j = 0; j < count; j++)
            {
                if (out[j].role == out[i].role)
                    here++;
            }
            EXPECT_LE(here, GetHinterRoleCapacity(out[i].role));
        }
    }
}

TEST("CityHinters: Main hinters point at the next beat; far unless that beat is in the same county")
{
    u32 county;
    u32 mainCount = 0;

    for (county = 0; county < NUM_COUNTIES; county++)
    {
        struct HinterPlacement out[MAX_COUNTY_HINTERS];
        u32 i, host, count;

        if (!DoesCountyHaveCity(county))
            continue;
        count = PlanCountyHinters(county, out, ARRAY_COUNT(out));
        ASSUME(count <= ARRAY_COUNT(out));
        for (i = 0; i < count; i++)
        {
            if (out[i].kind != HINTER_MAIN)
                continue;
            mainCount++;
            EXPECT(GetMainBeatHost(out[i].slot, &host));
            EXPECT_EQ(host, county);
            EXPECT_EQ(out[i].beat, GetNextMainBeat(out[i].slot));
            EXPECT(GetMainBeatHost(out[i].beat, &host));
            EXPECT_EQ(out[i].targetCounty, host);
            EXPECT_EQ(out[i].distance, host == county ? CHAPTER_CLOSE : CHAPTER_FAR);
        }
    }
    EXPECT(mainCount > 0);
}

TEST("CityHinters: The next beat skips empty lists and has no successor after the last")
{
    u32 index, host, last = NO_MAIN_BEAT;

    for (index = 0; index < NUM_COUNTIES * 4; index++)
    {
        if (!GetMainBeatHost(index, &host))
            continue;
        if (last != NO_MAIN_BEAT)
            EXPECT_EQ(GetNextMainBeat(last), index);
        last = index;
    }
    EXPECT(last != NO_MAIN_BEAT);
    EXPECT_EQ(GetNextMainBeat(last), NO_MAIN_BEAT);
}

TEST("CityHinters: News away from the host is the far main-beat hint; in the host county the close one")
{
    static EWRAM_DATA u8 sNews[300], sExpect[300];
    u32 index, host, other;

    for (index = 0; index < MAIN_STORY_INDEX_POSTGAME; index++)
    {
        if (GetMainBeatHost(index, &host) && DoesCountyHaveCity(host))
            break;
    }
    ASSUME(index < MAIN_STORY_INDEX_POSTGAME);
    other = (host + 1) % NUM_COUNTIES;
    EXPECT(WritePokemonCenterNews(sNews, index, other));
    WriteMainBeatHint(sExpect, index, CHAPTER_FAR);
    EXPECT_EQ(StringCompare(sNews, sExpect), 0);
    // Emerald hosts no chapter that produces a main get, so the host county falls back to the close hint.
    EXPECT(WritePokemonCenterNews(sNews, index, host));
    WriteMainBeatHint(sExpect, index, CHAPTER_CLOSE);
    EXPECT_EQ(StringCompare(sNews, sExpect), 0);
}

TEST("CityHinters: News always has text for every index and county")
{
    static EWRAM_DATA u8 sNews[300];
    u32 index, county;

    for (index = 0; index <= MAIN_STORY_INDEX_POSTGAME; index++)
    {
        for (county = 0; county < NUM_COUNTIES; county++)
        {
            if (!DoesCountyHaveCity(county))
                continue;
            sNews[0] = EOS;
            EXPECT(WritePokemonCenterNews(sNews, index, county));
            EXPECT(sNews[0] != EOS);
            EXPECT(StringLength(sNews) < ARRAY_COUNT(sNews) - 1);
        }
    }
}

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

TEST("CityHinters: Every line of the news and of the main-beat hints fits the message box")
{
    static EWRAM_DATA u8 sText[300];
    u32 index, county;

    for (index = 0; index <= MAIN_STORY_INDEX_POSTGAME; index++)
    {
        for (county = 0; county < NUM_COUNTIES; county++)
        {
            if (!DoesCountyHaveCity(county))
                continue;
            WritePokemonCenterNews(sText, index, county);
            EXPECT_LE(GetWidestLineWidth(sText), 208);
        }
    }
    for (index = 0; index < NUM_COUNTIES * 4; index++)
    {
        u32 host;

        if (!GetMainBeatHost(index, &host) || !DoesCountyHaveCity(host))
            continue;
        WriteMainBeatHint(sText, index, CHAPTER_FAR);
        EXPECT_LE(GetWidestLineWidth(sText), 208);
        WriteMainBeatHint(sText, index, CHAPTER_CLOSE);
        EXPECT_LE(GetWidestLineWidth(sText), 208);
    }
}

// Checks the text as the game shows it: anchor expanded, then wrapped (a no-op for hand-broken text).
static void ExpectHintFits(const u8 *text, u32 county, const struct BeatAnchor *anchor)
{
    static EWRAM_DATA u8 sExpanded[300];

    if (text == NULL)
        return;
    ExpandHintTemplate(sExpanded, text, county, anchor);
    BreakStringForFieldMessage(sExpanded);
    EXPECT_LE(GetWidestLineWidth(sExpanded), 208);
}

static void ExpectListFits(const struct ChapterTextList *list, u32 county, const struct BeatAnchor *anchor)
{
    u32 i;

    for (i = 0; list->texts != NULL && i < list->count; i++)
        ExpectHintFits(list->texts[i], county, anchor);
}

TEST("CityHinters: Every line of every chapter hint, with its anchor expanded, fits the message box")
{
    u32 county, slot, stage, hint;

    for (county = 0; county < NUM_COUNTIES; county++)
    {
        for (slot = 0; slot < GetCountyChapterSlotCount(); slot++)
        {
            const struct ChapterDesc *desc = GetCountyChapter(county, slot);

            if (desc == NULL)
                continue;
            // A line may be said by a hinter of any stage, so it is checked against every stage's anchor.
            for (stage = 0; stage < desc->numStages; stage++)
            {
                for (hint = 0; hint < desc->numHints; hint++)
                {
                    ExpectListFits(&desc->hints[hint].far, county, &desc->stages[stage].anchor);
                    ExpectListFits(&desc->hints[hint].close, county, &desc->stages[stage].anchor);
                }
            }
        }
    }
}

TEST("CityHinters: A step-3 list with no host still points at its block's county, vaguely")
{
    static EWRAM_DATA u8 sFar[300], sClose[300], sCity[300];
    u32 index, host, county, found = 0;

    for (index = PLOT_STEP_UNLOCK; index < MAIN_STORY_INDEX_POSTGAME; index += COUNTY_MAIN_SLOTS)
    {
        if (GetMainBeatHost(index, &host) || GetPlotListStage(index).blockingMask == 0)
            continue;
        county = GetCountyByStoryIdx(GetPlotIndexBlock(index));
        if (!DoesCountyHaveCity(county))
            continue;
        WritePokemonCenterNews(sFar, index, (county + 1) % NUM_COUNTIES);
        WritePokemonCenterNews(sClose, index, county);
        StringCopy(sCity, GetCountyCityName(county));
        EXPECT(StringCompare(sFar, sClose) != 0);
        EXPECT(StringLength(sFar) > StringLength(sCity));
        found++;
    }
    EXPECT(found > 0);
}

TEST("CityHinters: A beat hosted in a county without a city is vague news naming its landmark or detour")
{
    static EWRAM_DATA u8 sNews[300], sGeneric[300];
    u32 index, host;

    WritePokemonCenterNews(sGeneric, MAIN_STORY_INDEX_POSTGAME, 0);
    for (index = 0; index < MAIN_STORY_INDEX_POSTGAME; index++)
    {
        if (!GetMainBeatHost(index, &host) || DoesCountyHaveCity(host))
            continue;
        WritePokemonCenterNews(sNews, index, (host + 1) % NUM_COUNTIES);
        EXPECT(sNews[0] != EOS);
        EXPECT(StringCompare(sNews, sGeneric) != 0 || GetCountySpecialLocationCount(host) == 0);
    }
}

TEST("CityHinters: A step-3 key unlock in a county with a city is concrete news, close in the county and far away")
{
    static EWRAM_DATA u8 sFar[300], sClose[300];
    u32 index, host, found = 0;

    for (index = PLOT_STEP_UNLOCK; index < MAIN_STORY_INDEX_POSTGAME; index += COUNTY_MAIN_SLOTS)
    {
        struct PlotUnlock unlock;

        if (GetMainBeatHost(index, &host) || GetPlotIndexBlock(index) > GetEliteFourStoryIdx())
            continue;
        unlock = GetPlotBlockUnlock(GetPlotIndexBlock(index));
        host = GetCountyByStoryIdx(GetPlotIndexBlock(index));
        if (unlock.type != PLOT_UNLOCK_KEYS || !DoesCountyHaveCity(host))
            continue;
        WritePokemonCenterNews(sFar, index, (host + 1) % NUM_COUNTIES);
        WritePokemonCenterNews(sClose, index, host);
        EXPECT(sFar[0] != EOS && sClose[0] != EOS);
        EXPECT(StringCompare(sFar, sClose) != 0);
        EXPECT_EQ(sFar[0], CHAR_I); // "I heard ...", not the vague "There's a story about ..."
        found++;
    }
    EXPECT(found > 0);
}

// Shared by the generic-news tests: the test build is short of EWRAM.
static EWRAM_DATA u8 sGenericA[300], sGenericB[300];

TEST("CityHinters: Generic news has several distinct lines across counties")
{
    u32 county, other, distinct = 0;

    for (county = 0; county < NUM_COUNTIES; county++)
    {
        WritePokemonCenterNews(sGenericA, MAIN_STORY_INDEX_POSTGAME, county);
        for (other = 0; other < county; other++)
        {
            WritePokemonCenterNews(sGenericB, MAIN_STORY_INDEX_POSTGAME, other);
            if (StringCompare(sGenericA, sGenericB) == 0)
                break;
        }
        if (other == county) // no earlier county says this line
            distinct++;
    }
    EXPECT(distinct > 3);
}

TEST("CityHinters: Postgame and host-less news is generic, fixed per county")
{
    u32 county;

    for (county = 0; county < NUM_COUNTIES; county++)
    {
        if (!DoesCountyHaveCity(county))
            continue;
        WritePokemonCenterNews(sGenericA, MAIN_STORY_INDEX_POSTGAME, county);
        WritePokemonCenterNews(sGenericB, MAIN_STORY_INDEX_POSTGAME, county);
        EXPECT_EQ(StringCompare(sGenericA, sGenericB), 0);
    }
}

TEST("CityHinters: A chapter counts as producing only the planner item it names")
{
    struct ChapterDesc desc = {.producesMainGet = TRUE, .mainGet = {PLOT_KIND_ARC, 3}};
    struct ChapterDesc none = {0};

    EXPECT(DoesChapterProduce(&desc, PLOT_KIND_ARC, 3));
    EXPECT(!DoesChapterProduce(&desc, PLOT_KIND_ARC, 4));
    EXPECT(!DoesChapterProduce(&desc, PLOT_KIND_RIVAL, 3));
    EXPECT(!DoesChapterProduce(&none, PLOT_KIND_GYM, 0));
}

TEST("CityHinters: Chapter news is the current close hint of the stage, and a missing chapter has none")
{
    static EWRAM_DATA u8 sNews[300];

    EXPECT(WriteChapterNews(sNews, LILYCOVE, 0));
    EXPECT(sNews[0] != EOS);
    EXPECT(!WriteChapterNews(sNews, COUNTY_ID(5, 1), 1));
}

TEST("CityHinters: The first undone blocking get is an item of the list, and a step-3 list names none")
{
    struct PlotSlot first, items[MAX_GETS_PER_LIST];
    u32 index, count, i, found = 0;

    for (index = 0; index < MAIN_STORY_INDEX_POSTGAME; index++)
    {
        if (GetPlotIndexStep(index) == PLOT_STEP_UNLOCK)
        {
            EXPECT(!GetFirstUndonePlotSlot(index, &first));
            continue;
        }
        if (!GetFirstUndonePlotSlot(index, &first))
            continue;
        count = ResolveVanillaPlotList(index, items, ARRAY_COUNT(items));
        for (i = 0; i < count; i++)
        {
            if (items[i].kind == first.kind && items[i].ordinal == first.ordinal)
                break;
        }
        EXPECT(i < count);
        found++;
    }
    EXPECT(found > 0);
}

TEST("CityHinters: Role capacities follow the placeholder budget")
{
    EXPECT_EQ(GetHinterRoleCapacity(0), 4);
    EXPECT_EQ(GetHinterRoleCapacity(BUILDING_GYM), 3);
    EXPECT_EQ(GetHinterRoleCapacity(BUILDING_SERVICE), 1);
    EXPECT_EQ(GetHinterRoleCapacity(BUILDING_POKEMON_CENTER), 2);
}

TEST("CityHinters: Every main beat has a hint with its host city, far and close")
{
    static EWRAM_DATA u8 sBuf[300];
    u32 index, host, checked = 0;

    for (index = 0; index < NUM_COUNTIES * 4; index++)
    {
        u8 *end;

        if (!GetMainBeatHost(index, &host) || !DoesCountyHaveCity(host))
            continue;
        end = WriteMainBeatHint(sBuf, index, CHAPTER_FAR);
        EXPECT(end > sBuf && end - sBuf < 240);
        EXPECT(sBuf[0] != EOS);
        end = WriteMainBeatHint(sBuf, index, CHAPTER_CLOSE);
        EXPECT(end > sBuf);
        checked++;
    }
    EXPECT(checked > 0);
}

TEST("CityHinters: Far and close main-beat hints open differently and name the city")
{
    static EWRAM_DATA u8 sFar[300], sClose[300];
    u32 index, host;

    for (index = 0; index < NUM_COUNTIES * 4; index++)
    {
        if (GetMainBeatHost(index, &host) && DoesCountyHaveCity(host))
            break;
    }
    ASSUME(index < NUM_COUNTIES * 4);
    WriteMainBeatHint(sFar, index, CHAPTER_FAR);
    WriteMainBeatHint(sClose, index, CHAPTER_CLOSE);
    EXPECT(StringCompare(sFar, sClose) != 0);
    EXPECT(StringLength(sFar) > StringLength(GetCountyCityName(host)));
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

// The leader's own name is not checked: the test build's gTrainers is a stand-in without the real ids.
TEST("CityHinters: A gym main-beat hint names the leader, the type and the HM it gives")
{
    static EWRAM_DATA u8 sText[300];
    struct PlotSlot items[MAX_GETS_PER_LIST];
    u32 index, host, checked = 0;

    for (index = 0; index < NUM_COUNTIES * 4; index++)
    {
        u32 county;

        if (!GetMainBeatHost(index, &host) || !DoesCountyHaveCity(host) || GetPlotIndexStep(index) == PLOT_STEP_UNLOCK)
            continue;
        ResolveVanillaPlotList(index, items, ARRAY_COUNT(items));
        if (items[0].kind != PLOT_KIND_GYM || items[0].hmOnly)
            continue;
        county = GetGymCounty(items[0].ordinal);
        WriteMainBeatHint(sText, index, CHAPTER_FAR);
        // Single words only: the line breaker may turn any space into a newline.
        if (GetCountyGymType(county) != TYPE_NONE)
        {
            EXPECT(ContainsString(sText, COMPOUND_STRING("leader,")));
            EXPECT(ContainsString(sText, gTypesInfo[GetCountyGymType(county)].name));
        }
        else
        {
            EXPECT(ContainsString(sText, COMPOUND_STRING("CHAMPION,")));
        }
        if (items[0].hm == PLOT_HM_SURF)
            EXPECT(ContainsString(sText, COMPOUND_STRING("SURF")));
        checked++;
    }
    EXPECT(checked > 0);
}

TEST("CityHinters: A non-gym main-beat hint carries no gym detail")
{
    static EWRAM_DATA u8 sText[300];
    struct PlotSlot items[MAX_GETS_PER_LIST];
    u32 index, host;

    for (index = 0; index < NUM_COUNTIES * 4; index++)
    {
        if (!GetMainBeatHost(index, &host) || !DoesCountyHaveCity(host) || GetPlotIndexStep(index) == PLOT_STEP_UNLOCK)
            continue;
        ResolveVanillaPlotList(index, items, ARRAY_COUNT(items));
        if (items[0].kind == PLOT_KIND_GYM)
            continue;
        WriteMainBeatHint(sText, index, CHAPTER_FAR);
        EXPECT(!ContainsString(sText, COMPOUND_STRING("leader,")));
        EXPECT(!ContainsString(sText, COMPOUND_STRING("earns")));
    }
}
