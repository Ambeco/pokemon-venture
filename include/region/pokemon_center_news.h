#ifndef GUARD_POKEMON_CENTER_NEWS_H
#define GUARD_POKEMON_CENTER_NEWS_H

#include "global.h"

// Writes the current close hint of the county's chapter in `slot` (with its anchor expanded) at dst. FALSE
// when there is no chapter or it has no text there.
bool32 WriteChapterNews(u8 *dst, u32 county, u32 slot);

/**
 * The Pokémon Center news about the main-story-index's list. Away from the host county it is the far
 * main-beat hint. In the host county it is the current close hint of the chapter that produces the first
 * blocking get still undone (`producesMainGet`), else the close main-beat hint. A non-blocker step-3
 * unlock has no beat but still has block x's county: a key unlock in a county with a city is that key
 * kind's main-beat phrase at the city; any other (open, implicit, cityless) is a vague "something
 * unfolding near <place>" away from the county and a vague "right here" line in it. In the
 * postgame, or with a cityless county, it is one generic line chosen by county from a small pool of
 * Emerald and FRLG TV lines. Always writes text and returns TRUE.
 */
bool32 WritePokemonCenterNews(u8 *dst, u32 mainIndex, u32 playerCounty);

#endif // GUARD_POKEMON_CENTER_NEWS_H
