#!/usr/bin/env python3
"""Extracts Kanto's and Hoenn's generic NPC texts into src/data/npc_talk_extracted.h (Kanto.md, "What the ROM can carry").

Kanto is read from the repo's `data/maps/*_Frlg`; Hoenn from vanilla Emerald, the commit VANILLA_COMMIT (the
current Emerald maps have most plain NPCs converted to `generic_npc_talk`, which dropped their texts).

Only plain-talk NPCs are read: a trainer-less object whose script is talk, turns, cries and movement around one
`msgbox` (no flag, var or item logic, so no story stage). Each text is then sorted by its map:
  - role lines: a house, shop, Pokémon Center, school, fan club, hotel, spa, herb shop, hall, contest hall,
    bike shop or day care;
  - babble: an outdoor or gatehouse NPC whose text names no place or character;
  - mon talk: "SPECIES: cry" NPCs (species from their `playmoncry`; one entry per distinct cry), with the
    owner's line where OWNERS names one;
  - theme lines: Kanto's city and island sign slogans.
Special locations, named houses and texts with place or character names or placeholders are dropped; the
`DROP_LABELS` and `OWNERS` tables hold the hand review. Output is deterministic; --check fails when the committed
file is stale, --report lists every kept and dropped text.
"""
import argparse
import glob
import io
import json
import os
import re
import subprocess
import sys
import tarfile

from map_scripts import body_commands, repo_root, split_labels

OUT = 'src/data/npc_talk_extracted.h'
VANILLA_COMMIT = 'a043d16cde'  # the last commit before the first chapter port (notes.md, "Vanilla state scan")
MAX_TEXT_LEN = 150
TALK_OK = {'lock', 'lockall', 'faceplayer', 'msgbox', 'release', 'releaseall', 'end', 'closemessage',
           'applymovement', 'waitmovement', 'textcolor', 'waitse', 'playmoncry', 'waitmoncry', 'delay'}
CRY_TEXT = re.compile(r'^[A-Z♀♂\' .-]+: (.+)$')

# Role by map-name suffix; first match wins. A map matching SPECIAL_MAP or no suffix is dropped.
ROLE_SUFFIXES = [
    (r'_PokemonCenter_[12]F$', 'BUILDING_POKEMON_CENTER'), (r'_Mart$', 'BUILDING_MART'),
    (r'_(School|PokemonSchool)$', 'BUILDING_SCHOOL'), (r'_Pokemon(Trainer)?FanClub$', 'BUILDING_FAN_CLUB'),
    (r'_(Hotel|CoveLilyMotel_[12]F)$', 'BUILDING_MOTEL'), (r'_EmberSpa$', 'BUILDING_HOT_SPRINGS'),
    (r'_HerbShop$', 'BUILDING_HERB_SHOP'), (r'_Hall$', 'BUILDING_HALL'),
    (r'_Contest(Hall|Lobby)$', 'BUILDING_CONTEST_HALL'), (r'_(BikeShop|DayCare)$', 'BUILDING_SERVICE'),
    (r'_(House\d*|Flat\d_\dF)$', 'BUILDING_HOUSE'),
]
SPECIAL_MAP = re.compile(r'^(BattleFrontier|SSAnne|SafariZone|PokemonTower|TrainerTower)')
OUTDOOR_MAP = re.compile(r'^([A-Za-z]+(City|Town|Island)|Route\d+)$|^Route\d+_\w+Entrance_[12]F$')

# Kanto city or island to its theme. A slogan gets its own theme unless it means the same as an existing one
# (the start town, the Sevii islands); unlisted cities give no theme lines.
CITY_THEMES = {
    'PalletTown': 'CITY_THEME_START', 'ViridianCity': 'CITY_THEME_EVERGREEN', 'PewterCity': 'CITY_THEME_STONE',
    'CeruleanCity': 'CITY_THEME_WATERSIDE', 'VermilionCity': 'CITY_THEME_SUNSET_PORT',
    'LavenderTown': 'CITY_THEME_NOBLE', 'CeladonCity': 'CITY_THEME_RAINBOW', 'FuchsiaCity': 'CITY_THEME_PASSION',
    'SaffronCity': 'CITY_THEME_COMMERCE', 'CinnabarIsland': 'CITY_THEME_FIERY',
    'OneIsland': 'CITY_THEME_TINY_ISLAND', 'TwoIsland': 'CITY_THEME_TINY_ISLAND',
    'ThreeIsland': 'CITY_THEME_TINY_ISLAND', 'FourIsland': 'CITY_THEME_TINY_ISLAND',
    'FiveIsland': 'CITY_THEME_TINY_ISLAND', 'SixIsland': 'CITY_THEME_TINY_ISLAND',
    'SevenIsland': 'CITY_THEME_TINY_ISLAND',
}
SKIP_VOCAB = {
    'HOUSE', 'MART', 'GYM', 'CENTER', 'POKEMON', 'ROOM', 'ENTRANCE', 'EXIT', 'CAVE', 'ROAD', 'FOREST', 'TOWER',
    'ISLAND', 'TOWN', 'CITY', 'STORE', 'ROUTE', 'LAB', 'SHOP', 'CLUB', 'SCHOOL', 'MUSEUM', 'HOTEL', 'RESTAURANT',
    'NORTH', 'SOUTH', 'EAST', 'WEST', 'ONE', 'TWO', 'THREE', 'FOUR', 'FIVE', 'SIX', 'SEVEN', 'BACK', 'FRONT',
    'DEPARTMENT', 'GAME', 'CORNER', 'FLOOR', 'BEACH', 'TREASURE', 'RESORT', 'MOUNT', 'DAY', 'CARE', 'FAN', 'BIKE',
    'OUTSIDE', 'TRAINER', 'BERRY', 'ZONE', 'PATH', 'ROCK', 'UNDERGROUND', 'TUNNEL', 'POWER', 'PLANT', 'LOST',
    'HALL', 'CONTEST', 'LOBBY', 'FLAT', 'SEA', 'WATER', 'MARKET', 'COVE', 'LILY', 'MOTEL', 'HERB', 'LEAF',
}
KANTO_NAMES = {
    'BROCK', 'MISTY', 'SURGE', 'ERIKA', 'KOGA', 'SABRINA', 'BLAINE', 'GIOVANNI', 'OAK', 'BILL', 'FUJI', 'LORELEI',
    'BRUNO', 'AGATHA', 'LANCE', 'SILPH', 'ROCKET', 'KANTO', 'SEVII', 'LEAGUE', 'ELITE', 'CHAMPION', 'SAFARI',
    'WARDEN', 'TAMORI', 'KINDLE', 'EMBER', 'ERIK', 'SARA', 'COPYCAT', 'CAPTAIN', 'JOURNAL', 'CYCLING', 'BOSS',
}
HOENN_NAMES = {
    'MAGMA', 'AQUA', 'DEVON', 'STERN', 'STEVEN', 'WALLY', 'BIRCH', 'ROXANNE', 'BRAWLY', 'WATTSON', 'FLANNERY',
    'NORMAN', 'WINONA', 'TATE', 'LIZA', 'JUAN', 'WALLACE', 'SIDNEY', 'PHOEBE', 'GLACIA', 'DRAKE', 'MAXIE',
    'ARCHIE', 'BRENDAN', 'MAY', 'HOENN', 'CHAMPION', 'LEAGUE', 'TEAM', 'WINSTRATE', 'GABBY', 'BRINEY', 'SHELLY',
    'RYDEL', 'PRESIDENT', 'JUDGE', 'CHAIRMAN',
}
# Phrases whose single words are too common to flag alone.
PHRASES = ['GAME CORNER', 'POKéMON TOWER', 'TRAINER TOWER', 'BERRY FOREST', 'DEPT. STORE', 'SEAGALLOP',
           'SELPHY', 'CYCLING ROAD', 'POKéMON LEAGUE', 'POKé FLUTE', 'SEVII', 'ISLANDS', 'THE CAPE',
           'POKéMON JOURNAL', 'SECRET BASE', 'CONTEST HALL', 'BATTLE FRONTIER', 'BATTLE TENT']

# Species and the map of its cry NPC, to the text label (after `_Text_`) of the NPC within 3 tiles who is its owner.
# Reviewed with the neighbours of every cry NPC; unlisted cry NPCs have an unrelated or story-bound neighbour.
OWNERS = {
    ('SPECIES_POLIWRATH', 'CeladonCity'): 'MyTrustedPalPoliwrath',
    ('SPECIES_WIGGLYTUFF', 'SSAnne_1F_Room3'): 'AlwaysTravelWithWigglytuff',
    ('SPECIES_MACHOKE', 'SSAnne_B1F_Room5'): 'MachokeHasStrengthToMoveRocks',
    ('SPECIES_MACHOP', 'VermilionCity'): 'BuildingOnThisLand',
    ('SPECIES_PSYDUCK', 'LavenderTown_VolunteerPokemonHouse'): 'MonsNiceToHug',
    ('SPECIES_SPEAROW', 'ViridianCity_House'): 'NicknamingIsFun',
    ('SPECIES_PIKACHU', 'VermilionCity_PokemonFanClub'): 'AdmirePikachusTail',
    ('SPECIES_SEEL', 'VermilionCity_PokemonFanClub'): 'AdoreMySeel',
    ('SPECIES_ZIGZAGOON', 'Route109'): 'ZigzagoonPicksUpLitter',
    ('SPECIES_AZURILL', 'FallarborTown'): 'MyPreciousAzurill',
    ('SPECIES_AZUMARILL', 'LilycoveCity_DepartmentStore_1F'): 'BuyingSomethingForAzumarill',
    ('SPECIES_KECLEON', 'LilycoveCity_House1'): 'PokemonPartnersNotTools',
    ('SPECIES_WINGULL', 'FortreeCity_House4'): 'GoBirdPokemon',
    ('SPECIES_SKITTY', 'FallarborTown_Mart'): 'DecidingSkittyEvolve',
    ('SPECIES_SKITTY', 'BattleFrontier_PokemonCenter_1F'): 'GoingThroughEveryChallenge',
    ('SPECIES_PIKACHU', 'RustboroCity_House3'): 'IGivePerfectlySuitedNicknames',
}


def _drop(reason, *labels):
    return {label: reason for label in labels}


# Hand-reviewed drops: the text label after `_Text_`, to the reason.
DROP_LABELS = {
    **_drop('Rocket grunt', 'DontGetDefiantOrIllHurtYou', 'CriminalLifeMakesMeFeelAlive', 'GetLostOrIllPunchYou',
            'WhatDoYouWantGetLost'),
    **_drop('Game Corner', 'BlewItAllAtSlots', 'ShippedMonsAsSlotPrizes', 'SlotsReelInTheDough'),
    **_drop('Three Island bikers', 'IslandBelongsToUs', 'BikersWereAboutToTrashMart'),
    **_drop('a specific place or thing', 'HaveYouTriedJumpingGame', 'GymIsGreatFullOfWomen', 'ItemBallInThere',
            'BuyRareItemsHere', 'LookoutSpotUpstairs', 'OldWomanLivesOutOnCape', 'OldLadyLivesOutOnCape',
            'IslandVirtuallyUntouched', 'GazeUponVolcanoOnSunnyDays', 'EnormousVolcanoOnIsland', 'RareIceMonsInCave',
            'ImpossibleToSurfBetweenIslands', 'EventsDependingOnConnections', 'SomethingUnseeable',
            'PokemonNippedBackside', 'DontGoNearCaveInCove', 'ImArtDealer', 'SawTallTowerOnRoute131',
            'BugPokemonComeThroughWindow', 'IfPokemonInHotSprings', 'OhYouLikeHotSprings', 'AllSortsOfPeopleComeThrough',
            'RydelVeryGenerous', 'NiceIfWorldCoveredByFlowers', 'NeatHousesOnWater', 'ChillAtMyPapasSpot',
            'SandCastleTakingLongTime', 'TwoRoads', 'WalkOnTheLowRoad', 'AshCanBeFashionedIntoGlass',
            'FunWalkingThroughAsh', 'CatchRarePokemonIfIGoToSchool', 'YoureNewAroundHere', 'WonderIfLighthouseStartlesPokemon',
            'WifeWarmingEggInHotSprings', 'SixDotsOpenThreeDoors', 'PresidentsSonAlsoCollectsRareStones',
            'TrainerSchoolExcellent', 'StrollUnderwaterWithPokemon', 'StoneCavern', 'HotSpringCanInvigorate',
            'TrainersShouldRestToo', 'ManOverThereSaysWeirdThings', 'GymLeaderDuoFormidable', 'HMCutNextDoor',
            'NamingPikachuPekachu', 'Peeko'),
    **_drop('a scene with Team Aqua or the museum line', 'BossIsBrilliant', 'WhatsNewSchemeIWonder', 'DontButtIn', 'QuitPushing', 'RemindsMeOfLongLineForGames',
            'ShouldveBroughtMyGameBoy', 'WhyAreWeLiningUp', 'ShouldTakeItAll', 'HotSpringsAfterOperation'),
    **_drop('tutorial line: sTutorialLines or its carrier', 'PokemonLevelUp', 'YoullGoFurtherWithStrongPokemon',
            'RestoreHPWithPotion', 'PokemonCentersAreGreat', 'TrainersCanUsePC', 'WildPokemonInTallGrass'),
    **_drop('unclear out of context', 'YoureAwfullyHeavy', 'WhyDidSheBringBrother', 'SkyAtNightIsFantastic'),
    **_drop('a gate guard\'s remark on the way in', 'HowdYouGetInGoodEffort'),
    **_drop('asks for a trade', 'PleaseTradeWithMyHusband'),
    **_drop('the Magikarp salesman', 'BoughtWeirdFishFromShadyGuy'),
    **_drop('points at a trade NPC', 'TradingMyClefairyForPikachu', 'TradingPikachuWithKid'),
    **_drop('an object, not a person', 'ItsANewspaper'),
}


def parse_texts(lines):
    texts, cur = {}, None
    for line in lines:
        m = re.match(r'^(\w+)::?\s*$', line)
        if m:
            cur = m.group(1)
            continue
        q = re.match(r'\s*\.string\s+"(.*)"\s*$', line)
        if cur and q:
            texts[cur] = texts.get(cur, '') + q.group(1)
    return texts


def flatten(raw):
    """One C string: manual line breaks become spaces, paragraph breaks stay (the line breaker handles them)."""
    t = raw.rstrip('$').replace('\\n', ' ').replace('\\l', ' ')
    return re.sub(r' +', ' ', t).strip()


class Map:
    def __init__(self, name, mapjson, lines):
        self.name, self.objects = name, mapjson.get('object_events', [])
        self.lines = lines
        self.labels, self.texts = split_labels(lines), parse_texts(lines)


class Source:
    def __init__(self, name, maps, names, themes):
        self.name, self.maps, self.themes = name, maps, themes
        vocab = set()
        for m in maps:
            vocab.update(w.upper() for w in re.findall(r'[A-Z][a-z]+', m.name))
        self.vocab = (vocab - SKIP_VOCAB) | names


def load_kanto(root):
    maps = []
    for d in sorted(glob.glob(os.path.join(root, 'data/maps/*_Frlg'))):
        try:
            maps.append(Map(os.path.basename(d)[:-len('_Frlg')], json.load(open(d + '/map.json', encoding='utf-8')),
                            open(d + '/scripts.inc', encoding='utf-8').read().split('\n')))
        except OSError:
            continue
    return Source('Kanto', maps, KANTO_NAMES, True)


def load_hoenn(root):
    data = subprocess.run(['git', '-C', root, 'archive', VANILLA_COMMIT, 'data/maps'], capture_output=True, check=True).stdout
    files = {}
    with tarfile.open(fileobj=io.BytesIO(data)) as tar:
        for member in tar:
            parts = member.name.split('/')
            if member.isfile() and len(parts) == 4 and parts[3] in ('map.json', 'scripts.inc') and not parts[2].endswith('_Frlg'):
                files[(parts[2], parts[3])] = tar.extractfile(member).read().decode('utf-8')
    maps = [Map(n, json.loads(files[(n, 'map.json')]), files[(n, 'scripts.inc')].split('\n'))
            for n in sorted({k[0] for k in files}) if (n, 'map.json') in files and (n, 'scripts.inc') in files]
    return Source('Hoenn', maps, HOENN_NAMES, False)


def mentions_name(text, vocab):
    plain = re.sub(r"(?<=[A-Z])'[Ss]\b", '', text.replace('\\p', ' ').replace('POKéMON', ''))
    toks = set(re.findall(r"\b[A-Z][A-Z]{2,}\b", plain))
    return sorted([t for t in toks if t in vocab] + [p for p in PHRASES if p in text])


def role_of(map_name):
    if SPECIAL_MAP.match(map_name):
        return None
    for pat, role in ROLE_SUFFIXES:
        if re.search(pat, map_name):
            return role
    return 'BABBLE' if OUTDOOR_MAP.match(map_name) else None


def read_npcs(source):
    """Yields (map, text label, text, species or None) for each plain-talk NPC."""
    for m in source.maps:
        for o in m.objects:
            sc = o.get('script', '')
            if o.get('trainer_type', 'TRAINER_TYPE_NONE') != 'TRAINER_TYPE_NONE' or sc not in m.labels:
                continue
            body = body_commands(m.lines, m.labels[sc])
            if any(c.split()[0] not in TALK_OK for c in body):
                continue
            cry = [re.match(r'playmoncry\s+(\w+)', c).group(1) for c in body if c.startswith('playmoncry')]
            msgs = [re.match(r'msgbox\s+(\w+)', c).group(1) for c in body if c.startswith('msgbox')]
            if cry:  # a cry NPC may add narration after the cry; its cry text is the "SPECIES: ..." one
                msgs = [t for t in msgs if t in m.texts and CRY_TEXT.match(flatten(m.texts[t]))]
            if len(msgs) != 1 or msgs[0] not in m.texts:
                continue
            yield m.name, msgs[0], m.texts[msgs[0]], (cry[0] if cry else None)


def read_slogans(source):
    out = []
    for m in source.maps:
        if m.name in CITY_THEMES:
            for label, raw in m.texts.items():
                if re.search(r'_Text_(City|Town|Island)Sign$', label) and '\\n' in raw:
                    out.append((m.name, CITY_THEMES[m.name], flatten(raw.split('\\n', 1)[1]).rstrip('.')))
    return out


def classify(source):
    """Returns kept lines, dropped texts and the cry NPCs of a source."""
    kept, dropped, cries, seen = [], [], [], set()
    for map_name, label, raw, species in read_npcs(source):
        text, short = flatten(raw), label.split('_Text_')[-1]
        reason = None
        if short in DROP_LABELS:
            reason = DROP_LABELS[short]
        elif '{' in text:
            reason = 'placeholder'
        elif len(text) > MAX_TEXT_LEN and species is None:
            reason = 'longer than %d characters' % MAX_TEXT_LEN
        elif species is None and mentions_name(text, source.vocab):
            reason = 'names ' + ','.join(mentions_name(text, source.vocab))
        if reason:
            dropped.append((map_name, label, text, reason))
        elif species is not None:
            if '\\p' not in text:  # a multi-paragraph cry is mimicry or story
                cries.append((species, map_name, text))
        else:
            role = role_of(map_name)
            if role is None:
                dropped.append((map_name, label, text, 'map is a special location, named house or deferred role'))
            elif (role, text) not in seen:
                seen.add((role, text))
                kept.append((role, text, map_name, label))
    return kept, dropped, cries


def all_texts(source):
    return {label.split('_Text_')[-1]: flatten(raw) for m in source.maps for label, raw in m.texts.items()}


def render(kept, mons, slogans):
    out = ['// Generated by tools/misc/extract_npc_talk.py from the Kanto and Hoenn maps; do not edit (run the tool).',
           '// Included by npc_talk.c only.', '']
    out.append('static const struct KeyedLine sExtractedRoleLines[] =\n{')
    for role, text in sorted({(k[0], k[1]) for k in kept if k[0] != 'BABBLE'}):
        out.append('    {%s, %s},' % (role, cstr(text)))
    out.append('};\n')
    out.append('static const u8 *const sExtractedBabbleLines[] =\n{')
    for text in sorted({k[1] for k in kept if k[0] == 'BABBLE'}):
        out.append('    %s,' % cstr(text))
    out.append('};\n')
    out.append('static const struct KeyedLine sExtractedThemeLines[] =\n{')
    for _, theme, slogan in sorted(slogans, key=lambda s: (s[1], s[2])):
        stop = '' if slogan.endswith(('!', '?')) else '.'
        out.append('    {%s, %s},' % (theme, cstr('The motto of {HINT_CITY} is: ' + slogan + stop)))
    out.append('};\n')
    out.append('static const struct NpcMonTalk sExtractedMonTalk[] =\n{')
    for (species, cry), owner in sorted(mons.items()):
        out.append('    {%s, %s, %s},' % (species, cstr(owner) if owner else 'NULL', cstr(cry)))
    out.append('};')
    return '\n'.join(out) + '\n'


def cstr(text):
    return 'COMPOUND_STRING("%s")' % text.replace('\\p', '\x00').replace('\\', '\\\\').replace('"', '\\"').replace('\x00', '\\p')


def build(root):
    """Returns (kept, dropped, mons, slogans) over both sources; mons maps (species, cry text) to its owner line or None."""
    kept, dropped, mons, slogans = [], [], {}, []
    seen_lines = set()
    for source in (load_kanto(root), load_hoenn(root)):
        k, d, cries = classify(source)
        texts = all_texts(source)
        for key, suffix in OWNERS.items():
            assert suffix in texts or key[1] not in {m.name for m in source.maps}, \
                'OWNERS names no text %s; did you mean a label after _Text_?' % suffix
        for species, map_name, cry in cries:
            suffix = OWNERS.get((species, map_name))
            owner = texts[suffix] if suffix else None
            if (species, cry) not in mons or (owner and not mons[(species, cry)]):
                mons[(species, cry)] = owner
        used = {texts[s] for (sp, mp), s in OWNERS.items() if s in texts}
        for role, text, map_name, label in k:
            if text not in used and (role, text) not in seen_lines:
                seen_lines.add((role, text))
                kept.append((role, text, map_name, label))
        dropped += d
        if source.themes:
            slogans += read_slogans(source)
    return kept, dropped, mons, slogans


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--check', action='store_true', help='fail when the committed file is stale')
    ap.add_argument('--report', action='store_true', help='print kept and dropped texts, change nothing')
    args = ap.parse_args()
    root = repo_root()
    kept, dropped, mons, slogans = build(root)
    text = render(kept, mons, slogans)
    if args.report:
        for role, t, m, label in sorted(kept):
            print('KEEP %-18s %s %s' % (role[9:], label, t))
        for m, label, t, why in dropped:
            print('DROP %-40s %-40s %s | %s' % (why[:40], m, label, t))
        for (species, cry), owner in sorted(mons.items()):
            print('MON %-20s %-40s | %s' % (species, cry[:40], owner or ''))
        print(len(kept), 'kept,', len(dropped), 'dropped,', len(mons), 'mon entries,', sum(1 for o in mons.values() if o), 'owners')
        return 0
    path = os.path.join(root, OUT)
    if args.check:
        if not os.path.exists(path) or open(path, encoding='utf-8', newline='').read() != text:
            print('%s is stale; did you mean to run tools/misc/extract_npc_talk.py?' % OUT)
            return 1
        return 0
    with open(path, 'w', encoding='utf-8', newline='\n') as f:
        f.write(text)
    return 0


if __name__ == '__main__':
    sys.exit(main())
