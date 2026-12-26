"""A real official client, a local dedicated server and disposable save directories."""
import json
import os
from pathlib import Path
import socket
import subprocess as sp
from tempfile import TemporaryDirectory
import time

from criteria import check, PASS, FAIL, OPEN, verdict
from moments import HERE
from twins import Twins, digest, JAR

CLIENT = 'af1fa04b8006d3ef78c7e24f8de4aa56f439a74d7f314827529062d5bab6db4c'
LEGS = ('deposit','interrupt','withdraw','verify')
PROFILE = dict(material='4:0',budget=0)
JAVA_FLAGS = ['-XX:ActiveProcessorCount=1','-XX:+UseSerialGC','-Xmx1g','-Djava.awt.headless=true']
AVAILABLE = ('server','wire-sync','wire-launcher','wire-headless','wire-client')
COUNT = '4:8:0'

def fingerprint(steps):
    files = [steps/'runner/TwinJava.class', HERE/'ChamberClient.java', HERE/'ChamberServer.java']
    for name in AVAILABLE:
        found = sorted((steps/'classes'/name).rglob('*.class'))
        if not found:
            raise ValueError('build Worldline 2 clientstep first: '+name)
        files.extend(found)
    return digest(''.join(digest(path.read_bytes()) for path in files).encode())

def prepare(twins,temp):
    root = twins.root
    steps = root/'.worldline/clientstep'
    classes = steps/'classes'
    jars = root/'local/workspaces/b1.7.3/jars'
    tool = Path(os.environ['JAVA_HOME'])/'bin/java'
    tools = sp.check_output([tool,'-version'],stderr=sp.STDOUT,text=True).splitlines()[0]
    if '"21.' not in tools:
        raise ValueError('the wire preparation tool needs JDK 21')
    identity = dict(official=twins.identity['official'],server=JAR,client=CLIENT,
                    wire=fingerprint(steps),tools=tools,protocol=1)
    commands = {}
    asm = 'java.base/jdk.internal.org.objectweb.asm'
    for side,src,kind,entry in [('server','minecraft_server','all','server'),('client','minecraft','client','wire-client')]:
        original = jars/(src+'.jar')
        if digest(original.read_bytes())!=identity[side]:
            raise ValueError('wrong game archive: '+side)
        runtime = temp/(side+'.jar')
        sp.run([tool,'--add-exports',asm+'=ALL-UNNAMED','--add-exports',asm+'.tree=ALL-UNNAMED',
                '-cp',f'{steps}/runner:{classes}/wire-launcher','TwinJava','WireRewriter',kind,original,runtime],
               cwd=temp,check=True,timeout=90,stdout=sp.DEVNULL)
        main = 'Chamber'+side.capitalize()
        out = temp/side
        out.mkdir()
        cp = f'{out}:{classes}/{entry}:{classes}/wire-sync:{classes}/wire-headless:{runtime}'
        sp.run([twins.java.parent/'javac','-proc:none','-cp',cp,'-d',out,HERE/(main+'.java')],
               cwd=temp,check=True,timeout=35)
        commands[side] = [twins.java,*JAVA_FLAGS,'-cp',cp]
    return commands,identity

def ports():
    with socket.socket() as game, socket.socket() as control:
        for channel in (game,control):
            channel.bind(('127.0.0.1',0))
        return str(game.getsockname()[1]),str(control.getsockname()[1])

def launch(commands,world,phase):
    """All sockets are on loopback. Only processes started in this scratch world are managed."""
    port,step = ports()
    (world/'server.properties').write_text(f'server-ip=127.0.0.1\nserver-port={port}\nonline-mode=false\n'
        'allow-flight=true\nspawn-animals=false\nspawn-monsters=false\nview-distance=3\nallow-nether=true\nlevel-name=world\n')
    (world/'ops.txt').write_text('WirePlayer\n')
    points = world/'server.points'
    client = world/'client.points'
    for p in (points,client):
        p.unlink(missing_ok=True)
    with (world/'game.log').open('wb') as log:
        proc = sp.Popen(commands['server']+['ChamberServer',step,phase],cwd=world,stdout=log,stderr=sp.STDOUT)
        try:
            until = time.monotonic()+90
            while not (points.is_file() and points.stat().st_size):
                if proc.poll() is not None or time.monotonic()>=until:
                    raise ValueError('server not ready')
                time.sleep(.05)
            if phase=='interrupt':
                # Interrupt a fresh read of an already committed save before any player logs in.
                if proc.poll() is not None:
                    raise ValueError('restart already ended')
                proc.kill()
                if proc.wait(15)!=-9:
                    raise ValueError('restart was not interrupted')
            else:
                sp.run(commands['client']+['ChamberClient',step,port,phase],cwd=world,stdout=log,
                       stderr=sp.STDOUT,timeout=90,check=True)
                if proc.wait(40)!=0:
                    raise ValueError('server did not stop cleanly')
        except (ValueError,sp.SubprocessError) as error:
            detail=(world/'game.log').read_text(errors='replace')[-650:]
            raise ValueError(f'{phase}: {error}\n{detail}') from error
        finally:
            if proc.poll() is None:
                proc.kill()
                proc.wait(15)
    return {'server':points.read_text().splitlines(),
            'client':client.read_text().splitlines() if phase!='interrupt' else []}

def session(commands,temp):
    world = temp/'session'
    world.mkdir()
    with (world/'fixture.log').open('wb') as log:
        sp.run(commands['server']+['OfficialWireFixture',world],cwd=world,stdout=log,stderr=sp.STDOUT,
               check=True,timeout=120)
    result = {}
    for phase in LEGS:
        if not all((world/'world'/part).is_file() for part in ('level.dat','players/WirePlayer.dat')):
            raise ValueError('missing player or world save before '+phase)
        result[phase] = launch(commands,world,phase)
    return result

def capture_session():
    twins = Twins()
    with TemporaryDirectory(dir='/dev/shm',prefix='wl-session-') as work:
        temp = Path(work)
        commands,identity = prepare(twins,temp)
        evidence = session(commands,temp)
    if fingerprint(twins.root/'.worldline/clientstep')!=identity['wire'] or twins.fingerprint()!=twins.identity:
        raise ValueError('driver changed during session')
    return dict(identity=identity,legs=evidence)

def stacks(text,size=None):
    values = text.split(',')
    if size is not None and len(values)!=size:
        raise ValueError('wrong number of slots')
    for item in values:
        if item=='-':
            continue
        values3 = item.split(':')
        if len(values3)!=3 or not all(s.isascii() and s.isdecimal() for s in values3):
            raise ValueError('malformed stack')
        kind,count,meta = map(int,values3)
        if not 0 < kind <= 65535 or not 1<=count<=64 or meta>65535:
            raise ValueError('malformed stack fields')
    return values

def amount(slots):
    return sum(int(s.split(':')[1]) for s in slots if s.startswith('4:') and s.endswith(':0'))

def records(leg,phase):
    header,*rows = leg['server']
    label,tile,neighbor = header.split()
    if label!='start':
        raise ValueError('missing world load')
    start = stacks(tile,27),stacks(neighbor,27)
    if phase=='interrupt':
        if rows or leg['client']:
            raise ValueError('interruption was not before login')
        return start,{},{}
    timeline = {}
    for line in rows:
        tick,tile,actor,neighbor,drops = line.split()
        if not tick.isdecimal() or int(tick) in timeline or drops.split(',')[0]!='-':
            raise ValueError('malformed server point')
        timeline[int(tick)] = (stacks(tile,27),stacks(actor,41),stacks(neighbor,27),stacks(drops)[1:])
    expected = ['open']+([] if phase=='verify' else ['cursor','settled'])+['idle1','idle2','idle3']
    client = {}
    for line in leg['client']:
        label,tick,tile,actor = line.split()
        if label in client or int(tick) not in timeline:
            raise ValueError('missing same-tick peer observation')
        client[label] = (int(tick),stacks(tile,27),stacks(actor,41))
    times = [point[0] for point in client.values()]
    if list(client)!=expected or sorted(set(times))!=times or list(timeline)!=list(range(min(timeline),max(timeline)+1)):
        raise ValueError('missing or unordered checkpoints')
    return start,timeline,client

PIN = HERE/'inventory.evidence.json'

def receipt(first,second):
    """Keep one copy of repeated observations and two independent run digests."""
    hashes = [digest(json.dumps(run,sort_keys=True).encode()) for run in (first,second)]
    if first!=second:
        raise ValueError('wire repeats disagree: '+str(hashes))
    return {'session':first,'runs':hashes}

def verify_session(data):
    session = data['session']
    if data!=receipt(session,session):
        raise ValueError('missing or corrupted wire repeat')
    identity = session['identity']
    if (identity['client']!=CLIENT or identity['server']!=JAR or identity['protocol']!=1 or
            identity['official']!=json.loads((HERE/'chest.evidence.json').read_text())['identity']['official']
            or not identity['tools'].startswith('openjdk version "21.') or len(identity['wire'])!=64
            or set(session['legs'])!=set(LEGS)):
        raise ValueError('wrong inventory evidence scope')
    return session['legs']

def step(program,state,index,button='left'):
    if len(state)!=68:
        raise ValueError('expected 68 slots')
    out = sp.run([program,button,str(index),*state],timeout=5,capture_output=True,text=True)
    if out.returncode or out.stdout.count('\n')!=1:
        raise ValueError('inventory projection did not complete')
    return stacks(out.stdout.strip(),68)

def judge_session(binary,program,data):
    legs = verify_session(data)
    statuses = {name:[] for name in ('conservation','synchronization','persistence','isolation','recovery','stability','slots')}
    def compare(rule,**row):
        statuses[rule].append(check(binary,rule,PROFILE,row))
    def same(a,b):
        statuses['slots'].append(PASS if a==b else FAIL)
    sentinel = ['-']*26+['1:3:0']
    # The wire fixture gives the actor one stack in hotbar position 1. All other positions persist.
    saved = None
    ticks = 0
    observations = 0
    for phase in LEGS:
        start,timeline,client = records(legs[phase],phase)
        compare('isolation',neighbor_before=sentinel,neighbor_after=start[1])
        if phase=='interrupt':
            compare('recovery',committed=saved[:27],recovered=start[0])
            continue
        if saved is not None:
            compare('persistence',saved=saved[:27],restored=start[0],operation='restart')
        for tile,player,neighbor,drops in timeline.values():
            ticks += 1
            compare('conservation',material='4:0',before=8,stored=amount(tile),carried=amount(player[:40]),
                    cursor=amount(player[-1:]),ground=amount(drops))
            compare('isolation',neighbor_before=sentinel,neighbor_after=neighbor)
        idle = []
        for label,(tick,tile,player) in client.items():
            server = timeline[tick]
            actual = server[0]+server[1]
            compare('synchronization',server=actual,client=tile+player)
            observations += 1
            if label=='open':
                same(start[0],server[0])
                if phase=='deposit':
                    same(['-']*27,server[0])
                    same(COUNT,player[1])
                    expected = actual
                else:
                    compare('persistence',saved=saved,restored=actual,operation='restart')
                    if phase=='withdraw':
                        compare('recovery',committed=saved,recovered=actual)
                    expected = saved
            elif label in ('cursor','settled'):
                source,target = (28,0) if phase=='deposit' else (0,28)
                expected = step(program,expected,source if label=='cursor' else target)
            else:
                idle.append(len(server[3]))
            same(expected,actual)
        compare('stability',samples=idle)
        saved = expected
    results = {key:(PASS,FAIL,OPEN)[verdict(v)] for key,v in statuses.items()}
    return dict(scope='official client and server, inventory and visible chest, 4:0, restart and interrupted restore',
                ticks=ticks,checkpoints=observations,positions=68,criteria=results,
                stability='loaded dropped item entities at three idle points per leg, budget zero',
                receipt=data['runs'][0]),verdict(results.values())

def run_session(binary,program,live=False):
    pinned = json.loads(PIN.read_text())
    verify_session(pinned)
    observed = receipt(capture_session(),capture_session()) if live else pinned
    result,status = judge_session(binary,program,observed)
    result['mode'] = 'live' if live else 'pinned'
    if live and observed['session']['identity']!=pinned['session']['identity']:
        raise ValueError('wire identity changed, audit before comparison')
    if observed!=pinned:
        result['disagreement'] = 'wire evidence changed'
        status = 1
    return result,status
