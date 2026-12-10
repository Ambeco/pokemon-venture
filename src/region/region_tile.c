#include "global.h"
#include "assertf.h"
#include "constants/region_map_sections.h"
#include "region_tile.h"
#include "region_route.h"
#include "identity_seed.h"

#include "data/region/emerald_tiles.h"

// Region cell (x, y) is grid tile (x + 1, y + 1); the off-limits ring is never stored.
static struct RegionTilePos LocalTileToPos(u32 countyId, u32 tile)
{
    struct RegionTilePos pos;

    AGB_ASSERT(tile < COUNTY_TILES_W * COUNTY_TILES_H);
    pos.x = COUNTY_X(countyId) * COUNTY_TILES_W + tile % COUNTY_TILES_W - 1;
    pos.y = COUNTY_Y(countyId) * COUNTY_TILES_H + tile / COUNTY_TILES_W - 1;
    return pos;
}

static const struct CountyTiles *GetCountyTiles(u32 countyId)
{
    AGB_ASSERT(countyId < NUM_COUNTIES);
    // The assert does not stop execution in release builds; the clamp keeps GCC's bounds check quiet.
    return &sEmeraldTiles[countyId < NUM_COUNTIES ? countyId : 0];
}

static u32 LocalTileOfRegionCell(u32 x, u32 y)
{
    return (x + 1) % COUNTY_TILES_W + ((y + 1) % COUNTY_TILES_H) * COUNTY_TILES_W;
}

// The county's halves of its generated routes plus its outside-city locations. A road that
// crosses a city tile is absorbed by the city, so route tiles never carry TILE_CITY.
static u32 GetCountyRouteMask(u32 countyId)
{
    const struct CountyTiles *tiles = GetCountyTiles(countyId);
    u32 mask = 0;
    u32 neighbor, i;

    for (i = 0; i < tiles->numSpecials; i++)
    {
        if (tiles->specials[i].locationClass != LOCATION_CLASS_PITSTOP
            && tiles->specials[i].locationClass != LOCATION_CLASS_ENCLAVE
            && !IsSpecialLocationKindInsideCity(tiles->specials[i].kind))
            mask |= 1u << tiles->specials[i].tile;
    }
    for (neighbor = 0; neighbor < NUM_COUNTIES; neighbor++)
    {
        if (!DoCountiesHaveRoute(countyId, neighbor))
            continue;
        for (i = 0; i < GetCountyRouteHalfTileCount(countyId, neighbor); i++)
        {
            struct RegionTilePos pos = GetCountyRouteHalfTile(countyId, neighbor, i);

            mask |= 1u << LocalTileOfRegionCell(pos.x, pos.y);
        }
    }
    for (i = 0; i < tiles->numSpecials; i++)
    {
        u32 j;

        for (j = 0; j < GetCountyIntraRouteTileCount(countyId, i); j++)
        {
            struct RegionTilePos pos = GetCountyIntraRouteTile(countyId, i, j);

            mask |= 1u << LocalTileOfRegionCell(pos.x, pos.y);
        }
    }
    if (tiles->cityTile != NO_TILE)
        mask &= ~(1u << tiles->cityTile);
    return mask;
}

// The county's route tiles that hold no location.
static u32 GetFreeRouteMask(u32 countyId)
{
    const struct CountyTiles *tiles = GetCountyTiles(countyId);
    u32 mask = GetCountyRouteMask(countyId);
    u32 i;

    for (i = 0; i < tiles->numSpecials; i++)
    {
        if (tiles->specials[i].locationClass != LOCATION_CLASS_PITSTOP && tiles->specials[i].tile != NO_TILE)
            mask &= ~(1u << tiles->specials[i].tile);
    }
    return mask;
}

// Pitstops are dealt onto free route tiles in table order, each by a hash over what is left.
static u32 GetPitstopLocalTile(u32 countyId, u32 index)
{
    const struct CountyTiles *tiles = GetCountyTiles(countyId);
    u32 free = GetFreeRouteMask(countyId);
    u32 i, tile = 0;

    AGB_ASSERT(index < tiles->numSpecials);
    for (i = 0; i <= index && i < tiles->numSpecials; i++)
    {
        u32 pick;

        if (tiles->specials[i].locationClass != LOCATION_CLASS_PITSTOP)
            continue;
        AGB_ASSERT(free != 0); // no free route tile: the county has no room for this pitstop
        pick = IdentityHash(GetPlayerIdentitySeed(), REGION_SALT_PITSTOP, countyId << 8 | i) % __builtin_popcount(free);
        for (tile = 0; ; tile++)
        {
            if ((free & (1u << tile)) && pick-- == 0)
                break;
        }
        free &= ~(1u << tile);
    }
    return tile;
}

static u32 GetSpecialLocalTile(u32 countyId, u32 index)
{
    const struct CountyTiles *tiles = GetCountyTiles(countyId);

    return tiles->specials[index].locationClass == LOCATION_CLASS_PITSTOP
        ? GetPitstopLocalTile(countyId, index) : tiles->specials[index].tile;
}

// The second city (story index 1) and the capital's city are the suburban cities.
static bool32 IsSuburbanCityCounty(u32 countyId)
{
    return DoesCountyHaveCity(countyId)
        && (GetCountyHeader(countyId)->storyIdx == 1 || countyId == GetRegionHeader()->capital);
}

static bool32 IsPosCityOfCounty(u32 countyId, struct RegionTilePos pos)
{
    struct RegionTilePos city;

    if (!DoesCountyHaveCity(countyId))
        return FALSE;
    city = GetCountyCityPos(countyId);
    return city.x == pos.x && city.y == pos.y;
}

// TRUE iff the route between two counties ends at a suburban city.
static bool32 DoesRouteReachSuburbanCity(u32 countyA, u32 countyB)
{
    struct RegionTilePos posA, posB;

    if (!GetCountyPairRouteEndpoints(countyA, countyB, &posA, &posB))
        return FALSE;
    return (IsSuburbanCityCounty(countyA) && IsPosCityOfCounty(countyA, posA))
        || (IsSuburbanCityCounty(countyB) && IsPosCityOfCounty(countyB, posB));
}

static bool32 IsRoutedOutsideCityPlace(const struct SpecialTile *special)
{
    return special->locationClass != LOCATION_CLASS_PITSTOP && special->locationClass != LOCATION_CLASS_ENCLAVE
        && !IsSpecialLocationKindInsideCity(special->kind);
}

// Houses and city locations never sit on a route tile (the city tile is no route tile), so only a
// suburban place and the two suburban cities' routes can set it. A route is suburban over both
// halves and every intra-county road of a suburban city's county, whichever route owns a shared run.
static bool32 IsRouteTileSuburban(u32 countyId, u32 tile, u32 x, u32 y)
{
    const struct CountyTiles *tiles = GetCountyTiles(countyId);
    u32 neighbor, i, j;

    for (i = 0; i < tiles->numSpecials; i++)
    {
        if (tiles->specials[i].suburban && GetSpecialLocalTile(countyId, i) == tile)
            return TRUE;
    }
    for (neighbor = 0; neighbor < NUM_COUNTIES; neighbor++)
    {
        if (!DoCountiesHaveRoute(countyId, neighbor))
            continue;
        for (j = 0; j < GetCountyRouteHalfTileCount(countyId, neighbor); j++)
        {
            struct RegionTilePos pos = GetCountyRouteHalfTile(countyId, neighbor, j);

            // The endpoint scan is dearer than the tile match, so it comes second.
            if (pos.x == x && pos.y == y && DoesRouteReachSuburbanCity(countyId, neighbor))
                return TRUE;
        }
    }
    if (!IsSuburbanCityCounty(countyId))
        return FALSE;
    for (i = 0; i < tiles->numSpecials; i++)
    {
        if (IsRoutedOutsideCityPlace(&tiles->specials[i]) && tiles->specials[i].tile == tile)
            return TRUE;
        for (j = 0; j < GetCountyIntraRouteTileCount(countyId, i); j++)
        {
            struct RegionTilePos pos = GetCountyIntraRouteTile(countyId, i, j);

            if (pos.x == x && pos.y == y)
                return TRUE;
        }
    }
    return FALSE;
}

u32 GetRegionTileFlags(u32 x, u32 y)
{
    u32 countyId = GetCountyFromRegionCell(x, y);
    u32 tile = LocalTileOfRegionCell(x, y);
    const struct CountyTiles *tiles = GetCountyTiles(countyId);
    u32 flags = 0;
    u32 i;

    if (tiles->cityTile == tile)
        flags |= TILE_CITY;
    for (i = 0; i < tiles->numSpecials; i++)
    {
        if (GetSpecialLocalTile(countyId, i) == tile)
            flags |= TILE_SPECIAL;
    }
    if (GetCountyRouteMask(countyId) & (1u << tile))
    {
        flags |= TILE_ROUTE;
        if (IsRouteTileSuburban(countyId, tile, x, y))
            flags |= TILE_SUBURBAN;
    }
    return flags;
}

u32 GetRegionTileGrassPercent(u32 x, u32 y)
{
    return (GetRegionTileFlags(x, y) & TILE_SUBURBAN) ? 50 : 100;
}

u32 GetNearestCityCounty(u32 x, u32 y)
{
    u32 id, best = NUM_COUNTIES, bestDistance = 0xFFFFFFFF;

    for (id = 0; id < NUM_COUNTIES; id++)
    {
        struct RegionTilePos city;
        u32 distance;

        if (!DoesCountyHaveCity(id))
            continue;
        city = GetCountyCityPos(id);
        distance = abs((s32)city.x - (s32)x) + abs((s32)city.y - (s32)y);
        if (distance < bestDistance)
        {
            bestDistance = distance;
            best = id;
        }
    }
    assertf(best != NUM_COUNTIES, "no county has a city, so cell (%d, %d) has no nearest city; did you mean to generate a region with a city?", x, y)
    {
        return 0;
    }
    return best;
}

bool32 FindPlainRouteByMapSec(u32 mapSec, struct RegionTilePos *pos)
{
    u32 i;

    for (i = 0; i < ARRAY_COUNT(sEmeraldPlainRoutes); i++)
    {
        const struct PlainRoute *route = &sEmeraldPlainRoutes[i];

        if (route->mapSec != mapSec)
            continue;
        assertf(GetCountyRouteHalfTileCount(route->countyA, route->countyB) != 0, "plain route MAPSEC %d lists counties %d and %d, which have no route between them; did you mean a neighboring county?", mapSec, route->countyA, route->countyB)
        {
            return FALSE;
        }
        *pos = GetCountyRouteHalfTile(route->countyA, route->countyB, 0);
        return TRUE;
    }
    return FALSE;
}

bool32 FindSpecialLocationByMapSec(u32 mapSec, struct RegionTilePos *pos)
{
    u32 id, i;

    for (id = 0; id < NUM_COUNTIES; id++)
    {
        for (i = 0; i < GetCountyTiles(id)->numSpecials; i++)
        {
            const struct SpecialTile *special = &GetCountyTiles(id)->specials[i];

            if (special->mapSec != mapSec || special->locationClass == LOCATION_CLASS_ENCLAVE
             || IsSpecialLocationKindInsideCity(special->kind))
                continue;
            *pos = LocalTileToPos(id, GetSpecialLocalTile(id, i));
            return TRUE;
        }
    }
    return FALSE;
}

bool32 DoesCountyHaveCity(u32 countyId)
{
    return GetCountyHeader(countyId)->population != 0;
}

struct RegionTilePos GetCountyCityPos(u32 countyId)
{
    AGB_ASSERT(DoesCountyHaveCity(countyId));
    return LocalTileToPos(countyId, GetCountyTiles(countyId)->cityTile);
}

u32 GetCountyCityMapSec(u32 countyId)
{
    AGB_ASSERT(DoesCountyHaveCity(countyId));
    return GetCountyTiles(countyId)->cityMapSec;
}

u32 GetCountySpecialLocationCount(u32 countyId)
{
    return GetCountyTiles(countyId)->numSpecials;
}

struct SpecialLocation GetCountySpecialLocation(u32 countyId, u32 index)
{
    const struct CountyTiles *tiles = GetCountyTiles(countyId);
    struct SpecialLocation location;

    AGB_ASSERT(index < tiles->numSpecials);
    location.pos = LocalTileToPos(countyId, GetSpecialLocalTile(countyId, index));
    location.mapSec = tiles->specials[index].mapSec;
    location.kind = tiles->specials[index].kind;
    location.locationClass = tiles->specials[index].locationClass;
    location.enclaveOnMap = tiles->specials[index].enclaveOnMap;
    location.suburban = tiles->specials[index].suburban;
    return location;
}

u32 GetCountySpecialLocationClass(u32 countyId, u32 index)
{
    AGB_ASSERT(index < GetCountyTiles(countyId)->numSpecials);
    return GetCountyTiles(countyId)->specials[index].locationClass;
}

u32 GetCountyFreeRouteTileCount(u32 countyId)
{
    return __builtin_popcount(GetFreeRouteMask(countyId));
}

u32 GetPitstopPoolCount(void)
{
    u32 id, i, count = 0;

    for (id = 0; id < NUM_COUNTIES; id++)
    {
        for (i = 0; i < sEmeraldTiles[id].numSpecials; i++)
            count += sEmeraldTiles[id].specials[i].locationClass == LOCATION_CLASS_PITSTOP;
    }
    return count;
}

struct SpecialLocation GetPitstopPoolEntry(u32 poolIndex)
{
    u32 id, i;
    struct SpecialLocation location = {};

    for (id = 0; id < NUM_COUNTIES; id++)
    {
        for (i = 0; i < sEmeraldTiles[id].numSpecials; i++)
        {
            const struct SpecialTile *special = &sEmeraldTiles[id].specials[i];

            if (special->locationClass != LOCATION_CLASS_PITSTOP || poolIndex-- != 0)
                continue;
            location.mapSec = special->mapSec;
            location.kind = special->kind;
            location.locationClass = LOCATION_CLASS_PITSTOP;
            location.suburban = special->suburban;
            return location;
        }
    }
    AGB_ASSERT(FALSE); // poolIndex must be below GetPitstopPoolCount()
    return location;
}

u32 GetCountyRouteTileCount(u32 countyId)
{
    return __builtin_popcount(GetCountyRouteMask(countyId));
}

struct RegionTilePos GetCountyRouteTile(u32 countyId, u32 index)
{
    u32 mask = GetCountyRouteMask(countyId);
    u32 tile;

    AGB_ASSERT(index < __builtin_popcount(mask));
    for (tile = 0; tile < COUNTY_TILES_W * COUNTY_TILES_H; tile++)
    {
        if ((mask & (1u << tile)) && index-- == 0)
            break;
    }
    return LocalTileToPos(countyId, tile);
}
