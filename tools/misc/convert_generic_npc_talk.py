#!/usr/bin/env python3
"""Converts plain-talk NPC scripts in city maps to `generic_npc_talk role` (design_city_npcs.md, "NPC dialogue").

Default mode prints a report (converted, skipped with the reason, and the arc-hint coverage per city) and
changes nothing; --apply rewrites data/maps/*/scripts.inc; --check exits 1 when a city has no NPC for some
residue of NPC_TALK_PERIOD (the static form of "every city hints every arc state"). Only maps whose
region_map_section is a county's city are touched, and only NPCs whose script is one of the two whitelisted
shapes (lock/faceplayer/msgbox/release/end, or a bare MSGBOX_NPC) and whose label is referenced only by its
object event. Anything else, such as flag checks, movement, items and battles, keeps its script.
"""
import argparse
import glob
import json
import os
import re
import sys

NPC_TALK_PERIOD = 4
ROLE_BITS = {
    'pokemon_center': 1 << 0, 'mart': 1 << 1, 'gym': 1 << 2, 'league': 1 << 3, 'herb_shop': 1 << 8,
    'hall': 1 << 10, 'fan_club': 1 << 11, 'school': 1 << 12, 'service': 1 << 13, 'house': 1 << 14,
    'contest_hall': 1 << 15, 'motel': 1 << 7, 'outdoors': 0,
}
# Map-name suffix (after the city prefix) to role name. Anything unlisted is skipped and reported.
SUFFIX_ROLES = [
    (r'PokemonCenter_[12]F', 'pokemon_center'), (r'Mart', 'mart'), (r'Gym(_1F|_B1F)?', 'gym'),
    (r'House\d*', 'house'), (r'Flat\d_\dF', 'house'), (r'Hall', 'hall'), (r'HerbShop', 'herb_shop'),
    (r'PokemonSchool', 'school'), (r'Pokemon(Trainer)?FanClub', 'fan_club'),
    (r'CoveLilyMotel_[12]F', 'motel'), (r'Contest(Hall|Lobby)', 'contest_hall'),
    (r'(MoveRelearners|MoveDeleters|NameRaters|FriendshipRaters)House', 'service'),
]
SHAPES = [
    ['lock', 'faceplayer', 'msgbox', 'release', 'end'],
    ['msgbox', 'end'],
]


def repo_root():
    return os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))


def city_mapsecs(root):
    text = open(os.path.join(root, 'src/data/region/emerald_tiles.h'), encoding='utf-8').read()
    secs = set(re.findall(r'\]\s*=\s*\{(?:NO_TILE|T\([^)]*\)),\s*(MAPSEC_\w+)\s*,', text))
    secs.discard('MAPSEC_NONE')
    return secs


def role_of(map_name, city_name):
    if map_name == city_name:
        return 'outdoors'
    suffix = map_name[len(city_name) + 1:] if map_name.startswith(city_name + '_') else None
    for pattern, role in SUFFIX_ROLES:
        if suffix is not None and re.fullmatch(pattern, suffix):
            return role
        if suffix is None and re.fullmatch(pattern, map_name):
            return role
    return None


def split_labels(lines):
    """Returns {label: (first_line, last_line_exclusive)} for the `Name::` definitions in a script file."""
    starts = [(i, m.group(1)) for i, l in enumerate(lines) if (m := re.match(r'^(\w+)::?\s*$', l))]
    out = {}
    for n, (i, name) in enumerate(starts):
        out[name] = (i, starts[n + 1][0] if n + 1 < len(starts) else len(lines))
    return out


def body_commands(lines, span):
    cmds = []
    for l in lines[span[0] + 1:span[1]]:
        s = l.split('@')[0].strip()
        if s:
            cmds.append(s)
    return cmds


def matches_shape(cmds):
    names = [c.split()[0] for c in cmds]
    if names not in SHAPES:
        return False
    msg = [c for c in cmds if c.startswith('msgbox')][0]
    return msg.endswith('MSGBOX_DEFAULT') if len(names) == 5 else msg.endswith('MSGBOX_NPC')


def reference_counts(root):
    blob = ''
    for pattern in ('data/maps/*/scripts.inc', 'data/maps/*/map.json', 'data/scripts/*.inc', 'data/*.inc', 'data/*.s'):
        for p in glob.glob(os.path.join(root, pattern)):
            if '_Frlg' in p:
                continue
            blob += open(p, encoding='utf-8', errors='replace').read() + '\n'
    return blob


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--apply', action='store_true')
    ap.add_argument('--check', action='store_true')
    ap.add_argument('--maps', nargs='*', help='only these map directories (default: every city map)')
    args = ap.parse_args()
    root = repo_root()
    secs = city_mapsecs(root)
    blob = reference_counts(root)
    cities = {}
    converted, skipped, unknown_maps = [], [], []
    for mp in sorted(glob.glob(os.path.join(root, 'data/maps/*/map.json'))):
        map_name = os.path.basename(os.path.dirname(mp))
        if '_Frlg' in map_name:
            continue
        data = json.load(open(mp, encoding='utf-8'))
        sec = data.get('region_map_section')
        if sec not in secs:
            continue
        city = map_name.split('_')[0]
        cov = cities.setdefault(city, {'residues': set(), 'count': 0})
        if args.maps and map_name not in args.maps:
            continue
        role = role_of(map_name, city)
        if role is None:
            unknown_maps.append(map_name)
            continue
        sp = os.path.join(os.path.dirname(mp), 'scripts.inc')
        if not os.path.exists(sp):
            continue
        lines = open(sp, encoding='utf-8').read().split('\n')
        labels = split_labels(lines)
        edits = []
        for idx, obj in enumerate(data.get('object_events', [])):
            label = obj.get('script')
            where = f'{map_name}:{idx + 1}:{label}'
            if obj.get('trainer_type', 'TRAINER_TYPE_NONE') != 'TRAINER_TYPE_NONE':
                continue
            if label not in labels:
                skipped.append((where, 'script label is not in this map'))
                continue
            cmds = body_commands(lines, labels[label])
            if cmds and cmds[0].startswith('generic_npc_talk'):
                if obj.get('flag', '0') in ('0', 0):
                    cov['residues'].add((idx + 1) % NPC_TALK_PERIOD)
                    cov['count'] += 1
                continue
            if not matches_shape(cmds):
                skipped.append((where, 'not a plain-talk shape'))
                continue
            if len(re.findall(r'\b' + re.escape(label) + r'\b', blob)) != 2:
                skipped.append((where, 'label referenced elsewhere'))
                continue
            edits.append((label, idx + 1, obj))
            if obj.get('flag', '0') in ('0', 0):
                cov['residues'].add((idx + 1) % NPC_TALK_PERIOD)
                cov['count'] += 1
            converted.append((where, role))
        if args.apply and edits:
            for label, _, _ in sorted(edits, key=lambda e: -labels[e[0]][0]):
                a, b = labels[label]
                lines[a + 1:b] = [f'\tgeneric_npc_talk {ROLE_BITS[role]} @ {role}', '']
                labels = split_labels(lines)
            open(sp, 'w', encoding='utf-8', newline='\n').write('\n'.join(lines))
    print(f'converted {len(converted)}, skipped {len(skipped)}')
    for where, why in skipped:
        print(f'  skip {where}: {why}')
    for m in unknown_maps:
        print(f'  unknown map role (add its suffix to SUFFIX_ROLES, or leave it): {m}')
    bad = 0
    for city, cov in sorted(cities.items()):
        missing = sorted(set(range(NPC_TALK_PERIOD)) - cov['residues'])
        print(f'{city}: {cov["count"]} always-present converted NPCs, missing local-id residues mod {NPC_TALK_PERIOD}: {missing}')
        bad += bool(missing)
    if args.check and bad:
        sys.exit(1)


if __name__ == '__main__':
    main()
