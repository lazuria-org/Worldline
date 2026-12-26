"""Structured lockstep inputs and deterministic coverage of value pairs."""
import itertools
import json
from pathlib import Path

HERE = Path(__file__).resolve().parent
CHEST = json.loads((HERE/'chest.json').read_text())
AXES = CHEST['axes']

def pairs(row):
    return set(itertools.combinations(row.items(), 2))

def plans(axes=AXES, full=False):
    rows = [dict(zip(axes, values)) for values in itertools.product(*axes.values())]
    if full or len(axes) < 2:
        return rows
    missing = set().union(*map(pairs, rows))
    chosen = []
    while missing:
        row = max(rows, key=lambda r: len(pairs(r) & missing))
        chosen.append(row)
        missing -= pairs(row)
    return chosen

def render(row):
    if row.keys() != AXES.keys() or any(v not in AXES[k] for k,v in row.items()):
        raise ValueError('invalid chest moment')
    actor = row['interaction']
    active = {actor, row['storage']}
    if actor != 'drop-link':
        active.add('connected')
    script = (HERE/'chest.script').read_text() + f"ticks {CHEST['ticks']}\ndigest-every 19\n"
    for t, command, *need in CHEST['actions']:
        if not set(need) <= active:
            continue
        at = row[t] if isinstance(t, str) else t
        reader = '1' if actor == 'drop-link' else '0'
        text = command.format(actors='0..1' if actor == 'contend' else '0',
                              reader=reader, visitors='0..1' if actor == 'contend' else reader, player_x=row['x']-1, offset=row['x']-60)
        script += f'@ {at} {text}\n'
    return script.encode('ascii')

def reduce_case(row, reproduces):
    """Return the simplest subset of these axis changes that retains the same failure."""
    base = {k:v[0] for k,v in AXES.items()}
    changed = [k for k in AXES if row[k] != base[k]]
    for size in range(len(changed)+1):
        for keys in itertools.combinations(changed, size):
            x = {**base, **{k:row[k] for k in keys}}
            if reproduces(x):
                return x
    raise ValueError('failure did not repeat')

def selection(full=False, sample=0, seed=0):
    from random import Random
    rows = plans(full=full)
    for row in CHEST['regressions']:
        if row not in rows:
            rows.append(row)
    remaining = [r for r in plans(full=True) if r not in rows]
    if not 0 <= sample <= len(remaining):
        raise ValueError(f'choose 0 to {len(remaining)} extra cases')
    return rows + Random(seed).sample(remaining, sample)

def plan(rows, mods=()):
    variants = [[]]
    if mods:
        a,b = mods
        if not a or not b or a==b:
            raise ValueError('choose two distinct mods')
        variants += [[a],[b],[a,b]]
    return dict(moment=CHEST['moment'],game=CHEST['game'],mode='plan only',
                variants=variants, trials=len(rows)*len(variants),
                pairs=len(set().union(*map(pairs, rows))), axes=AXES,
                cases=rows, actions=CHEST['actions'], ticks=CHEST['ticks'])
