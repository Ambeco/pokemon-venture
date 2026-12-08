# City planning and NPC hint design

How a county lays out a city and fills it with hinter and generic NPCs, and how hint texts, main-beat hints, route blockers and Pokémon Center news are chosen.

## City planning

A city is laid out by its county (layer 5/6), in this order. Steps 5-8 are what the chapter descriptor's hint and actor fields serve. The hard part will be building and path placement (steps 2-3), not the story hooks.

1. Districts (V2 feature; V1 always uses one district, and locks sit only at doors and route ends): usually one district covers the whole city. The only reason for the split is to let a chapter put a lock mid-city. A chapter may ask for two, separated by obstacles and one narrow choke point closed by a lock (usually an NPC, or an HM or item). The planner must know which routes the player can enter yet (from the story indices), and every route entrance must be in the first district. The second district either touches no route, or guards routes the player cannot reach yet: the inner-county routes when the city is entered from an inter-county route, or the way on to the next county when leaving.
2. Paths connect the routes. Large cities get rectangular city blocks, possibly several tiles wide; small towns get meandering paths one tile wide.
3. Buildings (including city special locations) are placed against paths without covering one, and the path must reach their door. Buildings may shift paths slightly if connectivity is kept, unless that costs too much time. Placing a building also decides how many generic NPCs it holds.
4. Decoration fills the space between buildings: paving, dirt, grass, flowers, rocks. Path surface follows settlement type: paved in cities, dirt in towns, grass in villages (to be checked against what Emerald and FRLG do).
5. Main-plot hinters: for each main-story beat hosted in the city, place one hinter NPC for the next main-story beat (looked up through the planner), so a player who finishes a county's chapters always finds at least one NPC there who says where to go next, even when that is the same city.
6. Chapter hinters: a county has a few chapters, each a list of beats like the main story, and the player may interleave them in any order. A chapter asks the county for hinter NPCs, each bound to one beat index (`numHinters` per stage) and each knowing whether that beat is in the NPC's own city (close) or not (far). A chapter outside the city may want none, and one inside may want hinters for a few of its beats.
7. More generic NPCs fill out the population.
8. Each chapter hosted by this city may place actor NPCs, which the owning chapter controls entirely.

Generic NPCs get context about where they are and say a random matching line ("This is my brother!", "The flowers in this city smell wonderful!").

Hint texts: a chapter lists hint ranges (`struct ChapterHint`), each a first and last stage and two text lists by distance (far: the NPC is in another city or county; close: the NPC is at the place). A range's lists are what NPCs say while the chapter's stage is in the range; ends may be the "before" (not started) and "after" (completed) pseudo-stages. Ranges must not overlap and must cover every real stage, with both lists non-empty there (a test checks the ported chapters). An NPC picks `list[selector % count]`, so it always says the same line while the range holds, and one range holds both the lines about the present ("What are those guys doing there?") and the ones recalling or foreshadowing a neighbouring stage ("You saved us!"). A pseudo-stage with no range, or an empty list, means generic text.

Beat placement: a beat's trigger is almost always an immobile NPC, an immobile item, or a chokepoint (route-to-route transition, route-to-location transition, or a door). The descriptor therefore records a specific anchor per stage (kind plus the route, location or building role involved), not just a role, and hint texts can say where it is: "near route x", "near the <building type>", or the city. Close or far then follows from whether the hinter stands in the anchor's city (`struct BeatAnchor`, `GetBeatDistance` and `WriteBeatAnchorReference` in `chapter.h`; every anchor of a chapter belongs to its host county, so the host county's city is the anchor's city, and a route anchor is "near the road to X").

Planning (`PlanCountyHinters`, `city_hinters.h`) is derived on demand and stores nothing. Chapter hinters stand in the host city, so they are always close; far records exist only for main-plot hinters, one per county-hosted main beat, bound to the next beat that has an item or a blocker unlock (`GetNextMainBeat`, `main_beats.h`, shared with the news and generic NPC talk). Hinters use the placeholder NPC budget of "Building roles and NPC spawning" and fall back to any building with room. The main-beat hint writer and the chapter hint writers line-break their output to the field message box (`BreakStringForFieldMessage`: 208 px, two lines, `\l` scroll beyond that), since the main-beat phrases have no breaks and a chapter template may have none; text that already has manual breaks is left alone. Hint texts embed `{HINT_ANCHOR}` (charmap `FD 0F`), which `ExpandHintTemplate` replaces with the anchor reference, `{HINT_CITY}` (`FD 10`), replaced with the host city's name so a moved chapter never names a fixed city, and `{HINT_PLACE}` (`FD 11`), replaced with the anchor's building role or location kind name ("the {HINT_PLACE} in {HINT_CITY}"; "spot" for a route or city anchor), before placeholders expand. `{HINT_CITY}` for a cityless host county is a place reference (`WriteCountyReferenceAt`, `ExpandHintTemplateFrom` takes the referrer county): "these parts" in its own county, "the area <dir> of here" from an adjacent county (directions are eight-way: diagonal when the offset is more diagonal than straight, straight on the boundary), "the area near <landmark>" for a callback hint or once the main-story block is past the county, else "the area <dir> of <city or landmark>" of the nearest earlier-numbered neighbor with one, else "the far <dir>, near <landmark>", meant for far places such as Southern Island, the Battle Frontier and Mt. Pyre. Every county has a city, landmark, detour or pitstop, so a county with none asserts. A county with a city is always its city's name. Texts using it must read as a noun phrase after "in". A direction placeholder for cities is not written; `ShowCurrentChapterHint` puts the result in `gStringVar4`. An NPC script binds itself with the `chapter_hinter slot, beat, selector` macro (`data/scripts/chapter_hinter.inc`; values from its `HinterPlacement`), which shows the hint and leaves VAR_RESULT TRUE, else the script falls through to its generic text. Emerald's static maps bind by hand (Lilycove, Rustboro, Dewford, Mauville and Slateport, each NPC pinned to its planner record by a test; a hinter is an outdoor NPC that had only generic text, never the chapter's own actor); generated maps will bind from the plan at map load.

Main-beat hints are generated, not authored: `WriteMainBeatHint` (`main_beat_hints.h`) opens with "I heard" (far) or "Word around town is" (close), then a phrase picked by the plot kind of the beat's first item (a step-3 beat is a blocker), the host city's anchor reference, and a tail. A gym item adds a sentence naming its leader, its type and the HM it gives (the Elite Four names the Champion; an HM displaced from its gym's slot names just the HM); other kinds add nothing. The `ShowMainBeatHint` special (VAR_0x8004 = the hinter's own index, 0x8005 = its target) speaks only while the main-story-index is past the hinter's own beat and not past the target; else VAR_RESULT is FALSE and the NPC says generic text.

Route blockers: `data/scripts/route_blocker.inc` holds one generic script per push-back direction; it uses `IsMainStoryIndexPast` (VAR_0x8004 = s) and lets the player through once the main-story-index is past s.

A hinter bound to beat b says a line from the range covering the chapter's current stage; b only picks the stage whose anchor and count the text names. A hint asked about a pseudo-stage with no bound beat uses the nearest real stage's anchor and count (`ResolveHintStage`: before = stage 0, after = the last stage), and actor ranges may end at a pseudo-stage. The query takes the distance from the placement, never from the stage.

Reward and keys: a chapter's `givesReward` bit says whether finishing it gives a reward: the McGuffin in `producedKey` (the next chapter's or lock's key) or, when none is needed, a rare item chosen at generation; clear means story advancement only (a test requires the bit when `producedKey` is set). Its intro McGuffins are its `requiredKeys`: every consumed key must be produced before the chapter can start, which is how a chain entry waits for its predecessor.

News: each Pokémon Center has a newspaper, TV or reading NPC giving "the news" (`WritePokemonCenterNews`, special `ShowPokemonCenterNews`, `pokemon_center_news.h`). It is about the first list at or after the main-story-index that has a host (an empty list is passed at once). If the player is not in the host county, it says that beat's far main-beat hint. In the host county it names the blocking chapter: the first blocking get still undone in the list (`GetFirstUndonePlotSlot`), matched to a host-county chapter that declares it produces that planner item (`ChapterDesc.producesMainGet` and `mainGet`, tested by `DoesChapterProduce`), and says that chapter's current close hint, so the next step is easy to find without nagging. With no producing chapter (a gym, a rival beat, a blocker: the blocker is a location rather than a chapter) it says the close main-beat hint instead. A step-3 unlock that is no blocker (which `GetMainStoryIndex` can rest on, such as the Letter) has no beat but still has block x's county. If it is a key unlock and the county has a city, the news uses the key's plot kind's main-beat phrase anchored at that city (far or close by player county, `WriteUnlockNews`). Otherwise (open or implicit unlocks, cityless counties) away from the county the news says "There's a story about something unfolding near <place>", and in it a vague "right here" line. The place is the county's city, else its first landmark or detour (or Enclave, for an Enclave-only county), and a beat hosted in a cityless county gets the same vague news. In the postgame, or when the county has none of those (only Emerald's empty county), it says one generic line from a small pool of copied TV lines, picked by county and player seed (five lines: Emerald and FRLG TV text). Beats get no separate news strings: the far main-beat text is generated, and a chapter's current entries are required by the descriptor, so the news cannot lack one.

Where an entry is missing or an empty list, the NPC falls back to generic NPC text. An NPC says the same thing every time while the state holds. The far lists let NPCs in different cities give different hints.

## NPC dialogue

An NPC with no story text of its own calls `generic_npc_talk role` (`data/scripts/chapter_hinter.inc`; `role` is the `BuildingRole` bit of its building, 0 outdoors; `tools/misc/convert_generic_npc_talk.py` writes it, as the number plus a role comment), which runs the `ShowGenericNpcTalk` special (`npc_talk.h`). The special stores nothing: it picks a line by `IdentityHash(seed, NPC_SALT_TALK, county | localId << 8 | mainIndex << 16)`, with the local id from `gSpecialVar_LastTalked`, so an NPC says the same thing while the main-story-index holds and a different NPC, or a new story state, may say something else. A hinter's generic fallback is this script. In order:

0. Tutorial talk (`GetTutorialCarrier`, below), before everything else so no NPC of a carrier place leaves its topic unsaid.
1. Thank-you: once the main-story-index is past every beat the county hosts, one NPC in three says a thank-you.
2. Gym talk: an NPC in a GYM (with a type) names the leader and type in one of three sentence shapes, then a tip for the type (`sGymTypeTips`: which types are strong against it).
3. Building talk: an NPC in a building says a line from the pool of its role, except one in four, who uses the theme pool.
4. Babble: one in three of the NPCs that would get theme talk says a line from the babble pool instead (lines that name no place or story, so any NPC can say them).
5. Theme talk: an NPC outdoors says a line from the pool of the city's theme.

Generic NPCs give no arc hints: every Pokémon Center has one news NPC (always the center, so players know where to look; the starting town has no center and needs none, its tutorial being obvious), bound with `goto Common_EventScript_PokemonCenterNews` (see "News" above). `tools/misc/check_pokemon_center_news.py`, run by `make check`, fails when a city's `_PokemonCenter_1F` has no NPC without a hide flag bound that way.

Pools are C strings (the test build cannot link script text), expanded through `ExpandHintTemplate` so lines may use `{HINT_CITY}`. They carry no manual line breaks, because the line breaker leaves hand-broken text alone and a hand-broken line overflows once the city name expands. A role or theme without lines asserts, rather than falling back to silence. Far hints naming a direction, far references to other counties and the per-state thank-you variants are not written yet.

Kanto's generic texts extend the pools: `tools/misc/extract_kanto_talk.py` (checked by `make check`) writes `src/data/npc_talk_kanto.h` from the FR/LG maps' plain-talk NPCs (one `msgbox`, no flag or var logic). A role pool is its hand lines then the extracted ones of the same role (by map suffix); the babble pool is extracted outdoor and gatehouse lines; the city and island sign slogans become theme lines ("The motto of {HINT_CITY} is: ..."), each mainland slogan under its own new Kanto theme (`CITY_THEME_EVERGREEN` and the rest; a slogan reuses an Emerald theme only when it means the same, as the start town and the Sevii islands do). Special locations, named houses and any text naming a Kanto place or character are dropped (the tool's `DROP_LABELS` holds the hand-reviewed rest; stage-dependent NPCs are chapter hints, not babble). Cry NPCs ("SPECIES: cry") become `NpcMonTalk` records, with the owner's line when a text in the same map names the species; the plan is for a generated map to place the owner and Pokémon as one generic NPC with a follower, which nothing does yet.

## Suburban routes

NPCs on suburban route tiles (`design_region.md`, "Suburban route tiles") never battle: each says generic talk, and in the tutorial region tutorial talk. They use the route's county for the line pool (the nearest city's county when the route's county has no city) and `{HINT_CITY}` names the nearest city to the NPC's tile (`WriteRouteNpcTalk`, `GetNearestCityCounty`). Routes outside the suburbs keep their trainers. A route NPC runs `generic_route_npc_talk` (script `Common_EventScript_GenericRouteNpcTalk`, special `ShowRouteNpcTalk`), which finds its tile from the map's MAPSEC through `FindSpecialLocationByMapSec`, so only a map named by an outside-city special location (Route 117) can be bound today. A route NPC says thank-you or theme talk only (no building, no gym).

### Tutorial topics

The how-to-play lines (`sTutorialLines`, the vanilla Oldale NPCs' texts) are dealt to places by topic, not hashed per NPC, which could leave a topic unsaid. Each topic has one fixed carrier (`GetTutorialCarrier`, a pure function of the counties of story indices 0 to 2), and every NPC at the carrier says one of the topic's lines while the main-story-index is in blocks 0 or 1 (`IsTutorialPhase`); afterwards they talk like everyone else, so the lines never appear in a shuffled city. The carriers put each topic where its object is:

- tall grass and catching: the route between the start county and the second city;
- healing at a Center: the route between the second city and the third county;
- Potions: the second city's Mart; the PC: its Pokémon Center;
- party order: the start county outdoors; levelling: the second city outdoors (a generated second city need not have a house).

A test walks every seed and requires every topic to be said before the first gym (carrier counties no later than the first gym's story index).

## Open questions

- Tutorial topics are dealt to whole places, so every NPC of a carrier place repeats its topic; dealing to individual NPC slots (for variety) needs the generated NPC lists of a place.

- Talking points for named buildings and per gym type, with parameterized city and leader names, are not all written; every role and theme the special can reach needs a pool.
- Whether towns get a Mart and the daily trader generation are open in `design_pokemon.md`, "Shops and trading".

## Alternatives considered

### A separate required news string per main beat

Each beat would carry its own authored news line for the Pokémon Center, instead of reusing the hint entries.

Pros:
- The news could be worded as news rather than as an NPC's hearsay.

Cons:
- Unneeded: the far main-beat text is generated, so it exists for every beat, and every stage of a chapter already has non-empty hint lists.
- One more string per beat and per chapter stage, to author and keep consistent with the hints.
