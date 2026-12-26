"""Play a restricted inventory projection with Capsule C's storage kernel in a child.
This process sees the input plan only. It never reads reference checkpoints."""
import ctypes as ct
import json
from pathlib import Path
import subprocess as sp
import sys
from tempfile import TemporaryDirectory

from moments import CHEST, render
from twins import digest

class Stacks(ct.Structure):
    _fields_ = [('stock',ct.c_uint),('held',ct.c_uint)]

def project(row,transfer):
    # All slots initially empty except the supplied stack. Clicks are full stack transfers.
    count = 2 if row['interaction']=='contend' else 1
    hands = [[CHEST['items'],0]] + [[0,0] for _ in range(count-1)]
    chest = 0
    points = []
    def observe():
        view = hands[:1] if len(points)<3 else hands
        points.append([hand[:] for hand in view])
    def move(stock,held):
        if not (0<=stock<=64 and 0<=held<=64):
            raise ValueError('outside transfer contract')
        result = transfer(stock,held,64)
        return result.stock,result.held
    observe()
    hands[0][:] = move(*hands[0])
    observe()
    hands[0][1],chest = move(hands[0][1],chest)
    observe()
    # Opening the same slot makes the stock accessible. This models no disk or network I/O.
    observe()
    for hand in hands:
        chest,hand[1] = move(chest,hand[1])
    observe()
    for hand in hands:
        hand[1],hand[0] = move(hand[1],hand[0])
    observe()
    chest,hands[0][1] = move(chest,hands[0][1])
    observe()
    return dict(axes=row,script=digest(render(row)),observations=points)

def simulate(folder,rows):
    sources = [folder/name/(name+'.c') for name in ('transfer','allowance')]
    with TemporaryDirectory(dir='/dev/shm') as work:
        so = Path(work)/'storage.so'
        sp.run(['clang','-std=c11','-Wall','-Wextra','-Werror','-O2','-shared','-fPIC',*sources,'-o',so],
               check=True,timeout=20)
        return json.loads(sp.check_output([sys.executable,'-B',__file__,so],input=json.dumps(rows),
                                          text=True,timeout=10,cwd=work))

if __name__=='__main__':
    transfer = ct.CDLL(sys.argv[1]).transfer
    transfer.argtypes = (ct.c_uint,ct.c_uint,ct.c_uint)
    transfer.restype = Stacks
    cases = [project(row,transfer) for row in json.load(sys.stdin)]
    print(json.dumps(dict(schema=1,game=CHEST['game'],variant=CHEST['variant'],cases=cases)))
