#include "global.h"
#include "assertf.h"
#include "chapter.h"
#include "city_hinters.h"
#include "main_beats.h"
#include "region_city.h"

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
        if (next == NO_MAIN_BEAT)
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
