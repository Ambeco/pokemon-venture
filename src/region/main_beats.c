#include "global.h"
#include "main_beats.h"
#include "plot_stage.h"
#include "region_county.h"
#include "region_plot.h"
#include "region_unlock.h"

bool32 GetMainBeatHost(u32 index, u32 *county)
{
    struct PlotSlot items[MAX_GETS_PER_LIST];
    u32 count, step = GetPlotIndexStep(index);

    if (index >= NUM_MAIN_INDICES)
        return FALSE;
    if (step == PLOT_STEP_UNLOCK)
    {
        u32 block = GetPlotIndexBlock(index);

        if (block > GetEliteFourStoryIdx() || GetPlotBlockUnlock(block).type != PLOT_UNLOCK_BLOCKER)
            return FALSE;
        *county = GetCountyByStoryIdx(block);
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
    return NO_MAIN_BEAT;
}
