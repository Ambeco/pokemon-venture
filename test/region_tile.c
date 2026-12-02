#include "global.h"
#include "constants/region_map_sections.h"
#include "test/test.h"
#include "test/seed_sweep.h"
#include "region_tile.h"
#include "region_route.h"

// Invariants are written over the accessors so they become seed-sweep tests once the generator exists.

#define EMPTY_COUNTY COUNTY_ID(3, 2)

static bool32 IsPosInCounty(u32 countyId, struct RegionTilePos pos)
{
    u32 left, top, right, bottom;

    GetCountyRegionBounds(countyId, &left, &top, &right, &bottom);
    return pos.x >= left && pos.x <= right && pos.y >= top && pos.y <= bottom;
}

TEST("RegionTile: A county has a city iff its population is above zero")
{
    u32 id;

    for (id = 0; id < NUM_COUNTIES; id++)
    {
        u32 left, top, right, bottom, x, y, cities = 0;

        EXPECT_EQ(DoesCountyHaveCity(id), GetCountyHeader(id)->population != 0);
        GetCountyRegionBounds(id, &left, &top, &right, &bottom);
        for (y = top; y <= bottom; y++)
            for (x = left; x <= right; x++)
                cities += (GetRegionTileFlags(x, y) & TILE_CITY) != 0;
        EXPECT_EQ(cities, DoesCountyHaveCity(id) ? 1 : 0);
    }
}

TEST("RegionTile: A city is not in its county's bottom row or rightmost column unless the county is on that edge")
{
    u32 id;

    for (id = 0; id < NUM_COUNTIES; id++)
    {
        u32 left, top, right, bottom;
        struct RegionTilePos pos;

        if (!DoesCountyHaveCity(id))
            continue;
        pos = GetCountyCityPos(id);
        GetCountyRegionBounds(id, &left, &top, &right, &bottom);
        if (COUNTY_Y(id) != COUNTY_ROWS - 1)
            EXPECT_LT(pos.y, bottom);
        if (COUNTY_X(id) != COUNTY_COLS - 1)
            EXPECT_LT(pos.x, right);
    }
}

TEST("RegionTile: City, special-location and route tiles lie inside their county")
{
    u32 id, i;

    for (id = 0; id < NUM_COUNTIES; id++)
    {
        if (DoesCountyHaveCity(id))
            EXPECT_EQ(IsPosInCounty(id, GetCountyCityPos(id)), TRUE);
        for (i = 0; i < GetCountySpecialLocationCount(id); i++)
            EXPECT_EQ(IsPosInCounty(id, GetCountySpecialLocation(id, i).pos), TRUE);
        for (i = 0; i < GetCountyRouteTileCount(id); i++)
            EXPECT_EQ(IsPosInCounty(id, GetCountyRouteTile(id, i)), TRUE);
    }
}

TEST("RegionTile: Every county has a special location except the deliberately empty one")
{
    u32 id;

    for (id = 0; id < NUM_COUNTIES; id++)
    {
        if (id == EMPTY_COUNTY)
        {
            EXPECT_EQ(GetCountySpecialLocationCount(id), 0);
            EXPECT_EQ(GetCountyRouteTileCount(id), 0);
        }
        else
        {
            EXPECT_GT(GetCountySpecialLocationCount(id), 0);
            EXPECT_LE(GetCountySpecialLocationCount(id), MAX_SPECIAL_LOCATIONS_PER_COUNTY);
        }
    }
}

TEST("RegionTile: Special locations are distinct tiles, and a route tile is shared only with an outside-city location")
{
    u32 id, i, j;

    for (id = 0; id < NUM_COUNTIES; id++)
    {
        for (i = 0; i < GetCountySpecialLocationCount(id); i++)
        {
            struct SpecialLocation a = GetCountySpecialLocation(id, i);
            u32 flags = GetRegionTileFlags(a.pos.x, a.pos.y);

            EXPECT(flags & TILE_SPECIAL);
            EXPECT_EQ((flags & TILE_ROUTE) != 0, !IsSpecialLocationKindInsideCity(a.kind) && a.locationClass != LOCATION_CLASS_ENCLAVE);
            for (j = i + 1; j < GetCountySpecialLocationCount(id); j++)
            {
                struct SpecialLocation b = GetCountySpecialLocation(id, j);
                EXPECT(a.pos.x != b.pos.x || a.pos.y != b.pos.y);
            }
        }
        for (i = 0; i < GetCountyRouteTileCount(id); i++)
        {
            struct RegionTilePos pos = GetCountyRouteTile(id, i);
            u32 flags = GetRegionTileFlags(pos.x, pos.y);

            flags &= ~TILE_SUBURBAN;
            EXPECT(flags == TILE_ROUTE || flags == (TILE_ROUTE | TILE_SPECIAL));
        }
    }
}

TEST("RegionTile: Route tiles are listed in row-major order without repeats")
{
    u32 id, i;

    for (id = 0; id < NUM_COUNTIES; id++)
    {
        for (i = 1; i < GetCountyRouteTileCount(id); i++)
        {
            struct RegionTilePos prev = GetCountyRouteTile(id, i - 1);
            struct RegionTilePos cur = GetCountyRouteTile(id, i);
            EXPECT(cur.y > prev.y || (cur.y == prev.y && cur.x > prev.x));
        }
    }
}

TEST("RegionTile: Whole-region tile counts match the per-county accessors")
{
    u32 x, y, id, cities = 0, specials = 0, routes = 0;
    u32 expectCities = 0, expectSpecials = 0, expectRoutes = 0;

    for (y = 0; y < REGION_H; y++)
    {
        for (x = 0; x < REGION_W; x++)
        {
            u32 flags = GetRegionTileFlags(x, y);
            cities += (flags & TILE_CITY) != 0;
            specials += (flags & TILE_SPECIAL) != 0;
            routes += (flags & TILE_ROUTE) != 0;
        }
    }
    for (id = 0; id < NUM_COUNTIES; id++)
    {
        expectCities += DoesCountyHaveCity(id);
        expectSpecials += GetCountySpecialLocationCount(id);
        expectRoutes += GetCountyRouteTileCount(id);
    }
    EXPECT_EQ(cities, expectCities);
    EXPECT_EQ(specials, expectSpecials);
    EXPECT_EQ(routes, expectRoutes);
}

TEST("RegionTile: Cities and special locations are named")
{
    u32 id, i;

    for (id = 0; id < NUM_COUNTIES; id++)
    {
        if (DoesCountyHaveCity(id))
            EXPECT_NE(GetCountyCityMapSec(id), MAPSEC_NONE);
        for (i = 0; i < GetCountySpecialLocationCount(id); i++)
            EXPECT_NE(GetCountySpecialLocation(id, i).mapSec, MAPSEC_NONE);
    }
}

TEST("RegionTile: Emerald cities sit in their Emerald.md counties")
{
    EXPECT_EQ(GetCountyCityMapSec(COUNTY_ID(0, 1)), MAPSEC_RUSTBORO_CITY);
    EXPECT_EQ(GetCountyCityMapSec(COUNTY_ID(4, 0)), MAPSEC_LILYCOVE_CITY);
    EXPECT_EQ(GetCountyCityMapSec(COUNTY_ID(1, 3)), MAPSEC_LITTLEROOT_TOWN);
    EXPECT_EQ(GetCountySpecialLocationCount(COUNTY_ID(2, 0)), 6);
}

TEST("RegionTile: The generated route halves are route tiles, and no route tile is a city tile")
{
    u32 a, b, i;

    for (a = 0; a < NUM_COUNTIES; a++)
    {
        for (b = 0; b < NUM_COUNTIES; b++)
        {
            if (!DoCountiesHaveRoute(a, b))
                continue;
            for (i = 0; i < GetCountyRouteHalfTileCount(a, b); i++)
            {
                struct RegionTilePos pos = GetCountyRouteHalfTile(a, b, i);
                u32 flags = GetRegionTileFlags(pos.x, pos.y);

                EXPECT_EQ((flags & TILE_ROUTE) != 0, (flags & TILE_CITY) == 0);
            }
        }
    }
}

TEST("RegionTile: A pitstop sits on a free route tile; every county with locations has a city or a routed place")
{
    u32 id, i;

    for (id = 0; id < NUM_COUNTIES; id++)
    {
        u32 routed = DoesCountyHaveCity(id);
        u32 enclaves = 0;

        for (i = 0; i < GetCountySpecialLocationCount(id); i++)
        {
            struct SpecialLocation s = GetCountySpecialLocation(id, i);

            routed += s.locationClass != LOCATION_CLASS_PITSTOP && s.locationClass != LOCATION_CLASS_ENCLAVE;
            enclaves += s.locationClass == LOCATION_CLASS_ENCLAVE;
            EXPECT_EQ(IsSpecialLocationKindInsideCity(s.kind), s.locationClass == LOCATION_CLASS_TOWN);
            if (s.locationClass == LOCATION_CLASS_PITSTOP)
                EXPECT_EQ(GetRegionTileFlags(s.pos.x, s.pos.y) & ~TILE_SUBURBAN, TILE_ROUTE | TILE_SPECIAL);
            if (s.locationClass == LOCATION_CLASS_ENCLAVE)
                EXPECT_EQ(GetRegionTileFlags(s.pos.x, s.pos.y), TILE_SPECIAL);
        }
        if (IsCountyEnclaveOnly(id))
        {
            EXPECT_EQ(routed, 0);
            EXPECT_EQ(enclaves, GetCountySpecialLocationCount(id));
            EXPECT_EQ(GetCountyRouteTileCount(id), 0);
        }
        else if (GetCountySpecialLocationCount(id) != 0)
            EXPECT_GT(routed, 0); // the cityless-county pitstop fallback is not implemented
    }
}

TEST("RegionTile: Only landmarks and flagged enclaves are on the map")
{
    EXPECT_EQ(IsLocationOnMap(&(struct SpecialLocation){.locationClass = LOCATION_CLASS_LANDMARK}), TRUE);
    EXPECT_EQ(IsLocationOnMap(&(struct SpecialLocation){.locationClass = LOCATION_CLASS_DETOUR}), FALSE);
    EXPECT_EQ(IsLocationOnMap(&(struct SpecialLocation){.locationClass = LOCATION_CLASS_PITSTOP}), FALSE);
    EXPECT_EQ(IsLocationOnMap(&(struct SpecialLocation){.locationClass = LOCATION_CLASS_ENCLAVE}), FALSE);
    EXPECT_EQ(IsLocationOnMap(&(struct SpecialLocation){.locationClass = LOCATION_CLASS_ENCLAVE, .enclaveOnMap = TRUE}), TRUE);
}

// Each seed reads every route tile of every county, so these tests take a few seeds, not the full sweep.
#define HEAVY_SWEEP_COUNT 3

static bool32 IsTileSuburban(struct RegionTilePos pos)
{
    return (GetRegionTileFlags(pos.x, pos.y) & TILE_SUBURBAN) != 0;
}

// TRUE iff every tile of both halves of the route between a and b, and nothing less, is suburban.
static bool32 IsWholeRouteSuburban(u32 a, u32 b)
{
    u32 i;

    for (i = 0; i < GetCountyRouteHalfTileCount(a, b); i++)
    {
        if (!IsTileSuburban(GetCountyRouteHalfTile(a, b, i)))
            return FALSE;
    }
    for (i = 0; i < GetCountyRouteHalfTileCount(b, a); i++)
    {
        if (!IsTileSuburban(GetCountyRouteHalfTile(b, a, i)))
            return FALSE;
    }
    return TRUE;
}

static bool32 DoesPlaceCarrySuburbanTile(u32 county, struct RegionTilePos pos)
{
    u32 i;

    for (i = 0; i < GetCountySpecialLocationCount(county); i++)
    {
        struct SpecialLocation s = GetCountySpecialLocation(county, i);

        if (s.suburban && s.pos.x == pos.x && s.pos.y == pos.y)
            return TRUE;
    }
    return FALSE;
}

TEST("RegionTile: A suburban tile is a route tile")
{
    u32 i;

    for (i = 0; i < HEAVY_SWEEP_COUNT; i++)
    {
        SetSweepIdentity(i);
        u32 id;

        for (id = 0; id < NUM_COUNTIES; id++)
        {
            u32 left, top, right, bottom, x, y;

            GetCountyRegionBounds(id, &left, &top, &right, &bottom);
            for (y = top; y <= bottom; y++)
            {
                for (x = left; x <= right; x++)
                {
                    u32 flags = GetRegionTileFlags(x, y);

                    if (flags & TILE_SUBURBAN)
                        EXPECT(flags & TILE_ROUTE);
                }
            }
        }
    }
}

TEST("RegionTile: A suburban place marks its own tile; a pool entry keeps the flag; towns and enclaves have none")
{
    u32 i, j, seed, id, suburbanPlaces = 0;

    FOR_EACH_SWEEP_SEED(i, seed)
    {
        for (id = 0; id < NUM_COUNTIES; id++)
        {
            for (j = 0; j < GetCountySpecialLocationCount(id); j++)
            {
                struct SpecialLocation s = GetCountySpecialLocation(id, j);

                if (s.locationClass == LOCATION_CLASS_TOWN || s.locationClass == LOCATION_CLASS_ENCLAVE)
                    EXPECT_EQ(s.suburban, FALSE);
                if (s.suburban)
                {
                    EXPECT(IsTileSuburban(s.pos));
                    suburbanPlaces++;
                }
            }
        }
    }
    EXPECT_GT(suburbanPlaces, 0);
    for (i = 0; i < GetPitstopPoolCount(); i++)
    {
        struct SpecialLocation s = GetPitstopPoolEntry(i);

        // Roadside buildings are suburban, caves, forests and ruins are not.
        EXPECT_EQ(s.suburban != 0, s.kind == ROUTE_LOCATION_ROADSIDE_BUILDING);
    }
}

TEST("RegionTile: The routes through the second city, the first two routes of the game, are wholly suburban")
{
    u32 i, seed;

    FOR_EACH_SWEEP_SEED(i, seed)
    {
        u32 start = GetCountyByStoryIdx(0), second = GetCountyByStoryIdx(1), third = GetCountyByStoryIdx(2);

        EXPECT(DoCountiesHaveRoute(start, second));
        EXPECT(DoCountiesHaveRoute(second, third));
        EXPECT(IsWholeRouteSuburban(start, second));
        EXPECT(IsWholeRouteSuburban(second, third));
    }
}

TEST("RegionTile: Every route that reaches the capital's city is wholly suburban, and so are its own roads")
{
    u32 i, seed;

    FOR_EACH_SWEEP_SEED(i, seed)
    {
        u32 capital = GetRegionHeader()->capital, n, s;

        for (n = 0; n < NUM_COUNTIES; n++)
        {
            struct RegionTilePos posCapital, posOther;

            if (!DoCountiesHaveRoute(capital, n) || !GetCountyPairRouteEndpoints(capital, n, &posCapital, &posOther))
                continue;
            if (posCapital.x == GetCountyCityPos(capital).x && posCapital.y == GetCountyCityPos(capital).y)
                EXPECT(IsWholeRouteSuburban(capital, n));
        }
        for (s = 0; s < GetCountySpecialLocationCount(capital); s++)
        {
            u32 t;

            for (t = 0; t < GetCountyIntraRouteTileCount(capital, s); t++)
                EXPECT(IsTileSuburban(GetCountyIntraRouteTile(capital, s, t)));
        }
    }
}

TEST("RegionTile: A suburban route tile spawns half the grass and every other tile all of it")
{
    u32 id, t, half = 0, full = 0;

    for (id = 0; id < NUM_COUNTIES; id++)
    {
        for (t = 0; t < GetCountyRouteTileCount(id); t++)
        {
            struct RegionTilePos pos = GetCountyRouteTile(id, t);
            u32 percent = GetRegionTileGrassPercent(pos.x, pos.y);

            EXPECT_EQ(percent, IsTileSuburban(pos) ? 50 : 100);
            half += percent == 50;
            full += percent == 100;
        }
    }
    EXPECT_GT(half, 0);
    EXPECT_GT(full, 0);
    EXPECT_EQ(GetRegionTileGrassPercent(GetCountyCityPos(GetCountyByStoryIdx(0)).x, GetCountyCityPos(GetCountyByStoryIdx(0)).y), 100);
}

TEST("RegionTile: The nearest city of a cell is a city no other city beats, and a city's own cell names its county")
{
    u32 id, x, y;

    for (id = 0; id < NUM_COUNTIES; id++)
    {
        if (DoesCountyHaveCity(id))
            EXPECT_EQ(GetNearestCityCounty(GetCountyCityPos(id).x, GetCountyCityPos(id).y), id);
    }
    for (y = 0; y < REGION_H; y += 2)
    {
        for (x = 0; x < REGION_W; x += 3)
        {
            u32 nearest = GetNearestCityCounty(x, y);
            struct RegionTilePos best = GetCountyCityPos(nearest);
            u32 bestDistance = abs((s32)best.x - (s32)x) + abs((s32)best.y - (s32)y);

            EXPECT_EQ(DoesCountyHaveCity(nearest), TRUE);
            for (id = 0; id < NUM_COUNTIES; id++)
            {
                struct RegionTilePos city;

                if (!DoesCountyHaveCity(id))
                    continue;
                city = GetCountyCityPos(id);
                EXPECT_LE(bestDistance, abs((s32)city.x - (s32)x) + abs((s32)city.y - (s32)y));
            }
        }
    }
}

TEST("RegionTile: A route named by a special location's MAPSEC is found at that location, and a plain route is not")
{
    u32 id, i;
    struct RegionTilePos pos;

    for (id = 0; id < NUM_COUNTIES; id++)
    {
        for (i = 0; i < GetCountySpecialLocationCount(id); i++)
        {
            struct SpecialLocation s = GetCountySpecialLocation(id, i);

            if (s.locationClass == LOCATION_CLASS_TOWN || s.locationClass == LOCATION_CLASS_ENCLAVE)
                continue;
            EXPECT_EQ(FindSpecialLocationByMapSec(s.mapSec, &pos), TRUE);
            EXPECT_EQ(pos.x, s.pos.x);
            EXPECT_EQ(pos.y, s.pos.y);
        }
    }
    EXPECT_EQ(FindSpecialLocationByMapSec(MAPSEC_ROUTE_101, &pos), FALSE);
}

TEST("RegionTile: A county with no suburban city and no route to one is suburban only where a place says so")
{
    u32 i;

    for (i = 0; i < HEAVY_SWEEP_COUNT; i++)
    {
        SetSweepIdentity(i);
        u32 id, n, t;

        for (id = 0; id < NUM_COUNTIES; id++)
        {
            bool32 near = id == GetRegionHeader()->capital || GetCountyHeader(id)->storyIdx == 1;

            for (n = 0; n < NUM_COUNTIES; n++)
            {
                if (DoCountiesHaveRoute(id, n))
                    near |= n == GetRegionHeader()->capital || GetCountyHeader(n)->storyIdx == 1;
            }
            if (near)
                continue;
            for (t = 0; t < GetCountyRouteTileCount(id); t++)
            {
                struct RegionTilePos pos = GetCountyRouteTile(id, t);

                EXPECT_EQ(IsTileSuburban(pos), DoesPlaceCarrySuburbanTile(id, pos));
            }
        }
    }
}
