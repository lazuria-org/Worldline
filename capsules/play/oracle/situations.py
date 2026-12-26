"""situations.py CAPSULE HOW_MANY SEED FOLDER: draws situations for `play` out of the PALETTE of a capsule's judge, one file each.

They are only questions. `capc moment capsules/X FOLDER/*` puts them to C and to the official server and shows where they differ,
and `--save` keeps them with the official answers. Most steps happen close together, because blocks far apart say nothing."""
import random
import re
import sys

capsule, many, seed, folder = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), sys.argv[4]
palette = re.search(r'^#define PALETTE "(.*)"', open(capsule + "/judge.c").read(), re.M).group(1).split()
blocks = [int(p.split(":")[0]) for p in palette]
kinds = [int(p.split(":")[1]) for p in palette]
FLOOR = {1, 2, 3, 4, 5, 24, 87}  # what a world stands on


def situation(r):
    centre = (r.randrange(16), r.randrange(8, 100), r.randrange(16))
    if r.random() < 0.15:
        centre = (r.choice([-32, -17, 0, 15, 47]), r.choice([1, 2, 125, 127]), r.choice([-32, 0, 47]))

    def near(far=4):
        return "%d %d %d" % tuple((c + r.randint(-far, far)) for c in centre)

    def block():
        i = r.randrange(len(blocks))
        return "%d %d" % (i, r.randrange(kinds[i]) if r.random() < 0.7 else 0)

    solid = [i for i, b in enumerate(blocks) if b in FLOOR] or [len(blocks) - 1]
    out = ["w%d %d" % (r.randrange(-99, 99), r.randrange(1 << 16))]
    if r.random() < 0.5:
        out.append("y%d %d %d %d %d" % (r.randrange(24000), r.randrange(2), r.randrange(300), r.randrange(2), r.randrange(300)))
    if r.random() < 0.85:
        out.append("f-32 0 -32 79 %d 79 %d 0" % (max(0, centre[1] - r.randint(1, 3)), r.choice(solid)))
    for _ in range(r.randrange(6)):
        out.append("f%s %d %d %d %s" % (near(), r.randrange(6), r.randrange(4), r.randrange(6), block()))
    out.append("l")
    for _ in range(r.choice([0, 0, 1, 1, 2])):
        out.append("a%s" % near(8))
    for _ in range(r.randint(2, 14)):
        step = r.choice("pppqqmuut")
        if step == "p":
            out.append("p%s %s" % (near(), block()))
        elif step == "q":
            out.append("q%s %d" % (near(), r.randrange(len(blocks))))
        elif step == "m":
            out.append("m%s %d" % (near(), r.randrange(16)))
        elif step == "u":
            out.append("u%s" % near(2))
        else:
            out.append("t%d" % r.choice([1, 2, 5, 11, 20]))
    out.append("t%d" % r.choice([1, 3, 12, 40]))
    return "".join(out)


for n in range(many):
    with open("%s/%05d" % (folder, n), "w") as f:
        f.write(situation(random.Random(seed * 1000003 + n)))
