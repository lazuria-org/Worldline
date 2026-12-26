#!/bin/bash
# Both SHA-256 paths against the system's sha256sum, for every length around the block limits and some large ones.
set -eu
here=$(cd "$(dirname "$0")/.." && pwd); w=$(mktemp -d /dev/shm/wl-sha-XXXXXX); trap 'rm -rf "$w"' EXIT
cat > "$w/t.c" <<'C'
#include "capsules/sha256/capsule.h"
#include <stdio.h>
int main(int n, char **v) { for (int i = 1; i < n; i++) { file f = file_map(v[i]); if (!f.ok) return 2; printf("%s %s %s\n", sha256(f.text).hex, sha256_portable(f.text).hex, v[i]); } }
C
clang -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -I"$here" "$w/t.c" "$here/capsules/sha256/sha256.c" "$here/capsules/base/base.c" -o "$w/t"
head -c 3000000 /dev/urandom > "$w/r"; for i in $(seq 0 260) 4095 4096 65537 2999999; do head -c "$i" "$w/r" > "$w/$i.bin"; done
"$w/t" "$w"/*.bin > "$w/ours"; sha256sum "$w"/*.bin | awk '{print $1, $1, $2}' > "$w/theirs"
cmp "$w/ours" "$w/theirs" && echo "+ sha256: $(wc -l < "$w/ours") lengths, both paths equal sha256sum"
