#include "global.h"
#include "assertf.h"
#include "line_break.h"
#include "string_util.h"
#include "text.h"
#include "data.h"
#include "battle_main.h"
#include "constants/pokemon.h"
#include "constants/species.h"
#include "constants/identity_salts.h"
#include "main_beats.h"
#include "identity_seed.h"
#include "event_data.h"
#include "global.fieldmap.h"
#include "npc_talk.h"
#include "plot_stage.h"
#include "region_city.h"
#include "region_county.h"
#include "region_plot.h"
#include "region_route.h"
#include "region_tile.h"
#include "chapter.h"

#define LINES_PER_POOL   4

struct TalkPool
{
    const u8 *lines[LINES_PER_POOL];
};

struct TutorialLine
{
    u32 topic;
    const u8 *line;
};

struct ExtractedRoleLine
{
    u32 role;
    const u8 *line;
};

struct ExtractedThemeLine
{
    u32 theme;
    const u8 *line;
};

#include "data/npc_talk_extracted.h"

static const struct TalkPool sThemePools[NUM_CITY_THEMES] =
{
    [CITY_THEME_NONE] = {{COMPOUND_STRING("{HINT_CITY} is a quiet place."), COMPOUND_STRING("Nothing much happens in {HINT_CITY}."), COMPOUND_STRING("People pass through {HINT_CITY} and rarely stay."), COMPOUND_STRING("There's not a lot to see in {HINT_CITY}, but it's home.")}},
    [CITY_THEME_START] = {{COMPOUND_STRING("Every TRAINER's journey starts in a small town like {HINT_CITY}."), COMPOUND_STRING("I've never left {HINT_CITY}, but one day I will."), COMPOUND_STRING("Kids in {HINT_CITY} all dream of getting their first POKéMON."), COMPOUND_STRING("{HINT_CITY} is small, but every big adventure has to start somewhere.")}},
    [CITY_THEME_SCARCE] = {{COMPOUND_STRING("Everything is hard to come by in {HINT_CITY}."), COMPOUND_STRING("We make do with very little here in {HINT_CITY}."), COMPOUND_STRING("Supplies reach {HINT_CITY} slowly, so we never waste anything."), COMPOUND_STRING("Life in {HINT_CITY} is tough, but we look after each other.")}},
    [CITY_THEME_NATURE] = {{COMPOUND_STRING("The trees around {HINT_CITY} are wonderful this time of year."), COMPOUND_STRING("{HINT_CITY} is surrounded by nature. The air is so clean!"), COMPOUND_STRING("Wild POKéMON wander right up to the edge of {HINT_CITY}."), COMPOUND_STRING("I could listen to the birds of {HINT_CITY} all day.")}},
    [CITY_THEME_INDUSTRY] = {{COMPOUND_STRING("Machines hum all day in {HINT_CITY}. You get used to the noise."), COMPOUND_STRING("{HINT_CITY} runs on hard work."), COMPOUND_STRING("Half of {HINT_CITY} works at the factories."), COMPOUND_STRING("Smoke and steel, that's {HINT_CITY}. I wouldn't live anywhere else.")}},
    [CITY_THEME_TINY_ISLAND] = {{COMPOUND_STRING("There isn't much room on this island, but everyone knows everyone."), COMPOUND_STRING("The sea is all you see from {HINT_CITY}."), COMPOUND_STRING("Every boat that reaches {HINT_CITY} is big news."), COMPOUND_STRING("You can walk around all of {HINT_CITY} in a few minutes.")}},
    [CITY_THEME_PORT] = {{COMPOUND_STRING("Ships come and go from {HINT_CITY} all day long."), COMPOUND_STRING("The harbor in {HINT_CITY} never sleeps."), COMPOUND_STRING("Sailors from far away stop in {HINT_CITY} with strange stories."), COMPOUND_STRING("The smell of salt and fish is {HINT_CITY} to me.")}},
    [CITY_THEME_ENTERTAINMENT] = {{COMPOUND_STRING("There is always something going on in {HINT_CITY}!"), COMPOUND_STRING("{HINT_CITY} is the place to be for fun and games."), COMPOUND_STRING("The lights of {HINT_CITY} stay on until morning."), COMPOUND_STRING("Bring plenty of spending money to {HINT_CITY}. You'll need it!")}},
    [CITY_THEME_HIGHLAND] = {{COMPOUND_STRING("The air is thin up here in {HINT_CITY}, but the view is worth it."), COMPOUND_STRING("{HINT_CITY} sits high above the rest of the region."), COMPOUND_STRING("Clouds drift right through the streets of {HINT_CITY}."), COMPOUND_STRING("The climb up to {HINT_CITY} keeps everyone here fit.")}},
    [CITY_THEME_FARMLAND] = {{COMPOUND_STRING("The fields around {HINT_CITY} are golden this season."), COMPOUND_STRING("Most folks in {HINT_CITY} work the land."), COMPOUND_STRING("Our crops in {HINT_CITY} feed half the region."), COMPOUND_STRING("We rise with the sun in {HINT_CITY}, and so do the POKéMON.")}},
    [CITY_THEME_HOT_SPRINGS] = {{COMPOUND_STRING("The hot springs of {HINT_CITY} soothe any ache."), COMPOUND_STRING("Steam drifts through {HINT_CITY} all year round."), COMPOUND_STRING("People travel from all over to bathe in {HINT_CITY}."), COMPOUND_STRING("Winter is the best time for the springs of {HINT_CITY}.")}},
    [CITY_THEME_TREETOP] = {{COMPOUND_STRING("Our homes in {HINT_CITY} are built high in the trees."), COMPOUND_STRING("You can see {HINT_CITY} from far away, up among the branches."), COMPOUND_STRING("Mind the rope bridges in {HINT_CITY}. The wind can be strong."), COMPOUND_STRING("Bird POKéMON are our best neighbors in {HINT_CITY}.")}},
    [CITY_THEME_CAPITAL_COAST] = {{COMPOUND_STRING("{HINT_CITY} is where everything in the region comes together."), COMPOUND_STRING("The coast of {HINT_CITY} is lovely, and busy too."), COMPOUND_STRING("Every road in the region seems to lead to {HINT_CITY}."), COMPOUND_STRING("Big news always reaches {HINT_CITY} first.")}},
    [CITY_THEME_CHERISH] = {{COMPOUND_STRING("{HINT_CITY} is a place to cherish."), COMPOUND_STRING("Take your time in {HINT_CITY}. There's no need to rush."), COMPOUND_STRING("Whoever visits {HINT_CITY} leaves feeling a little lighter."), COMPOUND_STRING("Some memories only make sense in {HINT_CITY}.")}},
    [CITY_THEME_ANCIENT] = {{COMPOUND_STRING("{HINT_CITY} is older than anyone can remember."), COMPOUND_STRING("Ancient stories are told in {HINT_CITY}."), COMPOUND_STRING("The old stones of {HINT_CITY} have seen a lot of history."), COMPOUND_STRING("Scholars come to {HINT_CITY} to read what's carved in the ruins.")}},
    [CITY_THEME_OCEAN_SUNRISE] = {{COMPOUND_STRING("The sun rises over the sea first in {HINT_CITY}."), COMPOUND_STRING("A sunrise in {HINT_CITY} is a sight to see."), COMPOUND_STRING("Wake early in {HINT_CITY}. The sea turns gold."), COMPOUND_STRING("They say a wish made at dawn in {HINT_CITY} comes true.")}},
    [CITY_THEME_LEAGUE] = {{COMPOUND_STRING("The strongest TRAINERS come to {HINT_CITY}."), COMPOUND_STRING("Everyone in {HINT_CITY} dreams of the POKéMON LEAGUE."), COMPOUND_STRING("Only a TRAINER with a lot of BADGES even gets near {HINT_CITY}."), COMPOUND_STRING("The whole region watches what happens in {HINT_CITY}.")}},
    [CITY_THEME_EVERGREEN] = {{COMPOUND_STRING("{HINT_CITY} stays green all year round."), COMPOUND_STRING("The leaves in {HINT_CITY} never seem to fall.")}},
    [CITY_THEME_STONE] = {{COMPOUND_STRING("Gray stone is everywhere in {HINT_CITY}, and we like it that way."), COMPOUND_STRING("The buildings of {HINT_CITY} look carved out of the rock itself.")}},
    [CITY_THEME_WATERSIDE] = {{COMPOUND_STRING("Blue water runs through {HINT_CITY} wherever you look."), COMPOUND_STRING("Flowers bloom along the water in {HINT_CITY}.")}},
    [CITY_THEME_SUNSET_PORT] = {{COMPOUND_STRING("Watch the sunset from the docks of {HINT_CITY}. You won't forget it."), COMPOUND_STRING("Every evening the sea turns orange in {HINT_CITY}.")}},
    [CITY_THEME_NOBLE] = {{COMPOUND_STRING("{HINT_CITY} is a quiet, dignified town."), COMPOUND_STRING("People speak softly in {HINT_CITY}, out of respect.")}},
    [CITY_THEME_RAINBOW] = {{COMPOUND_STRING("Every color of the rainbow shows up in {HINT_CITY}."), COMPOUND_STRING("Dreams get made, and spent, in {HINT_CITY}.")}},
    [CITY_THEME_PASSION] = {{COMPOUND_STRING("Everyone in {HINT_CITY} puts their heart into what they do."), COMPOUND_STRING("Pink blossoms and warm hearts, that's {HINT_CITY}.")}},
    [CITY_THEME_COMMERCE] = {{COMPOUND_STRING("Money changes hands all day in {HINT_CITY}."), COMPOUND_STRING("If it can be sold, you'll find it in {HINT_CITY}.")}},
    [CITY_THEME_FIERY] = {{COMPOUND_STRING("The heat in {HINT_CITY} never lets up."), COMPOUND_STRING("People in {HINT_CITY} burn with ambition.")}},
};

// Indexed by the bit number of the BuildingRole.
static const struct TalkPool sRolePools[NUM_BUILDING_ROLES] =
{
    [0] = {{COMPOUND_STRING("The POKéMON CENTER in {HINT_CITY} is always busy."), COMPOUND_STRING("Rest your POKéMON before heading out."), COMPOUND_STRING("The NURSE here has never turned anyone away."), COMPOUND_STRING("Even a tough TRAINER needs a rest sometimes.")}},
    [1] = {{COMPOUND_STRING("The MART in {HINT_CITY} has everything a TRAINER needs."), COMPOUND_STRING("Stock up on POTIONS before you go."), COMPOUND_STRING("Carry a few extra POKé BALLS. You never know."), COMPOUND_STRING("The clerk here gives good advice on what to buy.")}},
    [2] = {{COMPOUND_STRING("The GYM in {HINT_CITY} is a proving ground."), COMPOUND_STRING("Train hard before you challenge the GYM."), COMPOUND_STRING("A GYM LEADER knows their type inside and out."), COMPOUND_STRING("Watching GYM battles is the best way to learn.")}},
    [3] = {{COMPOUND_STRING("Only the best get this far."), COMPOUND_STRING("The LEAGUE is the end of the road for most TRAINERS."), COMPOUND_STRING("I've watched hundreds of TRAINERS try for the LEAGUE."), COMPOUND_STRING("Every CHAMPION was a beginner once.")}},
    [4] = {{COMPOUND_STRING("Home is where your POKéMON are healed."), COMPOUND_STRING("Come back and rest any time."), COMPOUND_STRING("Our door is always open to tired travelers."), COMPOUND_STRING("A warm meal, a soft bed. What more could you want?")}},
    [5] = {{COMPOUND_STRING("Your things are safe on the PC."), COMPOUND_STRING("Don't leave POKéMON in the PC for too long. They get lonely."), COMPOUND_STRING("Somebody made the PC system. I wonder who."), COMPOUND_STRING("I keep my favorite POKéMON on the PC and visit them.")}},
    [6] = {{COMPOUND_STRING("The MARKET in {HINT_CITY} has bargains."), COMPOUND_STRING("Everything is fresh at the MARKET."), COMPOUND_STRING("Haggle a little at the MARKET. Everyone does."), COMPOUND_STRING("The best stalls in {HINT_CITY} open before dawn.")}},
    [7] = {{COMPOUND_STRING("Many travelers stay at the MOTEL in {HINT_CITY}."), COMPOUND_STRING("A good night's sleep does wonders."), COMPOUND_STRING("The beds here are softer than they look."), COMPOUND_STRING("I meet TRAINERS from all over at this MOTEL.")}},
    [8] = {{COMPOUND_STRING("The HERB SHOP in {HINT_CITY} sells bitter remedies."), COMPOUND_STRING("Herbal medicine works, but it tastes awful."), COMPOUND_STRING("My grandmother swore by herbs for every ailment."), COMPOUND_STRING("Don't mix herbs without asking the shopkeeper first.")}},
    [9] = {{COMPOUND_STRING("Soak in the HOT SPRINGS. You'll feel like new."), COMPOUND_STRING("POKéMON love the hot springs too."), COMPOUND_STRING("The water here is hot enough to melt your troubles."), COMPOUND_STRING("Nothing beats a long soak after a long road.")}},
    [10] = {{COMPOUND_STRING("The HALL in {HINT_CITY} hosts all kinds of events."), COMPOUND_STRING("Something is always happening at the HALL."), COMPOUND_STRING("I never miss an event at the HALL."), COMPOUND_STRING("They're setting up for something big at the HALL.")}},
    [11] = {{COMPOUND_STRING("The FAN CLUB in {HINT_CITY} is full of devoted members."), COMPOUND_STRING("Fans can talk about POKéMON for hours."), COMPOUND_STRING("Our president loves hearing about your favorite POKéMON."), COMPOUND_STRING("Join the FAN CLUB! We have so much to talk about.")}},
    [12] = {{COMPOUND_STRING("The kids at the SCHOOL in {HINT_CITY} study hard."), COMPOUND_STRING("Knowing your types wins battles."), COMPOUND_STRING("Our teacher says no POKéMON is weak, only misunderstood."), COMPOUND_STRING("Pay attention in class. There's a test on types tomorrow.")}},
    [13] = {{COMPOUND_STRING("They offer a useful service here."), COMPOUND_STRING("Ask the staff. They know their stuff."), COMPOUND_STRING("People in {HINT_CITY} rely on this place."), COMPOUND_STRING("Don't be shy. They're happy to help.")}},
    [14] = {{COMPOUND_STRING("This is a nice house, isn't it?"), COMPOUND_STRING("We've lived in {HINT_CITY} for years."), COMPOUND_STRING("Make yourself at home, but mind the POKéMON."), COMPOUND_STRING("Our house is small, but it's warm.")}},
    [15] = {{COMPOUND_STRING("Enter a CONTEST at {HINT_CITY}'s CONTEST HALL and show off your POKéMON."), COMPOUND_STRING("Appeal is what wins a CONTEST."), COMPOUND_STRING("Raising a POKéMON for CONTESTS takes patience."), COMPOUND_STRING("The crowd at the CONTEST HALL can make or break you.")}},
};

static const struct TalkPool sThanksPool =
{
    {COMPOUND_STRING("Thanks to you, things are calmer in {HINT_CITY} these days."), COMPOUND_STRING("Everyone in {HINT_CITY} owes you one!"), COMPOUND_STRING("We heard what you did. {HINT_CITY} won't forget it."), COMPOUND_STRING("It's thanks to TRAINERS like you that {HINT_CITY} is safe.")}
};

// How-to-play lines of vanilla's Oldale NPCs, by topic. A topic's carrier (GetTutorialCarrier) says one of its lines.
static const struct TutorialLine sTutorialLines[] =
{
    {TUTORIAL_TOPIC_PARTY_ORDER, COMPOUND_STRING("When a POKéMON battle starts, the one at the left of the list goes out first. Try switching around the order of your POKéMON. It could give you an advantage.")},
    {TUTORIAL_TOPIC_LEVELLING, COMPOUND_STRING("When POKéMON battle, they eventually level up and become stronger.")},
    {TUTORIAL_TOPIC_LEVELLING, COMPOUND_STRING("If the POKéMON with you become stronger, you'll be able to go farther away from here.")},
    {TUTORIAL_TOPIC_POTION, COMPOUND_STRING("If a POKéMON faints, it won't be able to battle. To prevent that, restore its HP with a POTION.")},
    {TUTORIAL_TOPIC_PC, COMPOUND_STRING("That PC in the corner there is for any POKéMON TRAINER to use. You're welcome to use it, too.")},
    {TUTORIAL_TOPIC_HEALING, COMPOUND_STRING("POKéMON CENTERS are great! You can use their services as much as you like, and it's all for free.")},
    {TUTORIAL_TOPIC_GRASS, COMPOUND_STRING("Wild POKéMON will jump out at you in tall grass. If you want to catch POKéMON, you have to go into the tall grass and search.")},
    {TUTORIAL_TOPIC_HEALING, COMPOUND_STRING("If POKéMON get tired, take them to a POKéMON CENTER.")},
};

// Which type beats a gym of this type. Unlisted types (none, mystery, stellar) have no gym.
static const u8 *const sGymTypeTips[NUMBER_OF_MON_TYPES] =
{
    [TYPE_NORMAL] = COMPOUND_STRING("FIGHTING moves are a good bet."),
    [TYPE_FIGHTING] = COMPOUND_STRING("FLYING and PSYCHIC moves are a good bet."),
    [TYPE_FLYING] = COMPOUND_STRING("ELECTRIC and ICE moves are a good bet."),
    [TYPE_POISON] = COMPOUND_STRING("GROUND and PSYCHIC moves are a good bet."),
    [TYPE_GROUND] = COMPOUND_STRING("WATER, GRASS and ICE moves are a good bet."),
    [TYPE_ROCK] = COMPOUND_STRING("WATER and GRASS moves are a good bet."),
    [TYPE_BUG] = COMPOUND_STRING("FIRE and FLYING moves are a good bet."),
    [TYPE_GHOST] = COMPOUND_STRING("GHOST and DARK moves are a good bet."),
    [TYPE_STEEL] = COMPOUND_STRING("FIRE and GROUND moves are a good bet."),
    [TYPE_FIRE] = COMPOUND_STRING("WATER and ROCK moves are a good bet."),
    [TYPE_WATER] = COMPOUND_STRING("GRASS and ELECTRIC moves are a good bet."),
    [TYPE_GRASS] = COMPOUND_STRING("FIRE and ICE moves are a good bet."),
    [TYPE_ELECTRIC] = COMPOUND_STRING("GROUND moves are a good bet."),
    [TYPE_PSYCHIC] = COMPOUND_STRING("BUG, GHOST and DARK moves are a good bet."),
    [TYPE_ICE] = COMPOUND_STRING("FIRE and FIGHTING moves are a good bet."),
    [TYPE_DRAGON] = COMPOUND_STRING("ICE and DRAGON moves are a good bet."),
    [TYPE_DARK] = COMPOUND_STRING("FIGHTING and FAIRY moves are a good bet."),
    [TYPE_FAIRY] = COMPOUND_STRING("STEEL and POISON moves are a good bet."),
};

static u32 GetPoolSize(const struct TalkPool *pool)
{
    u32 n = 0;

    while (n < LINES_PER_POOL && pool->lines[n] != NULL)
        n++;
    return n;
}

static u32 CountExtractedThemeLines(u32 theme)
{
    u32 i, n = 0;

    for (i = 0; i < ARRAY_COUNT(sExtractedThemeLines); i++)
        n += sExtractedThemeLines[i].theme == theme;
    return n;
}

static const u8 *GetExtractedThemeLine(u32 theme, u32 index)
{
    u32 i;

    for (i = 0; i < ARRAY_COUNT(sExtractedThemeLines); i++)
    {
        if (sExtractedThemeLines[i].theme == theme && index-- == 0)
            return sExtractedThemeLines[i].line;
    }
    return NULL;
}

static u32 CountExtractedRoleLines(u32 role)
{
    u32 i, n = 0;

    for (i = 0; i < ARRAY_COUNT(sExtractedRoleLines); i++)
        n += sExtractedRoleLines[i].role == role;
    return n;
}

static const u8 *GetExtractedRoleLine(u32 role, u32 index)
{
    u32 i;

    for (i = 0; i < ARRAY_COUNT(sExtractedRoleLines); i++)
    {
        if (sExtractedRoleLines[i].role == role && index-- == 0)
            return sExtractedRoleLines[i].line;
    }
    return NULL;
}

u32 GetNpcBabblePoolSize(void)
{
    return ARRAY_COUNT(sExtractedBabbleLines);
}

const u8 *GetNpcBabbleLine(u32 pick)
{
    return sExtractedBabbleLines[pick % ARRAY_COUNT(sExtractedBabbleLines)];
}

u32 GetNpcMonTalkCount(void)
{
    return ARRAY_COUNT(sExtractedMonTalk);
}

const struct NpcMonTalk *GetNpcMonTalk(u32 index)
{
    assertf(index < ARRAY_COUNT(sExtractedMonTalk), "Pokémon talk %d >= %d", index, ARRAY_COUNT(sExtractedMonTalk))
    {
        index = 0;
    }
    return &sExtractedMonTalk[index];
}

u32 CountNpcMonTalk(u32 species)
{
    u32 i, n = 0;

    for (i = 0; i < ARRAY_COUNT(sExtractedMonTalk); i++)
        n += sExtractedMonTalk[i].species == species;
    return n;
}

const struct NpcMonTalk *PickNpcMonTalk(u32 species, u32 pick)
{
    u32 i, n = CountNpcMonTalk(species);

    if (n == 0)
        return NULL;
    pick %= n;
    for (i = 0; i < ARRAY_COUNT(sExtractedMonTalk); i++)
    {
        if (sExtractedMonTalk[i].species == species && pick-- == 0)
            return &sExtractedMonTalk[i];
    }
    return NULL;
}

u32 GetNpcThemePoolSize(u32 theme)
{
    return theme < NUM_CITY_THEMES ? GetPoolSize(&sThemePools[theme]) + CountExtractedThemeLines(theme) : 0;
}

const u8 *GetNpcThemeLine(u32 theme, u32 pick)
{
    u32 size = GetNpcThemePoolSize(theme), own;

    assertf(size != 0, "city theme %d has no talk lines; did you mean to add its pool to sThemePools?", theme)
    {
        return sThemePools[CITY_THEME_NONE].lines[0];
    }
    pick %= size;
    own = GetPoolSize(&sThemePools[theme]);
    return pick < own ? sThemePools[theme].lines[pick] : GetExtractedThemeLine(theme, pick - own);
}

// Bit number of a single BuildingRole bit, or NUM_BUILDING_ROLES when role is not exactly one known bit.
static u32 GetRoleIndex(u32 role)
{
    u32 n;

    for (n = 0; n < NUM_BUILDING_ROLES; n++)
    {
        if (role == (1u << n))
            return n;
    }
    return NUM_BUILDING_ROLES;
}

u32 GetNpcRolePoolSize(u32 role)
{
    u32 n = GetRoleIndex(role);

    return n < NUM_BUILDING_ROLES ? GetPoolSize(&sRolePools[n]) + CountExtractedRoleLines(role) : 0;
}

const u8 *GetNpcRoleLine(u32 role, u32 pick)
{
    u32 size = GetNpcRolePoolSize(role), own;

    assertf(size != 0, "building role 0x%x has no talk lines; did you mean to pass one BuildingRole bit, or to add its pool to sRolePools?", role)
    {
        return sRolePools[0].lines[0];
    }
    pick %= size;
    own = GetPoolSize(&sRolePools[GetRoleIndex(role)]);
    return pick < own ? sRolePools[GetRoleIndex(role)].lines[pick] : GetExtractedRoleLine(role, pick - own);
}

u32 GetNpcTutorialLineCount(void)
{
    return ARRAY_COUNT(sTutorialLines);
}

const u8 *GetNpcTutorialLine(u32 index, u32 *topic)
{
    assertf(index < ARRAY_COUNT(sTutorialLines), "tutorial line %d >= %d", index, ARRAY_COUNT(sTutorialLines))
    {
        index = 0;
    }
    *topic = sTutorialLines[index].topic;
    return sTutorialLines[index].line;
}

// One topic per place, so every NPC there says it and no topic is left to a per-NPC hash. Counties are
// those of story indices 0 to 2 (the first two routes of the game run start-second and second-third).
struct TutorialCarrier GetTutorialCarrier(u32 topic)
{
    u32 start = GetCountyByStoryIdx(0), second = GetCountyByStoryIdx(1), third = GetCountyByStoryIdx(2);

    switch (topic)
    {
    case TUTORIAL_TOPIC_GRASS:
        return (struct TutorialCarrier){TRUE, start, second, 0};
    case TUTORIAL_TOPIC_HEALING:
        return (struct TutorialCarrier){TRUE, second, third, 0};
    case TUTORIAL_TOPIC_POTION:
        return (struct TutorialCarrier){FALSE, second, 0, BUILDING_MART};
    case TUTORIAL_TOPIC_PARTY_ORDER:
        return (struct TutorialCarrier){FALSE, start, 0, 0};
    case TUTORIAL_TOPIC_LEVELLING:
        return (struct TutorialCarrier){FALSE, second, 0, 0}; // outdoors: a generated second city need not have a house
    case TUTORIAL_TOPIC_PC:
        return (struct TutorialCarrier){FALSE, second, 0, BUILDING_POKEMON_CENTER};
    }
    assertf(FALSE, "tutorial topic %d has no carrier; did you mean to add it to GetTutorialCarrier?", topic)
    {
        return (struct TutorialCarrier){FALSE, start, 0, 0};
    }
    return (struct TutorialCarrier){FALSE, start, 0, 0};
}

// Tutorial talk lasts through main-story block 1 (the second tutorial chapter), then NPCs talk as everyone does.
static bool32 IsTutorialPhase(u32 mainIndex)
{
    return GetPlotIndexBlock(mainIndex) <= 1;
}

// The topic carried by the county's building of the role (0 outdoors), or NUM_TUTORIAL_TOPICS.
static u32 GetBuildingTopic(u32 county, u32 role)
{
    u32 topic;

    for (topic = 0; topic < NUM_TUTORIAL_TOPICS; topic++)
    {
        struct TutorialCarrier carrier = GetTutorialCarrier(topic);

        if (!carrier.isRoute && carrier.countyA == county && carrier.role == role)
            return topic;
    }
    return NUM_TUTORIAL_TOPICS;
}

static bool32 IsCellOnRoute(u32 x, u32 y, u32 countyA, u32 countyB)
{
    u32 here = GetCountyFromRegionCell(x, y);
    u32 there = here == countyA ? countyB : countyA;
    u32 i;

    if (here != countyA && here != countyB)
        return FALSE;
    for (i = 0; i < GetCountyRouteHalfTileCount(here, there); i++)
    {
        struct RegionTilePos pos = GetCountyRouteHalfTile(here, there, i);

        if (pos.x == x && pos.y == y)
            return TRUE;
    }
    return FALSE;
}

// The topic carried by the route the cell is on, or NUM_TUTORIAL_TOPICS.
static u32 GetRouteTopic(u32 x, u32 y)
{
    u32 topic;

    for (topic = 0; topic < NUM_TUTORIAL_TOPICS; topic++)
    {
        struct TutorialCarrier carrier = GetTutorialCarrier(topic);

        if (carrier.isRoute && IsCellOnRoute(x, y, carrier.countyA, carrier.countyB))
            return topic;
    }
    return NUM_TUTORIAL_TOPICS;
}

// The pick-th line of the topic.
static const u8 *PickTutorialLine(u32 topic, u32 pick)
{
    u32 i, n = 0;

    for (i = 0; i < ARRAY_COUNT(sTutorialLines); i++)
        n += sTutorialLines[i].topic == topic;
    assertf(n != 0, "tutorial topic %d has no line; did you mean to add one to sTutorialLines?", topic)
    {
        return sTutorialLines[0].line;
    }
    pick %= n;
    for (i = 0; i < ARRAY_COUNT(sTutorialLines); i++)
    {
        if (sTutorialLines[i].topic == topic && pick-- == 0)
            return sTutorialLines[i].line;
    }
    return sTutorialLines[0].line;
}

u32 GetNpcThanksPoolSize(void)
{
    return GetPoolSize(&sThanksPool);
}

const u8 *GetNpcThanksLine(u32 pick)
{
    return sThanksPool.lines[pick % GetNpcThanksPoolSize()];
}

const u8 *GetNpcGymTypeTip(u32 type)
{
    return type < NUMBER_OF_MON_TYPES ? sGymTypeTips[type] : NULL;
}

// TRUE iff the county hosts a beat and the main-story-index is past all of them.
static bool32 IsCountyDoneWithArc(u32 county, u32 mainIndex)
{
    u32 index, host;

    for (index = mainIndex; index < NUM_MAIN_INDICES; index++)
    {
        if (GetMainBeatHost(index, &host) && host == county)
            return FALSE;
    }
    for (index = 0; index < mainIndex && index < NUM_MAIN_INDICES; index++)
    {
        if (GetMainBeatHost(index, &host) && host == county)
            return TRUE;
    }
    return FALSE;
}

static const struct BeatAnchor sNoAnchor = {BEAT_ANCHOR_NPC, ROUTE_ID_NONE, ROUTE_ID_NONE, BEAT_LOCATION_NONE, 0};

static void WriteExpanded(u8 *dst, const u8 *line, u32 county)
{
    ExpandHintTemplate(dst, line, county, &sNoAnchor);
    BreakStringForFieldMessage(dst);
}

// Three fixed shapes around the leader name, the type name and the type's tip.
static void WriteGymTalk(u8 *dst, u32 county, u32 pick)
{
    static const u8 sCityGymLeader[] = _("The GYM LEADER of {HINT_CITY} is ");
    static const u8 sUses[] = _(" uses ");
    static const u8 sTypePokemon[] = _("-type POKéMON. ");
    static const u8 sHeading[] = _("Heading to the GYM? Expect ");
    static const u8 sFrom[] = _("-type POKéMON from ");
    static const u8 sStop[] = _(". ");
    static const u8 sMeans[] = _(" specializes in ");
    u8 buf[200];
    u8 *end = buf;
    const u8 *tip;
    enum Type type = GetCountyGymType(county);

    switch (pick % 3)
    {
    case 0:
        end = StringCopy(end, sCityGymLeader);
        end = WriteGymLeaderName(end, county);
        end = StringCopy(end, sMeans);
        end = StringCopy(end, gTypesInfo[type].name);
        end = StringCopy(end, sTypePokemon);
        break;
    case 1:
        end = WriteGymLeaderName(end, county);
        end = StringCopy(end, sUses);
        end = StringCopy(end, gTypesInfo[type].name);
        end = StringCopy(end, sTypePokemon);
        break;
    default:
        end = StringCopy(end, sHeading);
        end = StringCopy(end, gTypesInfo[type].name);
        end = StringCopy(end, sFrom);
        end = WriteGymLeaderName(end, county);
        end = StringCopy(end, sStop);
        break;
    }
    tip = sGymTypeTips[type];
    assertf(tip != NULL, "gym type %d has no tip; did you mean to add it to sGymTypeTips?", type)
    {
        tip = sStop;
    }
    StringCopy(end, tip);
    WriteExpanded(dst, buf, county);
}

u32 WriteGenericNpcTalk(u8 *dst, u32 county, u32 role, u32 localId, u32 mainIndex)
{
    u32 h, topic;

    assertf(DoesCountyHaveCity(county), "county %d has no city, so no NPC there has generic talk; did you mean a city's county?", county)
    {
        dst[0] = EOS;
        return NPC_TALK_THEME;
    }
    h = IdentityHash(GetPlayerIdentitySeed(), NPC_SALT_TALK, county | (localId << 8) | (mainIndex << 16));
    topic = IsTutorialPhase(mainIndex) ? GetBuildingTopic(county, role) : NUM_TUTORIAL_TOPICS;
    // Before thanks, so no NPC of a carrier place leaves its topic unsaid.
    if (topic != NUM_TUTORIAL_TOPICS)
    {
        WriteExpanded(dst, PickTutorialLine(topic, h >> 8), county);
        return NPC_TALK_TUTORIAL;
    }
    if (h % 3 == 0 && IsCountyDoneWithArc(county, mainIndex)) // the cheap test first: this scans the main plot
    {
        WriteExpanded(dst, GetNpcThanksLine(h >> 8), county);
        return NPC_TALK_THANKS;
    }
    if (role == BUILDING_GYM && GetCountyGymType(county) != TYPE_NONE)
    {
        WriteGymTalk(dst, county, h >> 8);
        return NPC_TALK_GYM;
    }
    if (role != 0 && (h >> 4) % 4 != 0)
    {
        WriteExpanded(dst, GetNpcRoleLine(role, h >> 8), county);
        return NPC_TALK_ROLE;
    }
    if ((h >> 12) % 3 == 0)
    {
        WriteExpanded(dst, GetNpcBabbleLine(h >> 8), county);
        return NPC_TALK_BABBLE;
    }
    WriteExpanded(dst, GetNpcThemeLine(GetCountyCityTheme(county), h >> 8), county);
    return NPC_TALK_THEME;
}

u32 WriteRouteNpcTalk(u8 *dst, u32 x, u32 y, u32 localId, u32 mainIndex)
{
    u32 routeCounty = GetCountyFromRegionCell(x, y);
    u32 hintCounty = GetNearestCityCounty(x, y);
    u32 poolCounty = DoesCountyHaveCity(routeCounty) ? routeCounty : hintCounty;
    u32 topic = IsTutorialPhase(mainIndex) ? GetRouteTopic(x, y) : NUM_TUTORIAL_TOPICS;
    // The cell joins the hash so two routes of one county do not talk alike.
    u32 h = IdentityHash(GetPlayerIdentitySeed(), NPC_SALT_TALK, routeCounty | (localId << 8) | (mainIndex << 16) | (x << 23) | (y << 28));

    if (topic != NUM_TUTORIAL_TOPICS)
    {
        WriteExpanded(dst, PickTutorialLine(topic, h >> 8), hintCounty);
        return NPC_TALK_TUTORIAL;
    }
    if (h % 3 == 0 && IsCountyDoneWithArc(poolCounty, mainIndex))
    {
        WriteExpanded(dst, GetNpcThanksLine(h >> 8), hintCounty);
        return NPC_TALK_THANKS;
    }
    if ((h >> 12) % 3 == 0)
    {
        WriteExpanded(dst, GetNpcBabbleLine(h >> 8), hintCounty);
        return NPC_TALK_BABBLE;
    }
    WriteExpanded(dst, GetNpcThemeLine(GetCountyCityTheme(poolCounty), h >> 8), hintCounty);
    return NPC_TALK_THEME;
}

// Script special: the talking NPC is gSpecialVar_LastTalked and the map's MAPSEC names an outside-city special
// location (design_city_npcs.md, "Suburban routes"). Puts the text in gStringVar4; VAR_RESULT is always TRUE.
void ShowRouteNpcTalk(void)
{
    struct RegionTilePos pos = {0, 0};

    assertf(FindSpecialLocationByMapSec(gMapHeader.regionMapSectionId, &pos), "MAPSEC %d names no outside-city special location, so a route NPC there has no region tile; did you mean generic_npc_talk in a city, or to place a special location on this route?", gMapHeader.regionMapSectionId)
    {
        pos.x = pos.y = 0;
    }
    WriteRouteNpcTalk(gStringVar4, pos.x, pos.y, gSpecialVar_LastTalked, GetMainStoryIndex());
    gSpecialVar_Result = TRUE;
}

// Script special: VAR_0x8004 = the BuildingRole bit of the NPC's building (0 outdoors); the talking NPC is
// gSpecialVar_LastTalked. Puts the text in gStringVar4; VAR_RESULT is always TRUE.
void ShowGenericNpcTalk(void)
{
    WriteGenericNpcTalk(gStringVar4, GetCountyFromCityMapSec(gMapHeader.regionMapSectionId), gSpecialVar_0x8004, gSpecialVar_LastTalked, GetMainStoryIndex());
    gSpecialVar_Result = TRUE;
}
