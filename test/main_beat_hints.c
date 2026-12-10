#include "global.h"
#include "test/test.h"
#include "main_beat_hints.h"
#include "main_beats.h"
#include "region_city.h"
#include "region_county.h"
#include "string_util.h"
#include "constants/characters.h"
#include "chapter.h"
#include "data.h"
#include "battle_main.h"
#include "region_plot.h"
#include "region_unlock.h"

TEST("MainBeatHints: Every main beat has a hint with its host city, far and close")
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

TEST("MainBeatHints: Far and close main-beat hints open differently and name the city")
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
TEST("MainBeatHints: A gym main-beat hint names the leader, the type and the HM it gives")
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

TEST("MainBeatHints: A non-gym main-beat hint carries no gym detail")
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
