#ifndef GUARD_MAIN_BEAT_HINTS_H
#define GUARD_MAIN_BEAT_HINTS_H

// Generated hint text about main-plot beats (design_city_npcs.md, "City planning"), shared by the main-plot
// hinters (special ShowMainBeatHint) and the Pokémon Center news.

#include "global.h"

// Writes the hint about main-story-index `index` (which must have a host) at dst, for a hinter that is far
// from or close to its host city, and returns the end. The phrase follows the first item of the list.
// The text is line-broken to fit the field message box, so dst must start a message (not append to one).
u8 *WriteMainBeatHint(u8 *dst, u32 index, u32 distance);

// Writes the line-broken main-beat phrase for a plot kind, anchored at the county's city, at dst. FALSE and
// writes nothing if the kind has no phrase.
bool32 WritePlotKindHint(u8 *dst, u32 county, u32 kind, u32 distance);

#endif // GUARD_MAIN_BEAT_HINTS_H
