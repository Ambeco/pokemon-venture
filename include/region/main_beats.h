#ifndef GUARD_MAIN_BEATS_H
#define GUARD_MAIN_BEATS_H

// Which main-story-indices have something to do, and where.

#include "global.h"
#include "county_chain.h"
#include "region_county.h"

#define NUM_MAIN_INDICES (NUM_COUNTIES * COUNTY_MAIN_SLOTS)
#define NO_MAIN_BEAT 0xFF

// Host county of a main-story-index whose list has something to do (an item, or a blocker unlock), else FALSE.
bool32 GetMainBeatHost(u32 index, u32 *county);

// Smallest index above `index` with a host, or NO_MAIN_BEAT.
u32 GetNextMainBeat(u32 index);

#endif // GUARD_MAIN_BEATS_H
