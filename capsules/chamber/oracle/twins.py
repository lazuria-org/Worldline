"""Local Java tools only. Each run uses a new server process and a new world."""
import hashlib
import os
from pathlib import Path
import subprocess as sp
from tempfile import TemporaryDirectory
from moments import HERE

ROOT = HERE.parents[2]
OFFICIAL = ROOT/'capsules/ask/oracle/server-b1.7.3.sh'
JAR = '033a127e4a25a60b038f15369c89305a3d53752242a1cff11ae964954e79ba4d'

def digest(data):
    return hashlib.sha256(data).hexdigest()

class Twins:
    def __init__(self):
        if not os.environ.get('WORLDLINE2') or not os.environ.get('GAME_JDK'):
            raise ValueError('set WORLDLINE2 (built b1.7.3 checkout) and GAME_JDK (game Java 8)')
        self.root = Path(os.environ['WORLDLINE2']).resolve()
        self.java = Path(os.environ['GAME_JDK']).resolve()/'bin/java'
        self.env = dict(os.environ, WORLDLINE2=str(self.root), GAME_JDK=str(self.java.parent.parent))
        if digest((self.root/'local/workspaces/b1.7.3/jars/minecraft_server.jar').read_bytes()) != JAR:
            raise ValueError('unexpected server JAR')
        self.driver = max((self.root/'.worldline/lockstep').glob('classes-*'), key=lambda p:p.stat().st_mtime_ns)
        self.identity = self.fingerprint()

    def fingerprint(self):
        official = sp.check_output(['bash', OFFICIAL], env=self.env, text=True, timeout=30).strip()
        h = hashlib.sha256()
        for part in ('mapped', 'mapped-r8', 'resources'):
            sub = self.driver/part
            if not sub.is_dir():
                raise ValueError(f'missing {sub}')
            for path in sorted(sub.rglob('*')):
                if path.is_file():
                    h.update(str(path.relative_to(self.driver)).encode()+b'\0'+hashlib.sha256(path.read_bytes()).digest())
        return {'official':official, 'mapped':h.hexdigest(), 'jar':JAR}

    def run(self, script, mapped):
        with TemporaryDirectory(dir='/dev/shm', prefix='wl-twin-') as d:
            tmp = Path(d)
            src, out = tmp/'case.script', tmp/'trace'
            src.write_bytes(script)
            if mapped:
                driver = self.driver
                policy = tmp/'lockstep.policy'
                policy.write_text(f"lockstep-policy 1\nown {driver}/mapped\ngame {driver}/mapped-r8\n")
                heap = '-Xmx448m' if b'low-memory 1' in script.splitlines() else '-Xmx1g'
                cmd = [self.java, heap, '-XX:+UseSerialGC', '-XX:ActiveProcessorCount=1',
                       '-XX:CICompilerCount=2', '-Djava.awt.headless=true',
                       f'-javaagent:{driver}/lockstep-agent-r8.jar={policy}', '-cp', driver/'launcher',
                       'LockstepLauncher', f'{driver}/mapped:{driver}/mapped-r8:{driver}/resources',
                       'MappedLockstepMain', src, out, tmp]
            else:
                cmd = ['bash', OFFICIAL, src]
            result = sp.run(cmd, capture_output=True, cwd=tmp, env=self.env, timeout=165)
            if result.returncode:
                raise ValueError(result.stderr.decode(errors='replace')[-650:])
            data = out.read_bytes() if mapped else result.stdout
            lines = data.splitlines()
            if len(lines) < 3 or lines[0] != b'lockstep-trace 2' or lines[1] != b'script '+digest(script).encode() or lines[-1] != f'end {len(lines)}'.encode():
                raise ValueError('wrong script or incomplete trace')
            return data
