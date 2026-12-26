"""Compare the independently observed deposit and withdrawal checkpoints."""
from concurrent.futures import ThreadPoolExecutor
from copy import deepcopy
import json
from criteria import balance, PASS, FAIL, OPEN, verdict
from moments import HERE, CHEST, render, selection, reduce_case
from twins import digest, Twins, JAR

PIN = HERE/'chest.evidence.json'

def read_trace(data, row):
    script = render(row)
    lines = data.decode('utf-8').splitlines()
    if (lines[:2] != ['lockstep-trace 2', 'script '+digest(script)] or
            lines[-1] != f'end {len(lines)}'):
        raise ValueError('truncated or unrelated trace')
    tick = 0
    players, actions = {}, set()
    for line in lines:
        parts = line.split()
        if not parts:
            continue
        if parts[0]=='t':
            tick += 1
            if int(parts[1])!=tick:
                raise ValueError('missing server tick')
        if parts[0]=='i':
            actions.add((tick, line[2:]))
        if parts[0]=='p' and parts[3]=='play':
            actor = int(parts[1])
            if (tick,actor) in players:
                raise ValueError('duplicate observation')
            players[tick,actor] = dict(field.split('=',1) for field in parts if '=' in field)
    reconnect = row['interaction']=='drop-link'
    reader = int(reconnect)
    viewers = [0,1] if row['interaction']=='contend' else [reader]
    need = {(14, f"set {row['x']} 101 25 54 0 1"), (30, 'click 0 w1 54 0 0 1'),
            (row['deposit'], 'click 0 w1 0 0 0 1')}
    if reconnect:
        need |= {(35,'eof 0 1'), (39,'login 1 actor 1 1')}
    if row['storage']=='save':
        need.add((50, f'chat {reader} /save-all 1'))
    win = 1 if reconnect else 2
    for i in viewers:
        need.add((60, f'click {i} w{win} 0 0 0 1'))
        need.add((65, f'click {i} w{win} 54 0 0 1'))
    need.add((69, f'click {reader} w{win} 0 0 0 1'))
    if tick!=CHEST['ticks'] or need-actions:
        raise ValueError(f'incomplete actions {sorted(need-actions)}')
    def count(stack):
        if stack == '-':
            return 0
        kind, amount, meta = stack.split(':')
        if (kind,meta)!=('4','0') or not 1<=int(amount)<=64:
            raise ValueError('unexpected stack in controlled experiment')
        return int(amount)
    def snapshot(at, ids):
        found = []
        for i in ids:
            p = players[at,i]
            hot = p['hot'].split(',')
            if len(hot)!=9 or p['cwin']=='0' or not p['win'].startswith(p['cwin']+':'):
                raise ValueError('window or hotbar unavailable')
            found.append([sum(map(count,hot)),count(p['cursor'])])
        return found
    return [snapshot(t,[0]) for t in (29,30,row['deposit'])] + [snapshot(t,viewers) for t in (59,60,65,69)]

def receipt(row, runs):
    if len(runs)!=4:
        raise ValueError('need official, mapped, official, mapped')
    hashes = [digest(r) for r in runs]
    if len(set(hashes))!=1:
        raise ValueError(f'twins or repeats disagree for {row}: {hashes}')
    return {'axes':row,'script':digest(render(row)),'traces':hashes,
            'observations':read_trace(runs[0],row)}

def suite(source, cases):
    return {'schema':1,'game':CHEST['game'],'variant':CHEST['variant'],
            'identity':source,'cases':cases}

def experiments():
    return selection()

def capture(jobs, rows=None):
    twins = Twins()
    if jobs not in range(1,9):
        raise ValueError('choose 1 to 8 parallel JVMs')
    with ThreadPoolExecutor(max_workers=jobs) as pool:
        submitted = [(row, [pool.submit(twins.run,render(row),mapped)
                      for mapped in (False,True,False,True)]) for row in (rows or experiments())]
        try:
            cases = [receipt(row,[p.result() for p in work]) for row,work in submitted]
        finally:
            for _,work in submitted:
                for job in work:
                    job.cancel()
    if twins.identity != twins.fingerprint():
        raise ValueError('driver changed during capture')
    return suite(twins.identity,cases)

def verify(data, rows=None):
    identity = data['identity']
    if (data['schema']!=1 or data['game']!='b1.7.3' or data['variant']!='vanilla' or
            identity['jar']!=JAR or not identity['official'].startswith('official server b1.7.3, Java ') or
            any(len(h)!=64 or set(h)-set('0123456789abcdef') for h in (identity['official'].split()[-1],identity['mapped'])) or
            [c['axes'] for c in data['cases']] != (rows or experiments())):
        raise ValueError('wrong evidence scope')
    for case in data['cases']:
        traces = case['traces']
        if (case['script'] != digest(render(case['axes'])) or len(traces)!=4 or
                len(set(traces))!=1 or len(traces[0])!=64 or
                any(c not in '0123456789abcdef' for c in traces[0])):
            raise ValueError('missing or conflicting reference')
        validate_points(case)

def validate_points(case):
    values = case['observations']
    actors = 2 if case['axes']['interaction']=='contend' else 1
    if len(values)!=7 or any(len(point)!=(1 if i<3 else actors) or
            any(len(pair)!=2 or any(type(v)!=int or v<0 or v>64 for v in pair)
                for pair in point) for i,point in enumerate(values)):
        raise ValueError('missing or malformed checkpoint')

def check_case(binary, case):
    n = CHEST['items']
    before,pick,deposit,opened,claim,returned,probe = case['observations']
    empty = [[0,0]] * len(opened)
    ok = before==[[n,0]] and pick==[[0,n]] and deposit==[[0,0]] and opened==empty
    if not ok:
        return FAIL
    moved = balance(binary,[n,0,0,0,sum(h for h,_ in claim),sum(c for _,c in claim),0])
    if moved!=PASS:
        return moved
    if sorted(claim)!=sorted([[0,n]]+empty[1:]) or returned != [[c,0] for _,c in claim] or probe!=returned:
        return FAIL
    # The probe clicks the same slot again. No other slots or drops belong to this observation.
    return balance(binary,[n,0,0,0,sum(h for h,_ in probe),sum(c for _,c in probe),0])

def replay(binary, candidate=None, rows=None):
    saved = json.loads(PIN.read_text())
    verify(saved)
    if candidate is not None:
        verify(candidate,rows)
        if saved['identity']!=candidate['identity']:
            raise ValueError('oracle identity changed. Review evidence separately')
    ref = {c['script']:c for c in saved['cases']}
    results = []
    cases = (candidate or saved)['cases']
    for case in cases:
        status = check_case(binary,case)
        if case['script'] in ref and case!=ref[case['script']]:
            status = FAIL
        results.append(status)
    if ref.keys() - {c['script'] for c in cases}:
        raise ValueError('missing regression')
    return {'scope':'seven server checkpoints per case, vanilla b1.7.3',
            'mode':'live' if candidate else 'pinned','pinned':len(ref),
            'new':len(cases)-len(ref),'results':results},verdict(results)

def evaluate(binary, data, full=None):
    """A simulator only submits observations. It never sets reference answers or identity."""
    saved = json.loads(PIN.read_text())
    verify(saved)
    if full is not None:
        result,code = replay(binary,full,selection(full=True))
        if code:
            return result,code
        saved = full
    if data['game']!=saved['game'] or data['variant']!=saved['variant'] or data['schema']!=1:
        raise ValueError('unsupported candidate scope')
    cases = {c['script']:c for c in data['cases']}
    if len(cases)!=len(data['cases']) or cases.keys()!={c['script'] for c in saved['cases']}:
        raise ValueError('incomplete candidate or duplicate script')
    results = {}
    for ref in saved['cases']:
        key = ref['script']
        observed = cases[key]
        if observed['axes']!=ref['axes']:
            raise ValueError('wrong scenario')
        validate_points(observed)
        results[key] = check_case(binary,observed) if observed['observations']==ref['observations'] else FAIL
    return dict(scope='candidate checkpoints only',results=results),verdict(results.values())

def regression(binary):
    saved = json.loads(PIN.read_text())
    verify(saved)
    def planted(row):
        return row['interaction']=='contend' and row['x']%16==0
    def observed(case):
        changed = deepcopy(case)
        if planted(case['axes']):
            changed['observations'][4][1][1] = CHEST['items']
        return check_case(binary,changed)
    for case in saved['cases']:
        if check_case(binary,case)!=PASS:
            raise ValueError('reference fails')
        if observed(case)==FAIL:
            break
    else:
        return dict(fault='planted duplicate credit',rejected=False),1
    small = reduce_case(case['axes'],planted)
    reduced = next((c for c in saved['cases'] if c['axes']==small),None)
    confirmed = reduced is not None and check_case(binary,reduced)==PASS and observed(reduced)==FAIL
    return {'fault':'planted duplicate credit','rejected':True,
            'witness':case['axes'], 'trace':case['traces'][0],
            'reduced_trigger':small,'reduced_trigger_confirmed':confirmed,
            'reduced_trace':reduced['traces'][0] if reduced else None},0 if confirmed else 2

def coverage(data):
    """Report the entire contract separately from the seven-checkpoint comparison."""
    from criteria import PROFILES, assign, check
    profile = PROFILES['chest']
    checks = {k:[] for k in assign(profile)}
    rows = data['cases']
    interior = {}
    for case in rows:
        row = case['axes']
        base = (row['deposit'],row['storage'],row['interaction'])
        if row['x']==94:
            interior[base] = case['observations']
    for case in rows:
        row = case['axes']
        points = case['observations']
        checks['determinism'].append(check(None,'determinism',profile,{'runs':case['traces']}))
        if row['interaction']=='contend':
            checks['concurrency'].append(check(None,'concurrency',profile,
                {'accepted':[c for _,c in points[4]],'available':CHEST['items']}))
        base = (row['deposit'],row['storage'],row['interaction'])
        if row['x']!=94 and base in interior:
            checks['boundaries'].append(check(None,'boundaries',profile,
                {'interior':interior[base],'edge':points}))
    statuses = {k:(PASS,FAIL,OPEN)[verdict(values)] for k,values in checks.items()}
    return {'scope':'chest obligations on supplied server evidence only',
            'criteria':statuses,'observations':{k:len(v) for k,v in checks.items()}},verdict(statuses.values())

def matrix(extra=None):
    """Join disjoint live measurements by the input hash. Keep the original ten immutable."""
    ref = json.loads(PIN.read_text())
    verify(ref)
    more = extra if extra is not None else json.loads((HERE/'matrix.evidence.json').read_text())
    if any(more[key]!=ref[key] for key in ('identity','game','schema','variant')):
        raise ValueError('incompatible matrix evidence')
    cases = more['cases']+([] if extra is not None else ref['cases'])
    by_script = {c['script']:c for c in cases}
    rows = selection(full=True)
    if len(cases)!=len(rows) or len(by_script)!=len(cases):
        raise ValueError('incomplete or duplicate matrix')
    ordered = [by_script[digest(render(row))] for row in rows]
    answer = suite(ref['identity'],ordered)
    verify(answer,rows)
    return answer
