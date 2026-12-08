#!/usr/bin/env python3
"""Extracts Kanto's generic NPC texts into src/data/npc_talk_kanto.h (Kanto.md, "What the ROM can carry").

Only plain-talk NPCs are read: a trainer-less object whose script is talk, turns, cries and movement around one
`msgbox` (no flag, var or item logic, so no story stage). Each text is then sorted by its map:
  - role lines: a house, shop, Pokémon Center, school, fan club, hotel, spa, bike shop or day care;
  - babble: an outdoor or gatehouse NPC whose text names no Kanto place or character;
  - mon talk: "SPECIES: cry" NPCs (species from their `playmoncry`), with the owner's line where one text names
    exactly that species;
  - theme lines: the city and island sign slogans.
Special locations (S.S. Anne, Safari Zone, towers, Silph, ...), named houses and texts with Kanto names or
placeholders are dropped; DROP_LABELS holds the hand-reviewed rest. Output is deterministic; --check fails when
the committed file is stale, --report lists every kept and dropped text.
"""
import argparse
import glob
import json
import os
import re
import sys

from map_scripts import body_commands, repo_root, split_labels

OUT = 'src/data/npc_talk_kanto.h'
MAX_TEXT_LEN = 150
TALK_OK = {'lock', 'lockall', 'faceplayer', 'msgbox', 'release', 'releaseall', 'end', 'closemessage',
           'applymovement', 'waitmovement', 'textcolor', 'waitse', 'playmoncry', 'waitmoncry', 'delay'}

# Role by map-name suffix (after the Frlg suffix is cut); first match wins. None drops the map.
ROLE_SUFFIXES = [
    (r'_PokemonCenter_[12]F$', 'BUILDING_POKEMON_CENTER'), (r'_Mart$', 'BUILDING_MART'),
    (r'_School$', 'BUILDING_SCHOOL'), (r'_PokemonFanClub$', 'BUILDING_FAN_CLUB'),
    (r'_Hotel$', 'BUILDING_MOTEL'), (r'_EmberSpa$', 'BUILDING_HOT_SPRINGS'),
    (r'_(BikeShop|DayCare)$', 'BUILDING_SERVICE'), (r'_House\d*$', 'BUILDING_HOUSE'),
]
OUTDOOR_MAP = re.compile(r'^([A-Za-z]+(City|Town|Island)|Route\d+)$|^Route\d+_\w+Entrance_[12]F$')
ISLAND_OR_CITY = re.compile(r'^[A-Za-z]+(City|Town|Island)$')

# City or island to its theme. A slogan gets its own Kanto theme unless it means the same as an existing one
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
}
NAMES = {
    'BROCK', 'MISTY', 'SURGE', 'ERIKA', 'KOGA', 'SABRINA', 'BLAINE', 'GIOVANNI', 'OAK', 'BILL', 'FUJI', 'LORELEI',
    'BRUNO', 'AGATHA', 'LANCE', 'SILPH', 'ROCKET', 'KANTO', 'SEVII', 'LEAGUE', 'ELITE', 'CHAMPION', 'SAFARI',
    'WARDEN', 'TAMORI', 'KINDLE', 'EMBER', 'ERIK', 'SARA', 'COPYCAT', 'CAPTAIN', 'JOURNAL', 'CYCLING', 'BOSS',
}
# Species to the text label (after `_Text_`) of the NPC within 3 tiles of its cry NPC who is its owner.
# Reviewed with the neighbours of every cry NPC; unlisted species have an unrelated or story-bound neighbour.
OWNERS = {
    'SPECIES_POLIWRATH': 'MyTrustedPalPoliwrath', 'SPECIES_WIGGLYTUFF': 'AlwaysTravelWithWigglytuff',
    'SPECIES_MACHOKE': 'MachokeHasStrengthToMoveRocks', 'SPECIES_MACHOP': 'BuildingOnThisLand',
    'SPECIES_PSYDUCK': 'MonsNiceToHug', 'SPECIES_SPEAROW': 'NicknamingIsFun',
    'SPECIES_PIKACHU': 'AdmirePikachusTail', 'SPECIES_SEEL': 'AdoreMySeel',
}
# Hand-reviewed drops: the text label after `_Text_`, to the reason.
DROP_LABELS = {
    'HaveYouTriedJumpingGame': 'Two Island minigame', 'DontGetDefiantOrIllHurtYou': 'Rocket grunt',
    'CriminalLifeMakesMeFeelAlive': 'Rocket grunt', 'GetLostOrIllPunchYou': 'Rocket grunt',
    'WhatDoYouWantGetLost': 'Rocket grunt', 'GymIsGreatFullOfWomen': 'names the Celadon gym',
    'HowdYouGetInGoodEffort': 'a gate guard\'s remark on the way in', 'IslandBelongsToUs': 'Three Island bikers',
    'BlewItAllAtSlots': 'Game Corner', 'ItemBallInThere': 'names a specific item ball',
    'BuyRareItemsHere': 'a specific shop', 'LookoutSpotUpstairs': 'needs an upstairs',
    'OldWomanLivesOutOnCape': 'a specific cape', 'IslandVirtuallyUntouched': 'a specific island',
    'ShippedMonsAsSlotPrizes': 'Game Corner', 'SlotsReelInTheDough': 'Game Corner',
    'PleaseTradeWithMyHusband': 'asks for a trade', 'GazeUponVolcanoOnSunnyDays': 'a specific volcano',
    'YoureAwfullyHeavy': 'unclear out of context', 'BoughtWeirdFishFromShadyGuy': 'the Magikarp salesman',
    'BikersWereAboutToTrashMart': 'Three Island bikers', 'TradingMyClefairyForPikachu': 'points at a trade NPC',
    'ItsANewspaper': 'an object, not a person', 'ImpossibleToSurfBetweenIslands': 'Sevii islands',
    'OldLadyLivesOutOnCape': 'a specific cape', 'EventsDependingOnConnections': 'Sevii islands',
    'EnormousVolcanoOnIsland': 'a specific volcano', 'RareIceMonsInCave': 'a specific cave',
}


CRY_TEXT = re.compile(r'^[A-Z♀♂\' .-]+: (.+)$')


def parse_texts(lines):
    texts, cur = {}, None
    for l in lines:
        m = re.match(r'^(\w+)::?\s*$', l)
        if m:
            cur = m.group(1)
            continue
        q = re.match(r'\s*\.string\s+"(.*)"\s*$', l)
        if cur and q:
            texts[cur] = texts.get(cur, '') + q.group(1)
    return texts


def flatten(raw):
    """One C string: manual line breaks become spaces, paragraph breaks stay (the line breaker handles them)."""
    t = raw.rstrip('$').replace('\\n', ' ').replace('\\l', ' ')
    return re.sub(r' +', ' ', t).strip()


def place_vocab(root):
    vocab = set()
    for d in glob.glob(os.path.join(root, 'data/maps/*_Frlg')):
        vocab.update(w.upper() for w in re.findall(r'[A-Z][a-z]+', os.path.basename(d)[:-5]))
    return (vocab - SKIP_VOCAB) | NAMES


# Multi-word Kanto places and things whose single words are too common to flag alone.
PHRASES = ['GAME CORNER', 'POKéMON TOWER', 'TRAINER TOWER', 'BERRY FOREST', 'DEPT. STORE', 'SEAGALLOP',
           'SELPHY', 'CYCLING ROAD', 'POKéMON LEAGUE', 'POKé FLUTE', 'SEVII', 'ISLANDS', 'THE CAPE', 'POKéMON JOURNAL']


def mentions_name(text, vocab):
    plain = re.sub(r"(?<=[A-Z])'[Ss]\b", '', text.replace('\\p', ' ').replace('POKéMON', ''))
    toks = set(re.findall(r"\b[A-Z][A-Z]{2,}\b", plain))
    return sorted([t for t in toks if t in vocab] + [p for p in PHRASES if p in text])


def role_of(map_name):
    for pat, role in ROLE_SUFFIXES:
        if re.search(pat, map_name):
            return role
    if OUTDOOR_MAP.match(map_name):
        return 'BABBLE'
    return None


def species_word(species):
    return species[len('SPECIES_'):].replace('_', ' ')


def read_npcs(root):
    """Yields (map, text label, text, species or None) for each plain-talk NPC."""
    for d in sorted(glob.glob(os.path.join(root, 'data/maps/*_Frlg'))):
        name = os.path.basename(d)[:-5]
        try:
            mj = json.load(open(d + '/map.json', encoding='utf-8'))
            lines = open(d + '/scripts.inc', encoding='utf-8').read().split('\n')
        except OSError:
            continue
        labels, texts = split_labels(lines), parse_texts(lines)
        for o in mj.get('object_events', []):
            sc = o.get('script', '')
            if o.get('trainer_type', 'TRAINER_TYPE_NONE') != 'TRAINER_TYPE_NONE' or sc not in labels:
                continue
            body = body_commands(lines, labels[sc])
            if any(c.split()[0] not in TALK_OK for c in body):
                continue
            cry = [re.match(r'playmoncry\s+(\w+)', c).group(1) for c in body if c.startswith('playmoncry')]
            msgs = [re.match(r'msgbox\s+(\w+)', c).group(1) for c in body if c.startswith('msgbox')]
            if cry:  # a cry NPC may add narration after the cry; its cry text is the "SPECIES: ..." one
                msgs = [m for m in msgs if m in texts and CRY_TEXT.match(flatten(texts[m]))]
            if len(msgs) != 1 or msgs[0] not in texts:
                continue
            label = msgs[0]
            yield name, label, texts[label], (cry[0] if cry else None)


def read_slogans(root):
    out = []
    for d in sorted(glob.glob(os.path.join(root, 'data/maps/*_Frlg'))):
        name = os.path.basename(d)[:-5]
        if name not in CITY_THEMES:
            continue
        lines = open(d + '/scripts.inc', encoding='utf-8').read().split('\n')
        for label, raw in parse_texts(lines).items():
            if re.search(r'_Text_(City|Town|Island)Sign$', label) and '\\n' in raw:
                out.append((name, CITY_THEMES[name], flatten(raw.split('\\n', 1)[1]).rstrip('.')))
    return out


def classify(root):
    vocab = place_vocab(root)
    kept, dropped, mons, cry_maps = [], [], {}, {}
    clean = []  # every text that passes the text filters, whatever its map's role
    seen = set()
    for map_name, label, raw, species in read_npcs(root):
        text = flatten(raw)
        if species is not None:
            if CRY_TEXT.match(text) and '\\p' not in text and species not in mons:  # one paragraph: the others are mimicry or story
                mons[species], cry_maps[species] = text, map_name
            continue
        short = label.split('_Text_')[-1]
        reason = None
        if short in DROP_LABELS:
            reason = DROP_LABELS[short]
        elif '{' in text:
            reason = 'placeholder'
        elif len(text) > MAX_TEXT_LEN:
            reason = 'longer than %d characters' % MAX_TEXT_LEN
        elif mentions_name(text, vocab):
            reason = 'names ' + ','.join(mentions_name(text, vocab))
        if reason:
            dropped.append((map_name, label, text, reason))
            continue
        clean.append((map_name, label, text))
        role = role_of(map_name)
        if role is None:
            dropped.append((map_name, label, text, 'map is a special location, named house or deferred role'))
        elif (role, text) not in seen:
            seen.add((role, text))
            kept.append((role, text, map_name, label))
    return kept, dropped, mons, cry_maps, clean


def all_texts(root):
    out = {}
    for d in sorted(glob.glob(os.path.join(root, 'data/maps/*_Frlg'))):
        try:
            lines = open(d + '/scripts.inc', encoding='utf-8').read().split('\n')
        except OSError:
            continue
        for label, raw in parse_texts(lines).items():
            out[label.split('_Text_')[-1]] = flatten(raw)
    return out


def pair_owners(kept, mons, root):
    """The owner line of each species in OWNERS (hand-picked from the NPCs within 3 tiles of its cry NPC), which leaves the pools."""
    texts = all_texts(root)
    owners = {}
    for species, suffix in OWNERS.items():
        assert suffix in texts, 'OWNERS names no text %s; did you mean a label after _Text_?' % suffix
        if species in mons:
            owners[species] = texts[suffix]
    used = set(owners.values())
    return owners, [k for k in kept if k[1] not in used]


def cstr(text):
    return 'COMPOUND_STRING("%s")' % text.replace('\\p', '\x00').replace('\\', '\\\\').replace('"', '\\"').replace('\x00', '\\p')


def render(kept, mons, owners, slogans):
    out = ['// Generated by tools/misc/extract_kanto_talk.py from data/maps/*_Frlg; do not edit (run the tool).',
           '// Included by npc_talk.c only.', '']
    out.append('static const struct KantoRoleLine sKantoRoleLines[] =\n{')
    for role, text, _, _ in sorted((k for k in kept if k[0] != 'BABBLE'), key=lambda k: (k[0], k[1])):
        out.append('    {%s, %s},' % (role, cstr(text)))
    out.append('};\n')
    out.append('static const u8 *const sKantoBabbleLines[] =\n{')
    for _, text, _, _ in sorted((k for k in kept if k[0] == 'BABBLE'), key=lambda k: k[1]):
        out.append('    %s,' % cstr(text))
    out.append('};\n')
    out.append('static const struct KantoThemeLine sKantoThemeLines[] =\n{')
    for _, theme, slogan in sorted(slogans, key=lambda s: (s[1], s[2])):
        out.append('    {%s, %s},' % (theme, cstr('The motto of {HINT_CITY} is: ' + slogan + '.')))
    out.append('};\n')
    out.append('static const struct NpcMonTalk sKantoMonTalk[] =\n{')
    for species in sorted(mons):
        owner = cstr(owners[species]) if species in owners else 'NULL'
        out.append('    {%s, %s, %s},' % (species, owner, cstr(mons[species])))
    out.append('};')
    return '\n'.join(out) + '\n'


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--check', action='store_true', help='fail when the committed file is stale')
    ap.add_argument('--report', action='store_true', help='print kept and dropped texts, change nothing')
    args = ap.parse_args()
    root = repo_root()
    kept, dropped, mons, cry_maps, clean = classify(root)
    owners, kept = pair_owners(kept, mons, root)
    text = render(kept, mons, owners, read_slogans(root))
    if args.report:
        for role, t, m, label in sorted(kept):
            print('KEEP %-24s %s %s' % (role[9:], label, t))
        for m, label, t, why in dropped:
            print('DROP %-40s %-40s %s | %s' % (why[:40], m, label, t))
        for s, o in owners.items():
            print('OWNER', s, o)
        print(len(kept), 'kept,', len(dropped), 'dropped,', len(mons), 'species,', len(owners), 'owners')
        return 0
    path = os.path.join(root, OUT)
    if args.check:
        if not os.path.exists(path) or open(path, encoding='utf-8', newline='').read() != text:
            print('%s is stale; did you mean to run tools/misc/extract_kanto_talk.py?' % OUT)
            return 1
        return 0
    with open(path, 'w', encoding='utf-8', newline='\n') as f:
        f.write(text)
    return 0


if __name__ == '__main__':
    sys.exit(main())
