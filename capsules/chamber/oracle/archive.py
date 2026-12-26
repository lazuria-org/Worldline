"""Verify stored vanilla observations. Running a game is a separate operation."""
import hashlib
import json
import os
from pathlib import Path

from moments import HERE
from twins import digest, JAR
from session import CLIENT

# Reviewed W2 full receipts. Their case hashes bind the trace AND its script header.
RECEIPTS = {
    'server-simulation': ('lockstep','e22afdd3937a971d7a706707f2c7bdbdde3a11780452b0355826f141aed53167'),
    'client-simulation': ('clientstep','78ecd3bb02c47b6f81f6b96af21d7941ade4ef04929f0aea2b2719b674cde9ed')
}

def evidence_root():
    path = os.getenv('WORLDLINE2_EVIDENCE') or os.getenv('WORLDLINE2')
    if not path:
        raise ValueError('set WORLDLINE2_EVIDENCE to a b1.7.3 evidence checkout')
    return Path(path).resolve()

def properties(data):
    result = {}
    for line in data.decode().splitlines():
        if line.strip() and not line.startswith('#'):
            key,value = line.split('=',1)
            if key in result:
                raise ValueError('duplicate property '+key)
            result[key] = value
    return result

def read_cases(folder,expected):
    pin = properties((folder/'PIN').read_bytes())
    identity = {'game':'b1.7.3','variant':'vanilla','domain':folder.name,
                'official.server.sha256':JAR,'official.client.sha256':CLIENT,'jdk':'temurin-1.8.0_514-b01'}
    if any(pin.get(k)!=v for k,v in identity.items()):
        raise ValueError('wrong vanilla PIN or game JDK in '+str(folder))
    data = (folder/'receipts/freeze.properties').read_bytes()
    if digest(data)!=expected:
        raise ValueError('unreviewed freeze receipt for '+folder.name)
    receipt = properties(data)
    cases = {k[5:]:v for k,v in receipt.items() if k.startswith('case.')}
    if (receipt['game.jdk']!=pin['jdk'].removeprefix('temurin-') or
            receipt['evidence.sha256']!=pin['evidence.sha256'] or receipt['result']!='4/4 MATCH' or
            not cases or len(cases)!=int(receipt['cases']) or cases.keys()!={p.stem for p in folder.glob('*.script')}):
        raise ValueError('incomplete or inconsistent archive for '+folder.name)
    return cases

def crosscheck(folder,cases):
    """The six independent W3 repeats corroborate, but never replace, archived answers."""
    known = json.loads((HERE/'extra-server.evidence.json').read_text())
    ref = json.loads((HERE/'chest.evidence.json').read_text())
    if known['oracle']!=ref['identity'] or len(known['cases'])!=6:
        raise ValueError('unrecognized supplemental oracle or case count')
    seen = set()
    for row in known['cases']:
        name = row['name']
        stem = name.removesuffix('.script')
        if (name!=stem+'.script' or stem not in cases or name in seen or
                digest((folder/name).read_bytes())!=row['script'] or row['traces']!=[cases[stem]]*4):
            raise ValueError('inconsistent independent server evidence for '+name)
        seen.add(name)
    return len(seen)

def matches(script,sidecar,trace,expected):
    if sidecar.read_text().strip()!=expected:
        return False
    with trace.open('rb') as f:
        f.readline(64)
        if f.readline(80)!=b'script '+digest(script.read_bytes()).encode()+b'\n':
            return False
        f.seek(0)
        hasher = hashlib.sha256()
        while block := f.read(1 << 20):
            hasher.update(block)
        return hasher.hexdigest()==expected

def archive():
    root = evidence_root()
    result = dict(scope='stored vanilla b1.7.3, Java 1.8.0_514-b01',source=str(root),domains={})
    status = 0
    for name,(source,expected) in RECEIPTS.items():
        folder = root/'evidence/b1.7.3/vanilla'/name
        cases = read_cases(folder,expected)
        missing,different = [],[]
        for stem,answer in sorted(cases.items()):
            trace = root/'.worldline'/source/(stem+'.trace')
            proof = folder/(stem+'.sha256')
            if not trace.is_file() or not proof.is_file():
                missing.append(stem)
            elif not matches(folder/(stem+'.script'),proof,trace,answer):
                different.append(stem)
        result['domains'][name] = dict(receipt=expected,cases=len(cases),matched=len(cases)-len(missing)-len(different),
                                       missing=missing,different=different)
        if name=='server-simulation':
            result['independent_server_cases'] = crosscheck(folder,cases)
        if different:
            status = 1
        elif missing and status==0:
            status = 2
    return result,status
