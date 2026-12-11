# Kanto reference

Kanto (FireRed/LeafGreen) data for the generic pools (design.md, "Development approach"). Hoenn's is in `Emerald.md`. The goal is that a generated region can draw Kanto's city names, themes, NPC and sign texts and building roles from the same pools as Hoenn's, so randomization is less likely to run out of names, to force a theme onto a county that fails its constraints, or to run out of in-city locations.

## What the ROM can carry

The Emerald ROM cannot reach the FR/LG maps (`tools/mapjson` drops maps whose `region` differs from the build), and the 362 FR/LG layouts plus tilesets are large, so Kanto's maps and tiles stay out until generated maps free space. Text is a different size class: the whole FR/LG script text is about 9,000 strings and 330 KB of source, but only the generic part is wanted (city and island signs, building-role talk, names), which is a few KB. A build tool should extract it from `data/maps/*_Frlg/scripts.inc` into its own data file, outside the map scripts, as the text pools of Milestone 1.

## City themes

The slogans are the city sign texts in the repo (`<City>_Text_CitySign` in `data/maps/*_Frlg/scripts.inc`). Tags are a starting vocabulary like Hoenn's.

| City | Slogan | Tags |
| --- | --- | --- |
| Pallet Town | Shades of your journey await! | start |
| Viridian City | The Eternally Green Paradise | forest |
| Pewter City | A Stone Gray City | mountain |
| Cerulean City | A Mysterious, Blue Aura Surrounds It | water |
| Vermilion City | The Port of Exquisite Sunsets | coast, port |
| Lavender Town | The Noble Purple Town | ancient |
| Celadon City | The City of Rainbow Dreams | entertainment |
| Fuchsia City | Behold! It's Passion Pink! | park |
| Saffron City | Shining, Golden Land of Commerce | industry, capital |
| Cinnabar Island | The Fiery Town of Burning Desire | island, volcano |
| One Island | Friends Gather at Knot Island | island |
| Two Island | Boon Island for Two | island |
| Three Island | Kin Island of Family Bonding | island |
| Four Island | The Warm, Blue, Floe Island | island |
| Five Island | Chrono Island: Where Time Goes | island |
| Six Island | Fortune Island of Aged Wisdom | island |
| Seven Island | Quest Island of Infinity | island |

### Sprite sets

From each town's `map.json` and layout: every town uses `gTileset_General_Frlg` as primary plus its own secondary tileset (`gTileset_<Town>`). Outdoor NPC sprites drop the `OBJ_EVENT_GFX_` prefix; story characters, item balls and HM obstacles are left out.

| Theme | Secondary tileset | Outdoor NPC sprites |
| --- | --- | --- |
| START | PalletTown | FAT_MAN_FRLG, WOMAN_1_FRLG |
| EVERGREEN | ViridianCity | BOY, FAT_MAN_FRLG, OLD_MAN_1, WOMAN_3_FRLG, YOUNGSTER_FRLG |
| STONE | PewterCity | BOY, BUG_CATCHER_FRLG, FAT_MAN_FRLG, LASS_FRLG, MAN, SCIENTIST |
| WATERSIDE | CeruleanCity | BALDING_MAN, COOLTRAINER_M, LASS_FRLG, LITTLE_BOY_FRLG, POLICEMAN, WOMAN_1_FRLG, YOUNGSTER_FRLG; SLOWBRO |
| SUNSET_PORT | VermilionCity | OLD_MAN_1, OLD_MAN_2, SAILOR_FRLG x2, SCIENTIST, WOMAN_1_FRLG; MACHOP |
| NOBLE | LavenderTown | BOY, LITTLE_GIRL_FRLG, WORKER_M |
| RAINBOW | CeladonCity | BOY, FAT_MAN_FRLG, LITTLE_GIRL_FRLG, OLD_MAN_1 x2, OLD_MAN_2, SCIENTIST, WOMAN_2_FRLG; POLIWRATH |
| PASSION | FuchsiaCity | BUG_CATCHER_FRLG, FAT_MAN_FRLG, LASS_FRLG, LITTLE_BOY_FRLG, OLD_MAN_1, YOUNGSTER_FRLG; Safari Pokémon statues (CHANSEY, KANGASKHAN, LAPRAS, SLOWPOKE, VOLTORB) |
| COMMERCE | SaffronCity | BOY, CRUSH_GIRL, LASS_FRLG, MAN, WORKER_M, YOUNGSTER_FRLG; PIDGEOT (ROCKET_M x8 are story) |
| FIERY | CinnabarIsland | OLD_MAN_1, WOMAN_2_FRLG |
| TINY_ISLAND | SeviiIslands123 (One-Three), SeviiIslands45 (Four-Five), SeviiIslands67 (Six-Seven) | BEAUTY_FRLG, BIKER, BOY, BUG_CATCHER_FRLG, CLERK, COOLTRAINER_M, FAT_MAN_FRLG, FISHER, HIKER_FRLG, LITTLE_BOY_FRLG, LITTLE_GIRL_FRLG, MAN, OLD_MAN_1, OLD_WOMAN_FRLG, POKE_MANIAC_FRLG, SAILOR_FRLG, SCIENTIST, WOMAN_1_FRLG; DODUO, NIDORAN_F/M, PSYDUCK |

- A town's secondary tileset holds its unique buildings and ground, so it is the theme's look; a generated town of the theme would need its building metatiles split from the town-specific landmarks (gym, Game Corner, Silph Co.), which is not done.
- A layout has exactly one primary and one secondary tileset (`include/field/fieldmap.h`). FRLG primaries take 640 of the 1024 metatiles and tiles and 7 of the 13 BG palettes, leaving a secondary 384/384/6 (Emerald's split is 512/512/6 and 512/512/7, so FRLG and Emerald tilesets don't mix). Kanto town secondaries use 64 (Cinnabar) to 285 (Sevii 1-3) metatiles; tile and palette counts not checked.
- TINY_ISLAND spans three Sevii tilesets: pick one per generated island (by seed), or settle on one.
- The NPC lists are small samples (3 to 11 sprites); a theme's sprite set probably needs a shared Kanto base pool plus these as its bias.

## Gyms

| Ordinal | City | Type | Leader |
| --- | --- | --- | --- |
| 1 | Pewter | Rock | Brock |
| 2 | Cerulean | Water | Misty |
| 3 | Vermilion | Electric | Lt. Surge |
| 4 | Celadon | Grass | Erika |
| 5 | Fuchsia | Poison | Koga |
| 6 | Saffron | Psychic | Sabrina |
| 7 | Cinnabar | Fire | Blaine |
| 8 | Viridian | Ground | Giovanni |

## Special-location kinds (draft, from memory; check against Bulbapedia)

Using the two enums from `Emerald.md`.

- `RouteLocation`: Viridian Forest (forest), Mt. Moon (cave), Cerulean Cave (cave), Rock Tunnel (tunnel), Diglett's Cave (tunnel), Seafoam Islands (cave), Victory Road (tunnel), Power Plant (facility), Safari Zone (park), Bill's House (roadside building), S.S. Anne (wreck, or a new `ship` kind if it is not abandoned).
- `TownLocation`: Pewter Museum (museum), Celadon Game Corner (entertainment), Celadon Dept. Store (store), Silph Co. (institution), Pokémon Tower (tower), Pokémon Mansion (mansion), the Vermilion harbor (harbor).

This adds three town kinds to Emerald's list (tower, mansion, and possibly a `ship` route kind), and no in-city cave.

## Building roles

Rule: a Kanto building role joins the shared pool only if an Emerald layout and tileset already serve the same role, so adding it costs only text and scripts. Kanto's own layouts are tiny (a map is 200-400 bytes of metatile data); the real asset cost is a map's secondary tileset, so a role is cheap exactly when Emerald has a tileset for it.

In the pool now (use the Emerald layout; Kanto supplies texts):

| Role | Kanto source | Emerald asset it reuses |
| --- | --- | --- |
| house | many generic houses | `LAYOUT_HOUSE1`-`3` |
| Pokémon Center, Mart | every city | Emerald's |
| fan club | Vermilion, Saffron | Slateport's `gTileset_PokemonFanClub` (Lilycove's even uses the generic tileset) |
| school | Viridian | Rustboro's Pokémon School |
| bike shop | Cerulean | Mauville's Rydel's Cycles |
| museum | Pewter | Oceanic and Lilycove museums |
| lab | Oak's Lab, Cinnabar Lab | Birch's Lab and the other Emerald labs |
| day care | Four Island | `gTileset_PokemonDayCare` (a route building in Emerald) |
| Game Corner, department store | Celadon, Two Island | Mauville and Lilycove |
| hot springs | Ember Spa | Lavaridge's springs |
| motel | Celadon Hotel | Cove Lily Motel (generic building tileset) |
| service | Lavender Name Rater, tutors | houses, no unique tile |
| harbor | Sevii harbors | Slateport and Lilycove harbors |

Deferred (each needs a new tileset or maps, so they wait until generated maps free space): Celadon Restaurant (`gTileset_RestaurantHotel`), Celadon Condominiums (`gTileset_Condominiums`), Saffron Dojo (`gTileset_PewterGym`), Silph Co., Pokémon Tower, the Mansion, the Safari Zone office and the Power Plant.

The generic texts are extracted (design_city_npcs.md, "NPC dialogue"). Open: only plain-talk NPCs are read, so the Fan Club's and Name Rater's texts (they have menu logic) and the deferred roles' texts are not in the pools yet.
