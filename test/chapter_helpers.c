#include "global.h"
#include "test/chapter_helpers.h"
#include "constants/vars.h"
#include "event_data.h"
#include "region_county.h"
#include "county_plan.h"
#include "chapter.h"

void ResetCountyChapterStages(u32 countyId)
{
    u32 slice = GetCountyVarSlice(countyId), i;

    assertf(slice < COUNTY_VAR_SLICES_FREE, "county %d uses var slice %d, which overlaps legacy vars (only slices 0-%d are free); retire legacy vars first", countyId, slice, COUNTY_VAR_SLICES_FREE - 1)
    {
        return;
    }
    for (i = 0; i < VARS_PER_COUNTY; i++)
        VarSet(COUNTY_VARS_START + slice * VARS_PER_COUNTY + i, 0);
}

void JumpToCountyMainSlot(u32 countyId, u32 mainSlot)
{
    VarSet(VAR_MAIN_STORY_INDEX, GetMainStoryIndexOfSlot(countyId, mainSlot));
    ResetCountyChapterStages(countyId);
    StartCountyMainSlot(countyId, mainSlot);
}
