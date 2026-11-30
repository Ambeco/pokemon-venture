#!/usr/bin/env python3
"""Guard: every county city's Pokemon Center 1F has an always-present news NPC (design_city_npcs.md).

An NPC counts when its object event has no hide flag and its script is NEWS_SCRIPT, or a label of its own map
whose first command is `goto NEWS_SCRIPT`. The newspaper prop shares that script but is no NPC.
CITIES_WITHOUT_CENTER need none. `--self-test` runs the checker's own tests.
"""
import glob
import json
import os
import sys

from map_scripts import body_commands, city_mapsecs, repo_root, split_labels

NEWS_SCRIPT = 'Common_EventScript_PokemonCenterNews'
NEWSPAPER_GFX = 'OBJ_EVENT_GFX_NEWSPAPER'
CITIES_WITHOUT_CENTER = {'MAPSEC_LITTLEROOT_TOWN'}


def has_news_npc(object_events, script_lines):
    labels = split_labels(script_lines)
    for obj in object_events:
        script = obj.get('script')
        if obj.get('flag', '0') not in ('0', 0) or obj.get('graphics_id') == NEWSPAPER_GFX:
            continue
        if script == NEWS_SCRIPT:
            return True
        if script in labels:
            cmds = body_commands(script_lines, labels[script])
            if cmds and cmds[0].split() == ['goto', NEWS_SCRIPT]:
                return True
    return False


def find_problems(city_secs, centers):
    """`centers` maps a city's MAPSEC to (center map name, object events, scripts.inc lines)."""
    problems = []
    for sec in sorted(city_secs - CITIES_WITHOUT_CENTER):
        if sec not in centers:
            problems.append(f'{sec}: no `*_PokemonCenter_1F` map has this region_map_section; did you mean to add it to CITIES_WITHOUT_CENTER, or was the center map renamed?')
            continue
        name, object_events, script_lines = centers[sec]
        if not has_news_npc(object_events, script_lines):
            problems.append(f'{name}: no always-present news NPC; did you mean to give an object event with flag "0" a script starting `goto {NEWS_SCRIPT}`?')
    return problems


def read_centers(root):
    centers = {}
    for path in sorted(glob.glob(os.path.join(root, 'data/maps/*_PokemonCenter_1F/map.json'))):
        directory = os.path.dirname(path)
        with open(path, encoding='utf-8') as f:
            data = json.load(f)
        with open(os.path.join(directory, 'scripts.inc'), encoding='utf-8') as f:
            lines = f.read().split('\n')
        centers[data.get('region_map_section')] = (os.path.basename(directory), data.get('object_events', []), lines)
    return centers


def self_test():
    scripts = ['Girl::', f'\tgoto {NEWS_SCRIPT}', '\tend', 'Man::', f'\t@ goto {NEWS_SCRIPT}', '\tend']
    girl = {'script': 'Girl', 'flag': '0'}
    assert has_news_npc([girl], scripts)
    assert has_news_npc([{'script': NEWS_SCRIPT, 'flag': '0'}], [])
    assert not has_news_npc([{'script': 'Man', 'flag': '0'}], scripts), 'a commented-out goto binds nothing'
    assert not has_news_npc([], scripts), 'a label no object uses binds nothing'
    assert not has_news_npc([{'script': 'Girl', 'flag': 'FLAG_HIDE_GIRL'}], scripts), 'a hideable NPC does not count'
    paper = {'script': 'Girl', 'flag': '0', 'graphics_id': NEWSPAPER_GFX}
    assert not has_news_npc([paper], scripts), 'a newspaper without its reader does not count'
    secs = {'MAPSEC_A', 'MAPSEC_LITTLEROOT_TOWN'}
    assert find_problems(secs, {'MAPSEC_A': ('A_PokemonCenter_1F', [girl], scripts)}) == []
    missing = find_problems(secs, {})
    assert len(missing) == 1 and 'MAPSEC_A' in missing[0], missing
    unbound = find_problems(secs, {'MAPSEC_A': ('A_PokemonCenter_1F', [], scripts)})
    assert len(unbound) == 1 and 'A_PokemonCenter_1F' in unbound[0], unbound
    print('check_pokemon_center_news: self-test passed')


def main():
    if '--self-test' in sys.argv:
        self_test()
        return 0
    root = repo_root()
    city_secs = city_mapsecs(root)
    if not city_secs:
        print('check_pokemon_center_news: no city found in src/data/region/emerald_tiles.h; did its row format change (see city_mapsecs)?', file=sys.stderr)
        return 1
    problems = find_problems(city_secs, read_centers(root))
    for problem in problems:
        print(problem, file=sys.stderr)
    return 1 if problems else 0


if __name__ == '__main__':
    sys.exit(main())
