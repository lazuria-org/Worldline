"""The b1.7.3 workbench. Delegate to the existing judges and keep their exit codes."""
import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess as sp
import sys
from tempfile import TemporaryDirectory

from criteria import CATALOG, PROFILES, assign, assess, discover, verdict
from inventory import inventory
from archive import archive
from modpair import judge_pair, modpair
from session import run_session
from moments import HERE, selection, plan, render
from replay import PIN, replay, capture, regression, evaluate, matrix, coverage
from storage import persistence
from projection import simulate
from twins import ROOT, OFFICIAL, Twins, digest

CAP = Path(os.environ.get('CAPSULE_C',ROOT.parent/'capsule-c')).resolve()
CAPC = CAP/'capc'
EVALS = CAP/'evals'
TRANSFER = CAP/'examples/storage/capsules/transfer'
FORWARD = ('watch','fast','build','shape','mutate','calibrate','time','moment','holdout','queue','record','lab')
PROGRAMS = ('diff','verify','ask')

def load(path):
    return json.loads(Path(path).read_text(encoding='utf-8'))

def publish(path, data):
    with Path(path).open('x',encoding='utf-8') as f:
        json.dump(data,f,indent=2)
        f.write('\n')

def report(data, code=0):
    print(json.dumps(data,indent=2),flush=True)
    return code

def native(*args):
    return sp.call([CAPC,*args])

def doctor(live):
    required = {p:shutil.which(p) for p in ['bash','clang','gcc','git','python3']}
    required['capc'] = str(CAPC) if os.access(CAPC,os.X_OK) else None
    required['ram'] = '/dev/shm' if os.access('/dev/shm',os.W_OK|os.X_OK) else None
    result = dict(required=required,
                  environment={v:os.getenv(v) for v in ('GAME_JDK','WORLDLINE2','WORLDLINE2_EVIDENCE','JAVA_HOME')})
    if live:
        result['oracle'] = Twins().identity
        if result['oracle'] != load(PIN)['identity']:
            return report(dict(result,live='identity changed'),2)
    return report(result,0 if all(required.values()) else 2)

def skills(name):
    pages = {path.parent.name:path for root in (CAP,ROOT) for path in sorted((root/'skills').glob('*/SKILL.md'))}
    if name:
        print(pages[name].read_text())
        return 0
    return report({k:str(v) for k,v in pages.items()},0 if len(pages)>=7 else 2)

def combined(binary,slots,extra=None):
    evidence = matrix(extra)
    result,code = replay(binary,evidence,selection(full=True))
    if code:
        return result,code
    report1,_ = coverage(evidence)
    report2,code = run_session(binary,slots)
    statuses = dict(report1['criteria'])
    for key,status in report2['criteria'].items():
        if key in statuses and statuses[key]=='unresolved':
            statuses[key] = status
    return {'scope':'b1.7.3 chest experiments only','criteria':statuses,
            'lockstep':{k:v for k,v in report1['observations'].items() if v},
            'wire':report2},code or verdict(statuses.values())

def pilot(binary, slots, live, jobs):
    for args in [('fast',ROOT/'capsules/chamber'),('shape',ROOT/'capsules/chamber','--quiet'),('fast',TRANSFER),('fast',ROOT/'capsules/slots'),('shape',ROOT/'capsules/slots','--quiet')]:
        code = native(*args)
        if code:
            return code
    code = sp.call([sys.executable,'-B',HERE/'test_guide.py',binary,slots])
    if code:
        return code
    code = report(*replay(binary,capture(jobs) if live else None))
    if code:
        return code
    code = report(*evaluate(binary,simulate(TRANSFER.parent,selection())))
    if code:
        return code
    for call in [lambda:regression(binary),lambda:combined(binary,slots),lambda:judge_pair(jobs,True,live)]:
        code = report(*call())
        if code:
            return code
    if live:
        return report(*run_session(binary,slots,True)) or report(*persistence())
    return 0

def proposal(binary, path):
    witness,code = regression(binary)
    if code or not witness['reduced_trigger_confirmed']:
        return report(witness,code or 2)
    page = CAP/'skills/echo-chamber/SKILL.md'
    change = dict(status='review required',skill='echo-chamber',base=digest(page.read_bytes()),
                  evidence=digest(PIN.read_bytes()),example=witness,
                  suggestion='Cross actor contention with both sides of a spatial boundary. Check each cursor at claim and after return.',
                  require=['review by a person','no lost checks','improvement on fresh withheld tasks'])
    publish(path,change)
    return report(change)

def parser():
    p = argparse.ArgumentParser(prog='./wl',description='Worldline b1.7.3 development and evidence',
        epilog='Native commands (same arguments as capc): '+', '.join(FORWARD)+'. Also: raw-echo, diff, verify, ask, cycle, eval, grade.')
    sub = p.add_subparsers(dest='cmd',required=True)
    sub.add_parser('doctor',help='check the toolchain').add_argument('--live',action='store_true')
    sub.add_parser('skills',help='resolve local guidance').add_argument('name',nargs='?')
    sub.add_parser('archive',help='verify the stored vanilla Java 8 server and client traces')
    sub.add_parser('inventory',help='index existing Beta evidence and gaps').add_argument('--mods',nargs=2)
    sub.add_parser('coverage',help='show unresolved chest obligations').add_argument('--full',help='review an exported full suite')
    sub.add_parser('session',help='full inventory, real client and cold server restarts').add_argument('--live',action='store_true')
    mod = sub.add_parser('mods',help='run the Pack Doctor recipe pair')
    mod.add_argument('--live',action='store_true')
    mod.add_argument('--jobs',type=int,default=4)
    mod.add_argument('--calibrate',action='store_true')
    mod.add_argument('--pair',nargs=2,metavar=('A','B'),help='two IDs from a trusted local ModLoaderMP PIN')
    mod.add_argument('--pin',type=Path,help='local PIN file for --pair')
    sub.add_parser('catalog',help='list criteria and premises')
    sim = sub.add_parser('simulate',help='compare the C transfer projection')
    sim.add_argument('--out',help='new candidate JSON')
    sim.add_argument('--full',help='review a complete 54-case input from a live run')
    sub.add_parser('persistence',help='cross-read chest NBT between fresh game JVMs')
    sub.add_parser('propose',help='write a skill proposal, never install it').add_argument('out')
    d = sub.add_parser('discover',help='derive profiles from exported WorldKit TSV files')
    d.add_argument('folder',type=Path)
    d.add_argument('--contracts')
    a = sub.add_parser('assess',help='evaluate a named profile or profile JSON against supplied observations')
    a.add_argument('profile')
    a.add_argument('observations')
    a.add_argument('--machine',help='select one key in discover output')
    for name in ('plan','echo','check','gate'):
        a = sub.add_parser(name,help={'plan':'select variations and emit scripts','echo':'check published evidence or a candidate',
             'check':'exercise the pilot','gate':'pilot and repository rules'}[name])
        if name in ('plan','echo'):
            a.add_argument('--all',action='store_true')
            a.add_argument('--sample',type=int,default=0)
            a.add_argument('--seed',type=int,default=0)
        if name=='plan':
            a.add_argument('--mods',nargs=2,metavar=('A','B'))
            a.add_argument('--script',type=int,help='zero-based case index')
        else:
            a.add_argument('--jobs',type=int,default=4)
            source = a.add_mutually_exclusive_group()
            source.add_argument('--live',action='store_true')
            if name=='echo':
                source.add_argument('--plant',action='store_true')
                source.add_argument('--candidate',help='file of projected simulator checkpoints')
                a.add_argument('--out',help='new live evidence proposal')
            if name=='gate':
                a.add_argument('--release',action='store_true')
    return p

def main(argv):
    cmd = argv[0] if argv else None
    tail = argv[1:]
    if cmd in FORWARD or cmd=='raw-echo':
        if cmd=='lab' and not tail:
            return native('lab',TRANSFER,'--prove')
        return native('echo' if cmd=='raw-echo' else cmd,*tail)
    if cmd in PROGRAMS:
        if cmd=='ask' and len(tail)>=2:
            Path(tail[0]).mkdir(parents=True,exist_ok=True)
        with TemporaryDirectory(dir='/dev/shm') as tmp:
            exe = Path(tmp)/'cli'
            status = native('build', ROOT/'capsules'/('ask' if cmd=='ask' else 'wl'),exe)
            return status or sp.call([exe,OFFICIAL if cmd=='ask' else cmd,*tail])
    if cmd in ('eval','grade'):
        return sp.call([sys.executable,'-B',EVALS/('compare.py' if cmd=='eval' else 'review.py'),*tail])
    if cmd=='cycle':
        if tail:
            raise ValueError('cycle takes no arguments')
        return sp.call(['bash',CAP/'examples/storage/cycle.sh'])
    p = parser()
    if not argv:
        p.print_help()
        return 0
    a = p.parse_args(argv)
    if cmd=='doctor':
        return doctor(a.live)
    if cmd=='skills':
        return skills(a.name)
    if cmd=='archive':
        return report(*archive())
    if cmd=='inventory':
        result = inventory(a.mods)
        matched = not a.mods or any(d['common_inputs'] for d in result['comparison'].values())
        return report(result,0 if matched else 2)
    if cmd=='mods':
        if a.pair:
            if not a.live or a.calibrate:
                raise ValueError('custom experiments need --live and cannot certify calibration')
            return report(*modpair(a.jobs,a.pair,a.pin))
        if a.pin:
            raise ValueError('use --pin with --pair')
        return report(*judge_pair(a.jobs,a.calibrate,a.live))
    if cmd=='catalog':
        return report(CATALOG)
    if cmd=='plan':
        rows = selection(a.all,a.sample,a.seed)
        info = plan(rows,a.mods)
        if a.script is not None:
            if not 0<=a.script<len(rows) or a.mods:
                raise ValueError('choose a single vanilla script by index')
            sys.stdout.buffer.write(render(rows[a.script]))
            return 0
        return report(dict(info,obligations=assign(PROFILES['chest'])+(['compatibility'] if a.mods else [])))
    if cmd=='discover':
        items = discover(a.folder,load(a.contracts) if a.contracts else {})
        complete = items and not any(row['unknown_entity'] for row in items.values())
        return report(items,0 if complete else 2)
    if cmd=='persistence':
        return report(*persistence())
    with TemporaryDirectory(dir='/dev/shm') as tmp:
        binary = Path(tmp)/'chamber'
        code = native('build',ROOT/'capsules/chamber',binary)
        if code:
            return code
        slots = Path(tmp)/'slots'
        if cmd in ('session','check','gate','coverage'):
            code = native('build',ROOT/'capsules/slots',slots)
            if code:
                return code
        if cmd=='coverage':
            return report(*combined(binary,slots,load(a.full) if a.full else None))
        if cmd=='session':
            return report(*run_session(binary,slots,a.live))
        if cmd=='simulate':
            data = load(a.full) if a.full else None
            candidate = simulate(TRANSFER.parent,selection(full=bool(a.full)))
            if a.out:
                publish(a.out,candidate)
            return report(*evaluate(binary,candidate,data))
        if cmd=='assess':
            profile = PROFILES[a.profile] if a.profile in PROFILES else load(a.profile)
            if a.machine:
                machine = profile[a.machine]
                if machine['unknown_entity']:
                    raise ValueError('unknown entity, supply an explicit profile')
                profile = machine['profile']
            result = assess(binary,profile,load(a.observations))
            return report({'scope':'supplied observations','criteria':result},verdict(result.values()))
        if cmd=='propose':
            return proposal(binary,a.out)
        if cmd=='echo':
            rows = selection(a.all,a.sample,a.seed)
            if (a.out or a.all or a.sample) and not a.live:
                raise ValueError('extra cases and evidence export require --live')
            if a.plant:
                return report(*regression(binary))
            if a.candidate:
                return report(*evaluate(binary,load(a.candidate)))
            data = capture(a.jobs,rows) if a.live else None
            result,code = replay(binary,data,rows)
            if a.out and code==0:
                publish(a.out,data)
            return report(result,code)
        code = pilot(binary,slots,a.live,a.jobs)
        if code or cmd=='check':
            return code
        return native('repo',ROOT,*(['--release'] if a.release else []))

if __name__=='__main__':
    try:
        sys.exit(main(sys.argv[1:]))
    except (ValueError, KeyError, TypeError, IndexError, AttributeError, OSError, sp.SubprocessError) as e:
        print(f'unresolved: {e}',file=sys.stderr)
        sys.exit(2)
