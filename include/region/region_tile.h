#ifndef GUARD_REGION_TILE_H
#define GUARD_REGION_TILE_H

/**
 * Layer 5 region data: what each region tile (one cell of the 28x15 region map) holds.
 *
 * A county is 5x4 tiles (see region_county.h). Its city, special locations and route tiles are
 * read through the accessors below, which take county ids and region-map cells, never a table
 * index. Stage 2 (hardcoded Emerald) answers from a per-county ROM table; later the same functions
 * answer from per-county hashes, so callers do not change. Tiles are always asked about through
 * their county, because a county is generated from its own header and its neighbors' headers only.
 *
 * Roles are not exclusive, so GetRegionTileFlags() returns a bit set. A special location inside a
 * city shares the city's tile (TILE_CITY | TILE_SPECIAL). TILE_SUBURBAN is derived on demand: a route
 * tile with a suburban place on it, or on a route that reaches the second city or the capital's city
 * (including the intra-county roads and routed places of those two counties). A special location outside a city is
 * itself a route tile (TILE_ROUTE | TILE_SPECIAL), counted by GetCountyRouteTileCount(), so the
 * route reaches it without a gap. Which of the two a location is follows from its kind alone
 * (IsSpecialLocationKindInsideCity). A tile with no flags is empty (sea, mountain, unused).
 * Special locations that sit on a route in Emerald (Glass Workshop, Trick House) are named by their
 * route's MAPSEC; a special location inside a city without its own MAPSEC (Devon Corp) uses the
 * city's. Region cells never include the off-limits outer ring (see GetCountyRegionBounds).
 */

#include "global.h"
#include "region_county.h"
#include "constants/identity_salts.h"

#define MAX_SPECIAL_LOCATIONS_PER_COUNTY 6

enum RegionTileFlags
{
    TILE_CITY    = 1 << 0,
    TILE_SPECIAL = 1 << 1,
    TILE_ROUTE   = 1 << 2,
    TILE_SUBURBAN = 1 << 3, // derived, always with TILE_ROUTE (design_region.md, "Suburban route tiles")
};

struct RegionTilePos
{
    u8 x;
    u8 y;
};

// Two enums in one value space, so a kind says whether the location is inside a city (design_region.md,
// "Special locations"; the Emerald assignment is in Emerald.md).
enum RouteLocationKind
{
    ROUTE_LOCATION_CAVE,
    ROUTE_LOCATION_TUNNEL,
    ROUTE_LOCATION_VOLCANO,
    ROUTE_LOCATION_MOUNTAIN,
    ROUTE_LOCATION_FOREST,
    ROUTE_LOCATION_RUINS,
    ROUTE_LOCATION_TOWER,
    ROUTE_LOCATION_HIDEOUT,
    ROUTE_LOCATION_ISLAND,
    ROUTE_LOCATION_UNDERWATER,
    ROUTE_LOCATION_WRECK,
    ROUTE_LOCATION_PARK,
    ROUTE_LOCATION_FACILITY,
    ROUTE_LOCATION_ROADSIDE_BUILDING,
    ROUTE_LOCATION_ROUTE_FEATURE,
    NUM_ROUTE_LOCATION_KINDS,
};

enum TownLocationKind
{
    TOWN_LOCATION_MUSEUM = NUM_ROUTE_LOCATION_KINDS,
    TOWN_LOCATION_ENTERTAINMENT,
    TOWN_LOCATION_STORE,
    TOWN_LOCATION_HARBOR,
    TOWN_LOCATION_INSTITUTION,
    TOWN_LOCATION_SACRED_CAVE,
    NUM_LOCATION_KINDS,
};

// A property of the place, not of its kind (design_region.md, "Special locations"). Landmarks and detours are
// routed; only landmarks appear on the region-map screen. A pitstop is placed on a free route tile
// after routes are final, so routes never see it. An enclave has a tile but is neither routed nor a
// route tile, and is on the map only if its enclaveOnMap flag is set.
enum LocationClass
{
    LOCATION_CLASS_TOWN, // inside a city
    LOCATION_CLASS_LANDMARK,
    LOCATION_CLASS_DETOUR,
    LOCATION_CLASS_PITSTOP,
    LOCATION_CLASS_ENCLAVE, // no routes; reached by script (design_region.md, "Enclaves")
};

struct SpecialLocation
{
    struct RegionTilePos pos;
    u8 mapSec;
    u8 kind; // enum RouteLocationKind or enum TownLocationKind
    u8 locationClass; // enum LocationClass
    u8 enclaveOnMap; // enclaves only: shown on the region map once unlocked
    u8 suburban; // a routed place or pitstop that makes its route tile suburban; never set on towns or enclaves
};

static inline bool32 IsLocationOnMap(const struct SpecialLocation *location)
{
    return location->locationClass == LOCATION_CLASS_LANDMARK
        || (location->locationClass == LOCATION_CLASS_ENCLAVE && location->enclaveOnMap);
}

static inline bool32 IsSpecialLocationKindInsideCity(u32 kind)
{
    return kind >= NUM_ROUTE_LOCATION_KINDS;
}

// Bit set of enum RegionTileFlags for a region-map cell.
u32 GetRegionTileFlags(u32 x, u32 y);

// Percent of a plain route tile's grass the cell spawns: 50 on a suburban tile, 100 elsewhere. Only the
// plan of a generated route reads it; the hardcoded Emerald maps keep their own grass.
u32 GetRegionTileGrassPercent(u32 x, u32 y);

// County whose city is nearest the cell (Manhattan distance, ties to the lower county id), so a route NPC
// can name a city. Asserts that some county has a city.
u32 GetNearestCityCounty(u32 x, u32 y);

// Cell of the outside-city special location with this MAPSEC, for maps named by one (Route 117). FALSE for
// a plain route's MAPSEC, which no location has.
bool32 FindSpecialLocationByMapSec(u32 mapSec, struct RegionTilePos *pos);

// First cell of the listed plain route (Routes 101 and 102) with this MAPSEC, on its first county's half. FALSE
// for any other MAPSEC. Stand-in for a plain route's own tile until generated maps carry it.
bool32 FindPlainRouteByMapSec(u32 mapSec, struct RegionTilePos *pos);

// TRUE iff the county has population > 0.
bool32 DoesCountyHaveCity(u32 countyId);

// Region cell of the county's city. Asserts that the county has a city.
struct RegionTilePos GetCountyCityPos(u32 countyId);

// MAPSEC naming the county's city. Asserts that the county has a city.
u32 GetCountyCityMapSec(u32 countyId);

u32 GetCountySpecialLocationCount(u32 countyId);

// A pitstop's position is a free route tile, so asking for it plans the county's routes.
struct SpecialLocation GetCountySpecialLocation(u32 countyId, u32 index);

// enum LocationClass, without the position lookup (safe inside route planning).
u32 GetCountySpecialLocationClass(u32 countyId, u32 index);

// Includes the tiles of the county's outside-city special locations.
u32 GetCountyRouteTileCount(u32 countyId);

// Route tiles of the county that hold no location: the room for its pitstops.
u32 GetCountyFreeRouteTileCount(u32 countyId);

// The pitstops of the hardcoded table in county order, as the pool the dealer (region_pitstop.h)
// draws from. A pool entry is a place without a tile or a county.
u32 GetPitstopPoolCount(void);

struct SpecialLocation GetPitstopPoolEntry(u32 poolIndex);

// Region cell of the index-th route tile of the county, in row-major order.
struct RegionTilePos GetCountyRouteTile(u32 countyId, u32 index);

#endif // GUARD_REGION_TILE_H
