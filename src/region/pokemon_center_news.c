#include "global.h"
#include "line_break.h"
#include "string_util.h"
#include "event_data.h"
#include "global.fieldmap.h"
#include "chapter.h"
#include "identity_seed.h"
#include "constants/identity_salts.h"
#include "main_beat_hints.h"
#include "main_beats.h"
#include "plot_stage.h"
#include "pokemon_center_news.h"
#include "region_city.h"
#include "region_county.h"
#include "region_map.h"
#include "region_plot.h"
#include "region_tile.h"
#include "region_unlock.h"

bool32 WriteChapterNews(u8 *dst, u32 county, u32 slot)
{
    const struct ChapterDesc *desc = GetCountyChapter(county, slot);
    u32 stage;
    const u8 *text;

    if (desc == NULL)
        return FALSE;
    stage = GetChapterStage(county, slot, desc);
    text = GetCountySlotHint(county, slot, CHAPTER_CLOSE, 0);
    if (text == NULL)
        return FALSE;
    BufferChapterHintCount(desc, stage);
    ExpandHintTemplate(dst, text, county, &desc->stages[stage].anchor);
    BreakStringForFieldMessage(dst); // a template without manual breaks would overflow the box
    return TRUE;
}

static bool32 FindProducingChapter(u32 county, const struct PlotSlot *item, u32 *slot)
{
    u32 s;

    for (s = 0; s < GetCountyChapterSlotCount(); s++)
    {
        const struct ChapterDesc *desc = GetCountyChapter(county, s);

        if (desc != NULL && DoesChapterProduce(desc, item->kind, item->ordinal))
        {
            *slot = s;
            return TRUE;
        }
    }
    return FALSE;
}

// Copies of Emerald and FRLG TV lines (the test build cannot link text from the script files). There is
// little standalone news-like text, so the pool is thin; add lines as they are found.
static const u8 *const sGenericNews[] =
{
    COMPOUND_STRING("There's a POKéMON on TV!\nIt looks like it's having fun."),
    COMPOUND_STRING("There is a movie on TV.\pTwo men are dancing on a big piano\nkeyboard.\pBetter get going!"),
    COMPOUND_STRING("There's a movie on TV.\nFour boys are walking on railroad\ltracks.\p…I better go, too."),
    COMPOUND_STRING("There's a movie on TV.\nA girl with her hair in pigtails is\lwalking up a brick road.\p…I better go, too."),
    COMPOUND_STRING("Hey, down in front!\nI can't see the TV!"),
};

static void WriteGenericNews(u8 *dst, u32 playerCounty)
{
    StringCopy(dst, sGenericNews[IdentityHash(GetPlayerIdentitySeed(), NPC_SALT_NEWS_GENERIC, playerCounty) % ARRAY_COUNT(sGenericNews)]);
}

static const u8 sVagueFar[] = _("There's a story about something\nunfolding near ");
static const u8 sVagueClose[] = _("Something is unfolding right here in\n");
static const u8 sVagueEnd[] = _(".");

// The county's city, else its first landmark or detour, else its first Enclave (an Enclave-only county), so
// the vague news still leads the player there. NULL only for Emerald's one empty county.
static const u8 *GetCountyNewsPlaceName(u32 county)
{
    u32 i, class, enclave = GetCountySpecialLocationCount(county);

    if (DoesCountyHaveCity(county))
        return GetCountyCityName(county);
    for (i = 0; i < GetCountySpecialLocationCount(county); i++)
    {
        class = GetCountySpecialLocationClass(county, i);
        if (class == LOCATION_CLASS_LANDMARK || class == LOCATION_CLASS_DETOUR)
            return gRegionMapEntries[GetCountySpecialLocation(county, i).mapSec].name;
        if (class == LOCATION_CLASS_ENCLAVE && enclave == GetCountySpecialLocationCount(county))
            enclave = i;
    }
    if (enclave < GetCountySpecialLocationCount(county))
        return gRegionMapEntries[GetCountySpecialLocation(county, enclave).mapSec].name;
    return NULL;
}

static bool32 WriteVagueNews(u8 *dst, u32 county, u32 playerCounty)
{
    const u8 *name = GetCountyNewsPlaceName(county);

    if (name == NULL)
        return FALSE;
    StringAppend(StringAppend(StringCopy(dst, county == playerCounty ? sVagueClose : sVagueFar), name), sVagueEnd);
    return TRUE;
}

// A step-3 key unlock in a county with a city says what kind of get the key is, as the main-beat hints do; any
// other unlock (open, implicit) or a cityless county gets the vague news.
static bool32 WriteUnlockNews(u8 *dst, u32 block, u32 playerCounty)
{
    u32 county = GetCountyByStoryIdx(block);
    struct PlotUnlock unlock;

    if (block <= GetEliteFourStoryIdx() && DoesCountyHaveCity(county))
    {
        unlock = GetPlotBlockUnlock(block);
        if (unlock.type == PLOT_UNLOCK_KEYS && unlock.numKeys > 0
         && WritePlotKindHint(dst, county, unlock.keys[0].kind, county == playerCounty ? CHAPTER_CLOSE : CHAPTER_FAR))
            return TRUE;
    }
    return WriteVagueNews(dst, county, playerCounty);
}

bool32 WritePokemonCenterNews(u8 *dst, u32 mainIndex, u32 playerCounty)
{
    struct PlotSlot item;
    u32 host, slot;

    if (mainIndex >= MAIN_STORY_INDEX_POSTGAME)
    {
        WriteGenericNews(dst, playerCounty);
        return TRUE;
    }
    if (!GetMainBeatHost(mainIndex, &host))
    {
        // A step-3 unlock that is no blocker (the Letter) has no beat to describe, but block x's county is
        // still where it happens.
        if (GetPlotIndexStep(mainIndex) != PLOT_STEP_UNLOCK || !WriteUnlockNews(dst, GetPlotIndexBlock(mainIndex), playerCounty))
            WriteGenericNews(dst, playerCounty);
        return TRUE;
    }
    // The beat hint names the host's city, so a cityless host gets the vague news about its landmark.
    if (!DoesCountyHaveCity(host))
    {
        if (!WriteVagueNews(dst, host, playerCounty))
            WriteGenericNews(dst, playerCounty);
        return TRUE;
    }
    if (host != playerCounty)
    {
        WriteMainBeatHint(dst, mainIndex, CHAPTER_FAR);
        return TRUE;
    }
    if (GetFirstUndonePlotSlot(mainIndex, &item) && FindProducingChapter(host, &item, &slot) && WriteChapterNews(dst, host, slot))
        return TRUE;
    WriteMainBeatHint(dst, mainIndex, CHAPTER_CLOSE);
    return TRUE;
}

// Script special for the Pokémon Center's news NPC, standing in a city. The news is in gStringVar4.
void ShowPokemonCenterNews(void)
{
    gSpecialVar_Result = WritePokemonCenterNews(gStringVar4, GetMainStoryIndex(), GetCountyFromCityMapSec(gMapHeader.regionMapSectionId));
    // Always TRUE: no case is left for the NPC to say its own generic text.
}
