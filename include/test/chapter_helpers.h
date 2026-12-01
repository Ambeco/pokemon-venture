#ifndef GUARD_TEST_CHAPTER_HELPERS_H
#define GUARD_TEST_CHAPTER_HELPERS_H

// Clears every var of the county's slice: the chapters' stages and the position in var 0.
void ResetCountyChapterStages(u32 countyId);

// Makes `mainSlot` of the county the current main-story slot with its slice cleared and its first ordered chapter current.
void JumpToCountyMainSlot(u32 countyId, u32 mainSlot);

#endif // GUARD_TEST_CHAPTER_HELPERS_H
