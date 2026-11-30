"""Shared readers for the Emerald maps' scripts and the county city list, for the tools in this directory."""
import os
import re


def repo_root():
    return os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))


def city_mapsecs(root):
    with open(os.path.join(root, 'src/data/region/emerald_tiles.h'), encoding='utf-8') as f:
        text = f.read()
    secs = set(re.findall(r'\]\s*=\s*\{(?:NO_TILE|T\([^)]*\)),\s*(MAPSEC_\w+)\s*,', text))
    secs.discard('MAPSEC_NONE')
    return secs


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
