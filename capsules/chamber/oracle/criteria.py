"""A contract selects obligations. It cannot give its own observations."""
import csv
import json
import subprocess as sp
from moments import HERE

CATALOG = json.loads((HERE/'catalog.json').read_text())
CAPABILITIES = {cap for rule in CATALOG.values() for cap in rule['on']}
PROFILES = json.loads((HERE/'profiles.json').read_text())
PASS, FAIL, OPEN = 'pass', 'fail', 'unresolved'

def verdict(statuses):
    values = list(statuses)
    if FAIL in values:
        return 1
    return 0 if values and all(v == PASS for v in values) else 2

def number(x):
    return type(x) is int and 0 <= x <= 0xffffffff

def assign(profile):
    caps = profile['capabilities']
    if not isinstance(caps,list) or not all(isinstance(c,str) for c in caps) or set(caps) - CAPABILITIES:
        raise ValueError('invalid or unknown capability')
    for key in ('material','invariant'):
        if key in profile and (not isinstance(profile[key],str) or not profile[key].strip()):
            raise ValueError('invalid contract '+key)
    for key in ('created', 'consumed', 'delay', 'budget'):
        if key in profile and not number(profile[key]):
            raise ValueError('invalid contract '+key)
    return [name for name,rule in CATALOG.items() if set(rule['on']).intersection(caps)]

def discover(folder, contracts):
    """WorldKit ownership is per archive. Only inventory is inferred from its actual type flag."""
    machines = {}
    def read(name, fields):
        with (folder/name).open(encoding='utf-8',newline='') as f:
            rows = csv.DictReader(f,delimiter='\t')
            if not set(fields) <= set(rows.fieldnames or []):
                raise ValueError('wrong WorldKit headers in '+name)
            yield from rows
    inventories = {}
    for row in read('block-entities.tsv', ('class','inventory')):
        kind,flag = row['class'], row['inventory']
        if not kind or flag not in ('true','false') or kind in inventories and inventories[kind]!=flag:
            raise ValueError('ambiguous block entity')
        inventories[kind] = flag
    for row in read('blocks.tsv', ('id','meta','mod','key','block_entity_class')):
        if not all(row[k] for k in ('mod','key','id','meta')) or row['block_entity_class'] is None:
            raise ValueError('incomplete block')
        kind = row['block_entity_class']
        if kind in ('-', ''):
            continue
        key = f"{row['mod']}:{row['id']}:{row['meta']}"
        if key in machines:
            raise ValueError('duplicate block '+key)
        observed = ['placed']
        if row['mod'] != 'game':
            observed.append('mod')
        if inventories.get(kind)=='true':
            observed.append('inventory')
        declared = contracts.get(key, {})
        profile = dict(declared, capabilities=sorted(set(observed + declared.get('capabilities',[]))))
        machines[key] = dict(name=row['key'], observed=observed, declared=declared, profile=profile,
                             criteria=assign(profile), unknown_entity=kind not in inventories)
    if contracts.keys() - machines.keys():
        raise ValueError('contract names an absent machine')
    return machines

def balance(binary, counts):
    if len(counts)!=7 or not all(map(number, counts)):
        return OPEN
    result = sp.run([binary, *map(str, counts)], timeout=5)
    return {0:PASS, 1:FAIL}.get(result.returncode,OPEN)

def known(x):
    if x is None or x == '':
        return False
    if isinstance(x, (list,dict)):
        return bool(x) and all(known(v) for v in (x.values() if isinstance(x,dict) else x))
    return True

def check(binary, key, profile, row):
    fields = CATALOG[key]['observe']
    if not isinstance(row,dict) or not all(known(row.get(name)) for name in fields):
        return OPEN
    args = [row[k] for k in fields]
    if key == 'conservation':
        if not profile.get('material') or profile['material']!=row.get('material'):
            return OPEN
        return balance(binary, [args[0],profile.get('created',0),profile.get('consumed',0),*args[1:]])
    if key == 'temporality':
        if not all(map(number,args)) or 'delay' not in profile:
            return OPEN
        ok = args[1]-args[0] == profile['delay'] and args[2]==1
    elif key == 'concurrency':
        if not isinstance(args[0],list) or len(args[0])<2 or not all(map(number,args[0])) or not number(args[1]):
            return OPEN
        ok = sum(args[0]) <= args[1]
    elif key == 'stability':
        samples = args[0]
        if 'budget' not in profile or not isinstance(samples,list) or len(samples)<3 or not all(map(number,samples)):
            return OPEN
        ok = max(samples) <= profile['budget']
    else:
        if key == 'determinism':
            args = args[0]
            if not isinstance(args,list) or len(args)<2:
                return OPEN
        if key == 'persistence':
            if args.pop() not in ('reload','chunk-reload','restart'):
                return OPEN
        if key == 'compatibility' and (not profile.get('invariant') or profile['invariant']!=row.get('invariant')):
            return OPEN
        ok = len({json.dumps(value, sort_keys=True, allow_nan=False) for value in args})==1
    return PASS if ok else FAIL

def assess(binary, profile, observations):
    selected = assign(profile)
    if not isinstance(observations,dict) or observations.keys()-set(selected):
        raise ValueError('unexpected observations for this contract')
    return {k:check(binary,k,profile,observations.get(k)) for k in selected}
