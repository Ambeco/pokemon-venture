#include "global.h"
#include "assertf.h"
#include "line_break.h"
#include "text.h"
#include "data.h"
#include "battle_main.h"
#include "constants/pokemon.h"
#include "city_hinters.h"
#include "region_city.h"
#include "plot_stage.h"
#include "region_plot.h"
#include "region_unlock.h"
#include "script.h"
#include "string_util.h"
#include "event_data.h"
#include "global.fieldmap.h"
#include "identity_seed.h"
#include "constants/identity_salts.h"
#include "region_map.h"
#include "region_tile.h"
#include "chapter.h"

#define NUM_MAIN_INDICES (NUM_COUNTIES * 4)

bool32 GetMainBeatHost(u32 index, u32 *county)
{
    struct PlotSlot items[MAX_GETS_PER_LIST];
    u32 count, step = index & 3;

    if (index >= NUM_MAIN_INDICES)
        return FALSE;
    if (step == 3)
    {
        if ((index >> 2) > GetEliteFourStoryIdx() || GetPlotBlockUnlock(index >> 2).type != PLOT_UNLOCK_BLOCKER)
            return FALSE;
        *county = GetCountyByStoryIdx(index >> 2);
        return TRUE;
    }
    count = ResolveVanillaPlotList(index, items, ARRAY_COUNT(items));
    if (count == 0)
        return FALSE;
    *county = GetCountyByStoryIdx(items[0].host);
    return TRUE;
}

u32 GetNextMainBeat(u32 index)
{
    u32 next, county;

    for (next = index + 1; next < NUM_MAIN_INDICES; next++)
    {
        if (GetMainBeatHost(next, &county))
            return next;
    }
    return HINTER_NO_BEAT;
}

u32 GetHinterRoleCapacity(u32 role)
{
    if (role == 0)
        return 4;
    if (role == BUILDING_GYM)
        return 3;
    if (role == BUILDING_SERVICE)
        return 1;
    return 2;
}

// Room left in each building of the city, index 0 = outdoors, index n = role 1 << (n - 1).
struct HinterRoom
{
    u8 left[NUM_BUILDING_ROLES + 1];
};

static void InitRoom(struct HinterRoom *room, u32 countyId)
{
    u32 bit;

    room->left[0] = GetHinterRoleCapacity(0);
    for (bit = 0; bit < NUM_BUILDING_ROLES; bit++)
        room->left[bit + 1] = DoesCountyCityHaveBuilding(countyId, 1 << bit) ? GetHinterRoleCapacity(1 << bit) : 0;
}

// Takes one slot from the first of `roles` (any building when roles is 0) with room, outdoors first for
// roles 0. Returns FALSE and leaves *role alone if none has room.
static bool32 TakeRoom(struct HinterRoom *room, u32 roles, u32 *role)
{
    u32 n;

    if (roles == 0 && room->left[0] != 0)
    {
        room->left[0]--;
        *role = 0;
        return TRUE;
    }
    for (n = 1; n <= NUM_BUILDING_ROLES; n++)
    {
        if ((roles == 0 || (roles & (1u << (n - 1)))) && room->left[n] != 0)
        {
            room->left[n]--;
            *role = 1u << (n - 1);
            return TRUE;
        }
    }
    return FALSE;
}

static bool32 AddHinter(struct HinterPlacement *out, u32 maxOut, u32 *total, struct HinterRoom *room, u32 countyId, u32 roles, struct HinterPlacement rec)
{
    u32 role = 0;
    bool32 found = TakeRoom(room, roles, &role);

    assertf(found, "county %d has no room for hinter #%d (roles 0x%x): the city lacks those buildings or they are full; did you mean to widen hinterRoles or lower numHinters?", countyId, *total, roles)
    {
        return FALSE;
    }
    rec.role = role;
    rec.selector = *total;
    if (*total < maxOut)
        out[*total] = rec;
    (*total)++;
    return TRUE;
}

u32 PlanCountyHinters(u32 countyId, struct HinterPlacement *out, u32 maxOut)
{
    struct HinterRoom room;
    u32 total = 0, slot, stage, i, index, next, host;

    InitRoom(&room, countyId);
    for (slot = 0; slot < GetCountyChapterSlotCount(); slot++)
    {
        const struct ChapterDesc *desc = GetCountyChapter(countyId, slot);

        if (desc == NULL)
            continue;
        for (stage = 0; stage < desc->numStages; stage++)
        {
            const struct ChapterStage *s = &desc->stages[stage];

            assertf(s->hinterRoles == 0 || (s->hinterRoles & ~0x7FFF) == 0, "county %d slot %d stage %d: hinterRoles 0x%x has bits that are no BuildingRole", countyId, slot, stage, s->hinterRoles)
            {
                continue;
            }
            for (i = 0; i < s->numHinters; i++)
            {
                struct HinterPlacement rec = {HINTER_CHAPTER, slot, stage, GetBeatDistance(countyId, &s->anchor, countyId), 0, countyId, 0};

                if (!AddHinter(out, maxOut, &total, &room, countyId, s->hinterRoles, rec))
                    return total;
            }
        }
    }
    for (index = 0; index < NUM_MAIN_INDICES; index++)
    {
        if (!GetMainBeatHost(index, &host) || host != countyId)
            continue;
        next = GetNextMainBeat(index);
        if (next == HINTER_NO_BEAT)
            continue; // the last beat has nothing left to hint at
        GetMainBeatHost(next, &host);
        {
            struct HinterPlacement rec = {HINTER_MAIN, index, next, host == countyId ? CHAPTER_CLOSE : CHAPTER_FAR, 0, host, 0};

            if (!AddHinter(out, maxOut, &total, &room, countyId, 0, rec))
                return total;
        }
    }
    return total;
}

struct MainBeatPhrase
{
    const u8 *lead; // follows "I heard " or "Word around town is "; the anchor reference comes next
    const u8 *tail;
};

static const struct MainBeatPhrase sMainBeatPhrases[NUM_PLOT_KINDS] =
{
    [PLOT_KIND_GYM] = {COMPOUND_STRING("the GYM "), COMPOUND_STRING(" is taking on challengers.")},
    [PLOT_KIND_RIVAL] = {COMPOUND_STRING("your rival was looking for you "), COMPOUND_STRING(".")},
    [PLOT_KIND_WALLY] = {COMPOUND_STRING("a frail boy named WALLY was seen "), COMPOUND_STRING(".")},
    [PLOT_KIND_ARC] = {COMPOUND_STRING("something odd is going on "), COMPOUND_STRING(".")},
    [PLOT_KIND_DEVON] = {COMPOUND_STRING("DEVON CORP. has an errand to run "), COMPOUND_STRING(".")},
    [PLOT_KIND_SPECIAL] = {COMPOUND_STRING("someone "), COMPOUND_STRING(" is giving away a handy gadget.")},
    [PLOT_KIND_UTILITY] = {COMPOUND_STRING("someone "), COMPOUND_STRING(" is handing out a useful tool.")},
    [PLOT_KIND_SCRIPTED] = {COMPOUND_STRING("big things are happening "), COMPOUND_STRING(".")},
};

static const struct MainBeatPhrase sMainBeatBlockerPhrase =
    {COMPOUND_STRING("somebody "), COMPOUND_STRING(" is blocking the road onward.")};

static const u8 sFarOpening[] = _("I heard ");
static const u8 sCloseOpening[] = _("Word around town is ");

static const u8 *const sHmNames[NUM_PLOT_HM_IDS] =
{
    [PLOT_HM_CUT] = COMPOUND_STRING("CUT"),
    [PLOT_HM_FLASH] = COMPOUND_STRING("FLASH"),
    [PLOT_HM_ROCK_SMASH] = COMPOUND_STRING("ROCK SMASH"),
    [PLOT_HM_STRENGTH] = COMPOUND_STRING("STRENGTH"),
    [PLOT_HM_SURF] = COMPOUND_STRING("SURF"),
    [PLOT_HM_FLY] = COMPOUND_STRING("FLY"),
    [PLOT_HM_DIVE] = COMPOUND_STRING("DIVE"),
    [PLOT_HM_WATERFALL] = COMPOUND_STRING("WATERFALL"),
};

static const u8 sGymLeaderIs[] = _(" The leader, ");
static const u8 sChampionIs[] = _(" The CHAMPION, ");
static const u8 sUsesType[] = _(", uses ");
static const u8 sTypeSuffix[] = _("-type POKéMON.");
static const u8 sAwaits[] = _(", awaits.");
static const u8 sHmEarned[] = _(" Winning there earns HM ");
static const u8 sHmOnly[] = _(" The HM ");
static const u8 sHmOnlyTail[] = _(" is up for grabs.");
static const u8 sEnd[] = _(".");

// Reads the normal-difficulty table (a hint has no business depending on the difficulty var). The copy is
// bounded to the name field because the test build's gTrainers is a tiny stand-in, so real ids read junk.
u8 *WriteGymLeaderName(u8 *dst, u32 county)
{
    StringCopyN(dst, gTrainers[DIFFICULTY_NORMAL][GetCountyGymLeader(county)].trainerName, TRAINER_NAME_LENGTH + 1);
    dst[TRAINER_NAME_LENGTH] = EOS;
    return dst + StringLength(dst);
}

// A gym item adds its leader, type and HM; an HM displaced from its gym's slot names just the HM.
static u8 *WriteGymDetail(u8 *dst, const struct PlotSlot *gym)
{
    if (gym->hmOnly)
    {
        dst = StringCopy(dst, sHmOnly);
        dst = StringCopy(dst, sHmNames[gym->hm]);
        return StringCopy(dst, sHmOnlyTail);
    }
    {
        u32 county = GetGymCounty(gym->ordinal);
        enum Type type = GetCountyGymType(county);

        if (type == TYPE_NONE)
        {
            dst = StringCopy(dst, sChampionIs);
            dst = WriteGymLeaderName(dst, county);
            return StringCopy(dst, sAwaits);
        }
        dst = StringCopy(dst, sGymLeaderIs);
        dst = WriteGymLeaderName(dst, county);
        dst = StringCopy(dst, sUsesType);
        dst = StringCopy(dst, gTypesInfo[type].name);
        dst = StringCopy(dst, sTypeSuffix);
    }
    if (gym->hm != PLOT_HM_NONE)
    {
        dst = StringCopy(dst, sHmEarned);
        dst = StringCopy(dst, sHmNames[gym->hm]);
        dst = StringCopy(dst, sEnd);
    }
    return dst;
}

static u8 *WritePhraseHint(u8 *dst, u32 host, const struct MainBeatPhrase *phrase, u32 distance)
{
    struct BeatAnchor anchor = {BEAT_ANCHOR_NPC, ROUTE_ID_NONE, ROUTE_ID_NONE, BEAT_LOCATION_NONE, 0};
    u8 *start = dst;

    dst = StringCopy(dst, distance == CHAPTER_CLOSE ? sCloseOpening : sFarOpening);
    dst = StringCopy(dst, phrase->lead);
    dst = WriteBeatAnchorReference(dst, host, &anchor);
    dst = StringCopy(dst, phrase->tail);
    // The phrases have no line breaks of their own, so without this the line overflows the message box.
    BreakStringForFieldMessage(start);
    return dst;
}

u8 *WriteMainBeatHint(u8 *dst, u32 index, u32 distance)
{
    struct PlotSlot items[MAX_GETS_PER_LIST];
    const struct MainBeatPhrase *phrase;
    struct BeatAnchor anchor = {BEAT_ANCHOR_NPC, ROUTE_ID_NONE, ROUTE_ID_NONE, BEAT_LOCATION_NONE, 0};
    u8 *start = dst;
    u32 host;

    assertf(GetMainBeatHost(index, &host), "main-story-index %d has no host, so nothing to hint at; did you mean GetNextMainBeat()?", index)
    {
        return dst;
    }
    if ((index & 3) == 3)
    {
        phrase = &sMainBeatBlockerPhrase;
    }
    else
    {
        ResolveVanillaPlotList(index, items, ARRAY_COUNT(items));
        assertf(items[0].kind < NUM_PLOT_KINDS && sMainBeatPhrases[items[0].kind].lead != NULL, "no main-beat hint phrase for plot kind %d (index %d); did you mean to add it to sMainBeatPhrases?", items[0].kind, index)
        {
            return dst;
        }
        phrase = &sMainBeatPhrases[items[0].kind];
    }
    dst = StringCopy(dst, distance == CHAPTER_CLOSE ? sCloseOpening : sFarOpening);
    dst = StringCopy(dst, phrase->lead);
    dst = WriteBeatAnchorReference(dst, host, &anchor);
    dst = StringCopy(dst, phrase->tail);
    if ((index & 3) != 3 && items[0].kind == PLOT_KIND_GYM)
        dst = WriteGymDetail(dst, &items[0]);
    // The phrases have no line breaks of their own, so without this the line overflows the message box.
    BreakStringForFieldMessage(start);
    return dst;
}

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

// Copies of Emerald's TV lines (the test build cannot link text from the script files). Emerald has little
// standalone news-like text, so the pool is thin; add lines as they are found.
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
        if (unlock.type == PLOT_UNLOCK_KEYS && unlock.numKeys > 0 && unlock.keys[0].kind < NUM_PLOT_KINDS
         && sMainBeatPhrases[unlock.keys[0].kind].lead != NULL)
        {
            WritePhraseHint(dst, county, &sMainBeatPhrases[unlock.keys[0].kind], county == playerCounty ? CHAPTER_CLOSE : CHAPTER_FAR);
            return TRUE;
        }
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
        if ((mainIndex & 3) != 3 || !WriteUnlockNews(dst, mainIndex >> 2, playerCounty))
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

// Script special: VAR_0x8004 = the hinter's county-hosted main-story-index (HinterPlacement.slot),
// VAR_0x8005 = its target beat. Puts the hint in gStringVar4 and sets VAR_RESULT = TRUE only while the
// player has finished the hinter's own beat but not yet the target; else FALSE (say generic text).
void ShowMainBeatHint(void)
{
    u32 own = gSpecialVar_0x8004, target = gSpecialVar_0x8005, host, hinterHost, current = GetMainStoryIndex();

    gSpecialVar_Result = FALSE;
    if (current <= own || current > target)
        return;
    if (!GetMainBeatHost(own, &hinterHost) || !GetMainBeatHost(target, &host))
        return;
    WriteMainBeatHint(gStringVar4, target, host == hinterHost ? CHAPTER_CLOSE : CHAPTER_FAR);
    gSpecialVar_Result = TRUE;
}
