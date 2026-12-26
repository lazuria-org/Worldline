"""Pairs of traces, one side damaged: damage.py OUT COUNT SEED TRACE...
First every kind of line with every one of its fields changed, dropped and repeated; then random damage."""
import random, re, sys
out, count, seed, paths = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), sys.argv[4:]
r = random.Random(seed)
LENGTHS = [0, 1, 5, 40] if "SHORT" in __import__("os").environ else [0, 1, 5, 40, 300]
sources = []
for p in paths:
    with open(p, encoding="ascii", newline="") as f:
        sources.append(f.read(3_000_000).split("\n")[:-1])

def tag(line): return line.split(" ", 1)[0]
places = [{} for _ in sources]
for lines, where in zip(sources, places):
    for i, line in enumerate(lines): where.setdefault(tag(line), []).append(i)

def piece():
    k = r.randrange(len(sources))
    lines = sources[k]
    head = lines[: r.choice([0, 3, 8])]
    # half of the time near a line of a kind chosen evenly, so rare kinds are damaged too
    at = max(0, r.choice(places[k][r.choice(sorted(places[k]))]) - r.randrange(3)) if r.random() < 0.5 else r.randrange(len(lines))
    out = head + (["t 1 a=b"] if r.random() < 0.3 else []) + lines[at : at + r.choice(LENGTHS)]
    if r.random() < 0.05: out.insert(r.randrange(len(out) + 1), r.choice(["", " ", "\t"]))
    return out

def token(line):
    parts = re.split(r"(\s+)", line)
    i = r.randrange(len(parts))
    kind = r.randrange(10)
    pairs = [p for p in parts if "=" in p[1:]]
    if kind == 9 and pairs:  # the same key twice, with another value
        parts.insert(r.randrange(len(parts) + 1), " " + r.choice(pairs).split("=")[0] + "=" + r.choice(["1", "0", ""]) + " ")
        return "".join(parts)
    if kind == 0: parts[i] = ""
    elif kind == 1: parts[i] = parts[i] + r.choice(["0", "=", "x=1", " ", "-"])
    elif kind == 2: parts[i] = r.choice(["-", "t", "setup", "b", "e", "p", "w", "d", "h", "end", "=", "=1", "a=", "time=1", "-5", "<EOF>"])
    elif kind == 3: parts.insert(i, r.choice([" ", "  ", "\t", "\x0b", "\x0c", " x=1 ", " time=9 time=8 "]))
    elif kind == 4: parts[i] = parts[i][::-1]
    elif kind == 5: j = r.randrange(len(parts)); parts[i], parts[j] = parts[j], parts[i]
    elif kind == 6: parts.append(r.choice([" ", "  extra", " k=v", "\t"]))
    elif kind == 7: parts = parts[:i]
    else: parts.insert(0, r.choice([" ", "\t", "  "]))
    return "".join(parts)

def damage(lines):
    lines = list(lines)
    keyed = [i for i, line in enumerate(lines) if line[:2] in ("t ", "p ", "d ", "w ", "se") or line[:2] in ("h ", "b ", "e ")]
    for _ in range(r.choice([0, 1, 1, 1, 2, 5, 40])):
        i = r.randrange(len(lines) + 1)
        if keyed and r.random() < 0.3: i = min(r.choice(keyed), len(lines))
        k = r.randrange(8)
        if k <= 3 and i < len(lines): lines[i] = token(lines[i])
        elif k == 4 and i < len(lines): del lines[i]
        elif k == 5: lines.insert(i, r.choice(["", " ", "t 7", "t  7", "t \t8 a=1", "t x", "t -", "t", "setup", "setup a=1", "w -1 time=3", "junk"]))
        elif k == 6 and i < len(lines): lines.insert(i, lines[i])
        elif k == 7: lines = lines[:i]
    for i, line in enumerate(lines):  # blank against another blank
        if not line.strip() and r.random() < 0.5: lines[i] = r.choice(["", " ", "  ", "\t"])
    return lines

def sweep():
    for lines, where in zip(sources, places):
        for kind in sorted(where):
            line = lines[where[kind][len(where[kind]) // 2]]
            words = line.split(" ")
            opens = [] if kind in ("t", "setup") or where[kind][0] < 5 else ["setup a=1"] if kind == "h" else ["t 3 a=b"]
            changed = [words[:i] + [w + "1"] + words[i + 1 :] for i, w in enumerate(words)]
            changed += [words[:i] + [w.split("=")[0] + "=?"] + words[i + 1 :] for i, w in enumerate(words) if "=" in w]
            changed += [words[:-1], words + ["more"], words + ["k=v"], words[:1], words[:2], []]
            for other in changed:
                pair = opens + [line], opens + [" ".join(other)]
                yield pair
                yield pair[::-1]

planned = sweep()
for n in range(count):
    swept = next(planned, None)
    if swept: a, b = swept
    else:
        a = piece()
        b = damage(a) if r.random() < 0.95 else piece()
    if r.random() < 0.5: a, b = b, a
    for side, lines in (("a", a), ("b", b)):
        end = r.choice(["\n"] * 12 + ["\r\n", "\r"])
        with open(f"{out}/{n}.{side}", "w", encoding="ascii", newline="") as f:
            f.write(end.join(lines) + r.choice([end, end, end, end, "", end + end]))
