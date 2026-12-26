"""Packs damaged pairs and Worldline 2's reports: length and bytes of expected, actual and report, per case."""
import re, struct, sys
pairs, count, reports, out = sys.argv[1], int(sys.argv[2]), sys.argv[3], sys.argv[4]
text = open(reports, "rb").read()
parts = re.split(rb"^# \d+\n", text, flags=re.M)[1:]
assert len(parts) == count
with open(out, "wb") as f:
    for i, report in enumerate(parts):
        for blob in (open(f"{pairs}/{i}.a", "rb").read(), open(f"{pairs}/{i}.b", "rb").read(), report):
            f.write(struct.pack("<I", len(blob)) + blob)
