"""Four-way recipe experiment using the local Worldline Pack Doctor test mods."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from tempfile import TemporaryDirectory
import json
import re
import shutil
import subprocess as sp

from twins import digest, Twins, JAR
from moments import HERE
from criteria import PASS, FAIL, OPEN

NAMES = ('worldline-probe-pd-mlmp-recipe-a-server','worldline-probe-pd-mlmp-recipe-b-server')
SETS = {'loader':(), 'a':(0,), 'b':(1,), 'ab':(0,1)}

def archive(root, token):
    name, expected = token.split('@')
    if len(expected)!=64 or set(expected)-set('0123456789abcdef'):
        raise ValueError('malformed archive digest')
    choices = [p for p in (root/'local/mods'/expected).iterdir() if p.suffix in ('.jar','.zip')]
    if len(choices)!=1 or digest(choices[0].read_bytes())!=expected:
        raise ValueError('missing or mismatched '+name)
    return name,expected,choices[0]

class Pack:
    def __init__(self,twins,names=NAMES,pinfile=None):
        self.twins = twins
        folder = twins.root/'evidence/b1.7.3/modloadermp+packdoctor/server-simulation'
        if len(names)!=2 or len(set(names))!=2 or any(not re.fullmatch(r'[a-zA-Z0-9_.+-]+',n) for n in names):
            raise ValueError('choose two different pinned mod IDs')
        self.pin = (pinfile or folder/'PIN').read_text()
        pin = dict(line.split('=',1) for line in self.pin.splitlines() if '=' in line)
        if (pin['game']!='b1.7.3' or pin['domain']!='server-simulation' or pin['official.server.sha256']!=JAR or
                pin['loader.hooks']!='modloadermp' or pin['loader.launch']!='jar-mod' or 'loader.2' in pin or
                pin.get('mod.config.dir','-')!='-' or pin['mod.config.sha256']!=digest(b'')):
            raise ValueError('requires a Beta 1.7.3 ModLoaderMP server PIN without additional configuration')
        self.loader = archive(twins.root,pin['loader.1'])
        manifest = [v for k,v in pin.items() if k.startswith('mod.') and k[4:].isdigit()]
        self.mods = []
        for name in names:
            sources = [item for item in manifest if item.split('@')[0]==name]
            if len(sources)!=1:
                raise ValueError('missing or ambiguous in PIN: '+name)
            self.mods.append(archive(twins.root,sources[0]))
        self.body = (HERE/'recipe.script').read_text()
        self.rules = ['allow '+v for k,v in pin.items() if k.startswith('hazard.')]

    def run(self, selection):
        twins = self.twins
        driver = twins.driver
        jar = twins.root/'local/workspaces/b1.7.3/jars/minecraft_server.jar'
        mods = sorted(self.mods[i] for i in selection)
        with TemporaryDirectory(dir='/dev/shm') as d:
            world = Path(d)
            for name in ('mods','config'):
                (world/name).mkdir()
            manifest = [f'loader {self.loader[0]} {self.loader[1]}']+[f'mod {m[0]} {m[1]}' for m in mods]
            script = self.body.replace('ARCHIVES','\n'.join(manifest))
            policy = ['lockstep-policy 1',f'own {driver}/official',f'game {jar}','hooks modloadermp']
            for name,expected,source in [self.loader,*mods]:
                target = (world if name==self.loader[0] else world/'mods')/source.name
                shutil.copyfile(source,target)
                if digest(target.read_bytes())!=expected:
                    raise ValueError('archive changed')
                kind = 'loader' if name==self.loader[0] else 'mod'
                policy.append(f'{kind} {name} {expected} {target}')
            (world/'lockstep.policy').write_text('\n'.join(policy+self.rules)+'\n')
            (world/'input').write_text(script)
            args = [twins.java,'-Xmx1g','-XX:+UseSerialGC','-XX:ActiveProcessorCount=1','-XX:CICompilerCount=2',
                    '-Djava.awt.headless=true',f'-javaagent:{driver}/lockstep-agent-r8.jar={world}/lockstep.policy',
                    '-cp',driver/'launcher','LockstepLauncher',
                    f'{driver}/official:{world/self.loader[2].name}:{jar}','OfficialLockstepMain',
                    world/'input',world/'trace',world]
            proc = sp.run(args,cwd=world,timeout=180,capture_output=True)
            if proc.returncode:
                raise ValueError((proc.stdout+proc.stderr).decode(errors='replace')[-1400:])
            data = (world/'trace').read_bytes()
            return observe(data,script,manifest,mods)

def observe(data,script,manifest,mods):
    lines = data.decode().splitlines()
    key = digest(script.encode())
    if (lines[:2]!=['lockstep-trace 3','script '+key] or lines[-1]!=f'end {len(lines)}'
            or [s for s in lines if s.startswith(('loader ','mod '))]!=manifest):
        raise ValueError('wrong recipe script, mod set or incomplete trace')
    if [int(s.split()[1]) for s in lines if s.startswith('t ')]!=list(range(1,46)):
        raise ValueError('missing recipe tick')
    if 'i click 0 w1 0 0 1 1' not in lines:
        raise ValueError('workbench result was never taken')
    registry = {}
    for name,_,_ in mods:
        matches = [int(s.split()[2]) for s in lines if s.startswith('r item ') and s.split()[3].startswith(name+':')]
        if not matches:
            raise ValueError('no registered items for '+name)
        registry[name] = matches[0] if len(matches)==1 else sorted(matches)
    players = [s for s in lines[lines.index(next(l for l in lines if l.startswith('t 45 '))):]
               if s.startswith('p 0 probe play ')]
    if len(players)!=1:
        raise ValueError('expected one final recipe observer')
    fields = dict(part.split('=',1) for part in players[0].split() if '=' in part)
    hot = fields['hot'].split(',')
    if len(hot)!=9 or fields['cursor']!='-':
        raise ValueError('unsettled workbench')
    return dict(script=key,trace=digest(data),registry=registry,hot=hot)

def conflict(arms,names=NAMES):
    if set(arms)!=set(SETS):
        return OPEN
    results = {}
    for arm,selected in SETS.items():
        pair = arms[arm]
        if len(pair)!=2 or pair[0]!=pair[1]:
            return OPEN
        record = pair[0]
        if set(record['registry'])!={names[i] for i in selected}:
            return OPEN
        held = [s for s in record['hot'] if s!='-']
        if len(held)>1:
            return OPEN
        results[arm] = held[0] if held else '-'
    if results['loader']!='-':
        return OPEN
    for i,name in enumerate(names):
        arm = ('a','b')[i]
        item = arms[arm][0]['registry'][name]
        ids = item if isinstance(item,list) else [item]
        if results[arm] not in {f'{number}:1:0' for number in ids} or arms['ab'][0]['registry'][name]!=item:
            return OPEN
    if results['a']!=results['b'] and results['ab'] in (results['a'],results['b']):
        return FAIL
    return OPEN

def modpair(jobs,names=NAMES,pinfile=None):
    if not 1<=jobs<=8:
        raise ValueError('choose 1 to 8 JVMs')
    twins = Twins()
    pack = Pack(twins,names,pinfile)
    with ThreadPoolExecutor(max_workers=jobs) as pool:
        runs = {name:[pool.submit(pack.run,index) for _ in range(2)] for name,index in SETS.items()}
        arms = {name:[r.result() for r in pair] for name,pair in runs.items()}
    if twins.identity!=twins.fingerprint():
        raise ValueError('server driver changed')
    status = conflict(arms,names)
    out = dict(scope='b1.7.3 official server, ModLoaderMP shared recipe',
               oracle=twins.identity,script=digest(pack.body.encode()),manifest=digest(pack.pin.encode()),
               loader=list(pack.loader[:2]),mods=[list(m[:2]) for m in pack.mods],arms=arms,
               compatibility=status,conflict='one recipe shadows the other' if status==FAIL else None)
    return out,2 if status==OPEN else 1

def judge_pair(jobs=4,calibrate=False,live=False):
    ref = json.loads((HERE/'recipe.evidence.json').read_text())
    source = json.loads((HERE/'chest.evidence.json').read_text())
    if ref['oracle']!=source['identity'] or ref['script']!=digest((HERE/'recipe.script').read_bytes()):
        raise ValueError('unknown recipe evidence')
    if [spec[0] for spec in ref['mods']]!=list(NAMES) or conflict(ref['arms'])!=FAIL:
        raise ValueError('invalid calibration example')
    for name,selected in SETS.items():
        headers = ['loader '+' '.join(ref['loader'])]+['mod '+' '.join(ref['mods'][i]) for i in selected]
        body = (HERE/'recipe.script').read_text().replace('ARCHIVES','\n'.join(headers))
        shot = ref['arms'][name][0]
        if (shot['script']!=digest(body.encode()) or len(shot['hot'])!=9 or len(shot['trace'])!=64
                or set(shot['trace'])-set('0123456789abcdef')):
            raise ValueError('invalid recipe trace')
    if live:
        observed,_ = modpair(jobs)
        for key in ('oracle','script','manifest','mods','loader'):
            if ref[key]!=observed[key]:
                raise ValueError('changed recipe manifest')
        if observed['arms']!=ref['arms']:
            return dict(compatibility=conflict(observed['arms']),changed='recipe observations',
                        observations=observed['arms']),1
    results = {k:next((item for item in arm[0]['hot'] if item!='-'),'-') for k,arm in ref['arms'].items()}
    result = dict(mode='live' if live else 'pinned',scope=ref['scope'],results=results,
                  compatibility=FAIL,reason='both inputs register, only one recipe result survives')
    if calibrate:
        result['calibration'] = PASS
    return result,0 if calibrate else 1
