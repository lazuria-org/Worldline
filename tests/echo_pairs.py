"""Between echoes and DiffOracle: split SITUATIONS DIR prints how many; join REPORTS ANSWERS IDENTITY."""
import re, struct, sys
if sys.argv[1] == "split":
    data, at, n = open(sys.argv[2], "rb").read(), 0, 0
    while at < len(data):
        size = struct.unpack_from("<I", data, at)[0]
        expected, _, actual = data[at + 4 : at + 4 + size].partition(b"\0")
        for side, text in (("a", expected), ("b", actual)):
            with open(f"{sys.argv[3]}/{n}.{side}", "wb") as f: f.write(text)
        at, n = at + 4 + size, n + 1
    print(n)
else:
    reports = re.split(rb"^# \d+\n", open(sys.argv[2], "rb").read(), flags=re.M)[1:]
    with open(sys.argv[3], "wb") as f:
        for blob in [sys.argv[4].encode(), *reports]: f.write(struct.pack("<I", len(blob)) + blob)
