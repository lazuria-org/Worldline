#!/bin/bash
# cover.sh CAPSULE FOLDER [HOW_MANY [SEED]]: finds situations for a judge.
# FOLDER holds one situation per file, those written by hand among them; an empty one starts with what the capsule keeps.
# Draws HOW_MANY more, adds to FOLDER the fewest that show decisions of the code nothing in it shows yet, asks the
# official server about all of FOLDER and keeps them as the capsule's cases.bin.
set -e
cd "$(dirname "$0")/../../.."
c=capsules/$1 folder=$2 drawn=$(mktemp -d /dev/shm/cover-XXXXXX)
trap 'rm -rf "$drawn"' EXIT
mkdir -p "$folder" "$drawn/s"
if [ -z "$(ls "$folder")" ] && [ -s "$c/cases.bin" ]; then
  python3 - "$c/cases.bin" "$folder" <<'P'
import struct, sys
b, at, rows = open(sys.argv[1], "rb").read(), 0, []
while at < len(b):
    n = struct.unpack_from("<I", b, at)[0]
    rows.append(b[at + 4:at + 4 + n])
    at += 4 + n
for i, s in enumerate(rows[1::2]):
    open("%s/kept%03d" % (sys.argv[2], i), "wb").write(s)
P
fi
keep() { # asks, and only then replaces what was kept
  [ ! -e "$c/cases.bin" ] || mv "$c/cases.bin" "$drawn/before"
  if ! ./capc moment "$c" --save "$c/cases.bin" "$folder"/* > "$drawn/log" 2>&1; then
    [ ! -e "$drawn/before" ] || mv "$drawn/before" "$c/cases.bin"
    grep -a "^[x?]" "$drawn/log" | head -5; exit 1
  fi
}
keep
python3 capsules/play/oracle/situations.py "$c" "${3:-300}" "${4:-1}" "$drawn/s"
./capc shape "$c" --with "$drawn"/s/* > "$drawn/shown" || true
grep "^  [>x]" "$drawn/shown" || { echo "nothing more to show"; exit 0; }
sed -n 's/^  > .*: //p' "$drawn/shown" | while read -r f; do cp "$f" "$folder/drawn-${4:-1}-$(basename "$f")"; done
keep
echo "$(ls "$folder" | wc -l) situations kept"
