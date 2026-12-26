"""Index previous work by scope without transferring any previous pass to this checkout."""
from collections import Counter
import csv

from archive import evidence_root, properties
from twins import digest

def paired(inputs,mods):
    a,b = mods
    if not a or not b or a==b or 'vanilla' in mods:
        raise ValueError('two different non-vanilla variants required')
    ab = '+'.join(mods)
    if ab not in inputs and f'{b}+{a}' in inputs:
        ab = f'{b}+{a}'
    sets = {v:inputs.get(v,set()) for v in ('vanilla',a,b,ab)}
    return {'available':{k:len(v) for k,v in sets.items()},
            'common_inputs':sorted(set.intersection(*sets.values()))}

def shared_hashes(domain):
    path = domain/'traces.sha256'
    entries = {}
    if path.is_file():
        for line in path.read_text().splitlines():
            name,value = line.split()
            if name in entries:
                raise ValueError('duplicate trace for '+name)
            entries[name] = value
    return entries

def inventory(mods=None):
    root = evidence_root()
    game = root/'evidence/b1.7.3'
    census = root/'census/mod-surface/mod-surface-b1.7.3-union.tsv'
    with census.open() as f:
        rows = list(csv.DictReader(f,delimiter='\t'))
    if not rows or not game.is_dir():
        raise ValueError('no b1.7.3 evidence or census')
    status = Counter(row['evidence_status'] for row in rows)
    gaps = sorted((row for row in rows if row['evidence_status'].startswith('uncovered-')),
                  key=lambda r:-int(r['calling_mods']))
    result = dict(scope='Worldline 2 b1.7.3 index only',variants={},census=digest(census.read_bytes()),
                  surface_counts=status,uncovered=len(gaps),most_requested_gaps=gaps[:5])
    inputs = {}
    result['missing_sidecars'] = []
    result['source'] = str(root)
    result['shared_manifest_inputs'] = 0
    result['counts'] = 'distinct scripted inputs with adjacent or shared hashes'
    result['vanilla_jdk'] = {role:properties((game/'vanilla'/role/'PIN').read_bytes())['jdk']
                             for role in ('client-simulation','server-simulation')}
    for variant in sorted(game.iterdir()):
        if not variant.is_dir():
            continue
        domains = {}
        for domain in sorted(variant.iterdir()):
            if not domain.is_dir():
                continue
            scripts = {}
            files = sorted(domain.glob('*.script'))
            shared = shared_hashes(domain) if files else {}
            for path in files:
                sidecar = path.with_suffix('.sha256')
                if sidecar.is_file():
                    value = sidecar.read_text().strip()
                    if shared.get(path.stem,value)!=value:
                        raise ValueError(f'conflicting manifests for {path}')
                elif path.stem in shared:
                    value = shared[path.stem]
                    result['shared_manifest_inputs'] += 1
                else:
                    result['missing_sidecars'].append(str(path.relative_to(game)))
                    continue
                if len(value)!=64 or set(value)-set('0123456789abcdef'):
                    raise ValueError(f'malformed digest for {path}')
                key = digest(path.read_bytes())
                if key in scripts and scripts[key]!=value:
                    raise ValueError(f'contradictory outputs for {path}')
                scripts[key] = value
            domains[domain.name] = len(scripts)
            inputs.setdefault(domain.name,{})[variant.name] = set(scripts)
        result['variants'][variant.name] = domains
    if not result['variants'].get('vanilla',{}).get('server-simulation'):
        raise ValueError('missing vanilla server scripts')
    result['missing_sidecars'].sort()
    if mods:
        result['comparison'] = {k:paired(inputs[k],mods) for k in ('server-simulation','client-simulation')}
    return result
