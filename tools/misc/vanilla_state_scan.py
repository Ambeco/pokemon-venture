#!/usr/bin/env python3
"""Lists every vanilla Emerald script block that reads or writes a Var or Flag, and the texts it can show.

Run it on a checkout of the untouched scripts (a worktree from before the chapter ports, or upstream
`master`), not on the ported tree: ported scripts read chapter stages instead of the vanilla state.

    python3 tools/misc/vanilla_state_scan.py --root ~/decomps/pv-vanilla --out /tmp/vanilla_state

Writes three files to --out:
  state_index.md  one entry per Var/Flag: which blocks write it and which read it (shows serial vs parallel quests)
  hints.md        per entry script: each text it can show and the state guards on the path to it
  blocks.md       verbatim copy of every block that touches state, grouped by map
Noise (VAR_RESULT, VAR_0x80xx, VAR_TEMP_*, object-gfx vars, item-ball flags, ...) is hidden unless --all.
"""
import argparse
import json
import re
import sys
from collections import defaultdict
from pathlib import Path

SYMBOL = re.compile(r'\b(VAR_\w+|FLAG_\w+)\b')
LABEL = re.compile(r'^([A-Za-z_]\w*)(::?)\s*(?:@.*)?$')
IDENT = re.compile(r'^[A-Za-z_]\w*$')
INSTR = re.compile(r'^\s+([a-z_0-9]+)\b\s*(.*)$')

NOISE = re.compile(
    r'^(VAR_RESULT|VAR_0x[0-9A-Fa-f]+|VAR_TEMP_\w+|VAR_FACING|VAR_LAST_TALKED|VAR_OBJ_GFX_ID_\w+|'
    r'FLAG_ITEM_\w+|FLAG_HIDDEN_ITEM_\w+|FLAG_TEMP_\w+|FLAG_SYS_\w+|FLAG_WORLD_MAP_\w+|FLAG_VISITED_\w+|FLAG_LANDMARK_\w+|'
    r'FLAG_TRAINER_\w+)$')

WRITES_FIRST = {'setvar', 'addvar', 'subvar', 'copyvar', 'setorcopyvar', 'specialvar', 'setflag', 'clearflag'}
COND_JUMP = re.compile(r'^(goto|call|vgoto|vcall)_if_\w+$')
STOP = {'end', 'return'}


def strip_comment(line):
    if '.string' in line:
        return line
    return line.split('@', 1)[0]


class Block:
    def __init__(self, name, glob, file, line):
        self.name, self.glob, self.file, self.line = name, glob, file, line
        self.lines = []  # raw lines, for verbatim copy


def parse_file(path):
    blocks, cur = [], None
    for n, raw in enumerate(path.read_text(encoding='utf-8', errors='replace').splitlines(), 1):
        m = LABEL.match(raw)
        if m:
            cur = Block(m.group(1), m.group(2) == '::', path, n)
            blocks.append(cur)
        elif cur is not None:
            cur.lines.append(raw)
    return blocks


def text_of(block):
    out = []
    for raw in block.lines:
        m = re.match(r'^\s+\.string\s+"(.*)"\s*$', raw)
        if m:
            out.append(m.group(1))
    s = ''.join(out)
    s = re.sub(r'\\[nlp]', ' ', s)
    return re.sub(r'\s+', ' ', s.rstrip('$')).strip()


def split_args(rest):
    return [a.strip() for a in rest.split(',')] if rest.strip() else []


def state_ops(block):
    """Returns [(symbol, 'R'|'W')] for the block, in order."""
    ops = []
    for raw in block.lines:
        m = INSTR.match(strip_comment(raw))
        if not m:
            continue
        cmd, args = m.group(1), split_args(m.group(2))
        for i, a in enumerate(args):
            for s in SYMBOL.findall(a):
                if cmd in WRITES_FIRST and i == 0:
                    ops.append((s, 'W'))
                    if cmd in ('addvar', 'subvar'):
                        ops.append((s, 'R'))
                else:
                    ops.append((s, 'R'))
    return ops


def scan_flow(block, texts):
    """Yields ('text', label, guards) and ('jump', label, guards) for the block's reachable instructions."""
    guards, switch_var = [], None
    for raw in block.lines:
        m = INSTR.match(strip_comment(raw))
        if not m:
            continue
        cmd, args = m.group(1), split_args(m.group(2))
        if cmd == 'switch' and args:
            switch_var = args[0]
        elif cmd == 'case' and len(args) == 2 and IDENT.match(args[1]):
            yield 'jump', args[1], guards + ['%s == %s' % (switch_var, args[0])]
        elif cmd in ('msgbox', 'message') and args and IDENT.match(args[0]) and args[0] in texts:
            yield 'text', args[0], list(guards)
        elif cmd == 'map_script_2' and len(args) == 3:
            yield 'jump', args[2], guards + ['%s == %s' % (args[0], args[1])]
        elif COND_JUMP.match(cmd) and args and IDENT.match(args[-1]):
            cond = '%s %s' % (cmd.replace('goto_', '').replace('call_', '').replace('vgoto_', '').replace('vcall_', ''),
                              ', '.join(args[:-1]))
            yield 'jump', args[-1], guards + [cond]
            if cmd.startswith(('goto', 'vgoto')):
                guards = guards + ['!(%s)' % cond]
        elif cmd in ('goto', 'call') and args and IDENT.match(args[0]):
            yield 'jump', args[0], list(guards)
            if cmd == 'goto':
                return
        elif cmd in STOP:
            return


def emerald_maps(maps_dir):
    """Yields (map name, map.json data) for each Emerald map, in name order."""
    for mj in sorted(maps_dir.glob('*/map.json')):
        if mj.parent.name.endswith('_Frlg'):
            continue
        try:
            data = json.loads(mj.read_text(encoding='utf-8'))
        except (OSError, ValueError) as e:
            sys.exit('Cannot read %s: %s' % (mj, e))
        yield mj.parent.name, data


def find_roots(maps_dir, blocks_by_name, referenced):
    roots = set()
    for _mapname, data in emerald_maps(maps_dir):
        for key in ('object_events', 'coord_events', 'bg_events'):
            for ev in data.get(key, []):
                s = ev.get('script')
                if s and s in blocks_by_name:
                    roots.add(s)
    for name, b in blocks_by_name.items():
        if b.glob and name not in referenced:
            roots.add(name)
    return roots


def map_json_state(maps_dir):
    """Hide flags and trigger vars that live in map.json rather than in scripts."""
    out = defaultdict(list)  # symbol -> [description]
    for mapname, data in emerald_maps(maps_dir):
        for ev in data.get('object_events', []):
            f = ev.get('flag')
            if f and f != '0':
                out[f].append('%s: object %s (%s) visible unless set' % (mapname, ev.get('local_id', '?'), ev.get('script', '?')))
        for ev in data.get('coord_events', []):
            v = ev.get('var')
            if v and v != '0':
                out[v].append('%s: trigger %s == %s -> %s' % (mapname, v, ev.get('var_value'), ev.get('script', '?')))
        for ev in data.get('bg_events', []):
            f = ev.get('flag')
            if f and f != '0':
                out[f].append('%s: hidden item %s' % (mapname, ev.get('item', '?')))
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--root', required=True, help='repo checkout containing data/maps, data/scripts, data/text')
    ap.add_argument('--out', required=True, help='output directory (created)')
    ap.add_argument('--all', action='store_true', help='include noise symbols (RESULT, 0x80xx, TEMP, item flags, ...)')
    args = ap.parse_args()
    root, out = Path(args.root), Path(args.out)
    maps_dir = root / 'data' / 'maps'
    if not maps_dir.is_dir():
        sys.exit('No data/maps under %s. Did you mean --root <repo checkout>?' % root)
    out.mkdir(parents=True, exist_ok=True)

    def is_emerald(p):
        return 'frlg' not in p.name.lower() and not p.parent.name.endswith('_Frlg')

    files = [f for f in sorted(maps_dir.glob('*/scripts.inc')) + sorted((root / 'data' / 'scripts').glob('*.inc'))
             + sorted((root / 'data' / 'text').glob('*.inc')) if is_emerald(f)]
    blocks_by_name, all_blocks = {}, []
    for f in files:
        for b in parse_file(f):
            blocks_by_name.setdefault(b.name, b)
            all_blocks.append(b)
    texts = {n: text_of(b) for n, b in blocks_by_name.items() if any('.string' in l for l in b.lines)}
    texts = {n: t for n, t in texts.items() if t}

    referenced = set()
    for b in all_blocks:
        for _kind, target, _g in scan_flow(b, texts):
            if _kind == 'jump' and target != b.name:
                referenced.add(target)
        for raw in b.lines:  # map_script tables and other label references
            for tok in re.findall(r'[A-Za-z_]\w*', strip_comment(raw)):
                if tok in blocks_by_name and tok != b.name and not tok.startswith(('MAP_', 'VAR_', 'FLAG_')):
                    referenced.add(tok)
    roots = find_roots(maps_dir, blocks_by_name, referenced)

    def keep(sym):
        return args.all or not NOISE.match(sym)

    def where(b):
        try:
            rel = b.file.relative_to(root)
        except ValueError:
            rel = b.file
        return '%s:%d' % (rel, b.line)

    # state_index.md
    writers, readers = defaultdict(set), defaultdict(set)
    touching = []
    for b in all_blocks:
        if b.file.parent == root / 'data' / 'text':
            continue
        ops = [(s, k) for s, k in state_ops(b) if keep(s)]
        if not ops:
            continue
        touching.append(b)
        for s, k in ops:
            (writers if k == 'W' else readers)[s].add(b.name)
    json_state = {s: d for s, d in map_json_state(maps_dir).items() if keep(s)}
    symbols = sorted(set(writers) | set(readers) | set(json_state))
    with open(out / 'state_index.md', 'w', encoding='utf-8', newline='\n') as f:
        f.write('# Vanilla state index\n\n%d symbols. W = blocks that write it, R = blocks that read it, J = map.json uses.\n\n' % len(symbols))
        for s in symbols:
            f.write('## %s\n' % s)
            for tag, names in (('W', writers.get(s, ())), ('R', readers.get(s, ()))):
                if names:
                    f.write('- %s: %s\n' % (tag, ', '.join(sorted(names))))
            for d in json_state.get(s, ()):
                f.write('- J: %s\n' % d)
            f.write('\n')

    # hints.md
    def closure(root_name):
        """Returns ([(guards, text label)], cut), cut being True when the depth or path limit dropped blocks."""
        results, seen_paths, cut = [], 0, False
        stack = [(root_name, [], (root_name,))]
        while stack and seen_paths < 2000:
            name, guards, path = stack.pop()
            seen_paths += 1
            b = blocks_by_name.get(name)
            if b is None:
                continue
            if len(path) > 10:
                cut = True
                continue
            for kind, target, g in scan_flow(b, texts):
                if kind == 'text':
                    results.append((guards + g, target))
                elif target not in path and target in blocks_by_name:
                    stack.append((target, guards + g, path + (target,)))
        return results, cut or bool(stack)

    n_hint_roots = 0
    with open(out / 'hints.md', 'w', encoding='utf-8', newline='\n') as f:
        f.write('# Vanilla hints by entry script\n\nEach text lists the state guards on the path to it. '
                '`!(cond)` means the preceding conditional jump was not taken.\n\n')
        for name in sorted(roots):
            b = blocks_by_name[name]
            reach, cut = closure(name)
            shown = []
            for guards, tl in reach:
                gs = [g for g in guards if any(keep(s) for s in SYMBOL.findall(g))]
                if gs:
                    shown.append((gs, tl))
            if not shown and not cut:
                continue
            n_hint_roots += bool(shown)
            f.write('## %s (%s)%s\n' % (name, where(b), ' [walk cut off: texts may be missing]' if cut else ''))
            seen = set()
            for gs, tl in shown:
                key = (tuple(gs), tl)
                if key in seen:
                    continue
                seen.add(key)
                f.write('- [%s] %s: "%s"\n' % ('; '.join(gs), tl, texts[tl][:160]))
            f.write('\n')

    # blocks.md
    by_map = defaultdict(list)
    for b in touching:
        by_map[b.file.parent.name if b.file.parent.parent == maps_dir else b.file.name].append(b)
    with open(out / 'blocks.md', 'w', encoding='utf-8', newline='\n') as f:
        f.write('# Vanilla blocks that touch state\n\n')
        for m in sorted(by_map):
            f.write('## %s\n\n```\n' % m)
            for b in by_map[m]:
                f.write('%s%s\n' % (b.name, '::' if b.glob else ':'))
                f.write('\n'.join(b.lines).rstrip('\n') + '\n\n')
            f.write('```\n\n')

    print('%d blocks parsed, %d roots, %d state-touching blocks, %d symbols, %d entry scripts with guarded texts'
          % (len(all_blocks), len(roots), len(touching), len(symbols), n_hint_roots))


if __name__ == '__main__':
    main()
