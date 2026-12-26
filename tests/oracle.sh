#!/bin/bash
# Worldline 2 judges the comparator: damaged pairs of real traces must give the same report, byte for byte.
# With CASES=FILE the pairs and the reports of Worldline 2 are also kept there, for the judge of `diff`.
# Usage: tests/oracle.sh WORLDLINE2 TRACE...   PAIRS (default 6000) and SEED may be set. JAVA_HOME names a JDK 21.
set -eu
here=$(cd "$(dirname "$0")/.." && pwd); old=$1; shift
w=$(mktemp -d /dev/shm/wl-oracle-XXXXXX); trap 'rm -rf "$w"' EXIT
n=${PAIRS:-6000}; mkdir "$w/pairs" "$w/classes"
python3 "$here/tests/damage.py" "$w/pairs" "$n" "${SEED:-1}" "$@" & p1=$!
sources=$(find "$old/platform" "$old/playtest" -path '*/src/main/java' -type d | paste -sd:)
"$JAVA_HOME/bin/javac" -nowarn -proc:none -d "$w/classes" -sourcepath "$sources" "$here/tests/DiffOracle.java" & p2=$!
${CC:-clang} -std=gnu11 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all "$here/capsules/base/base.c" "$here/capsules/diff/diff.c" "$here/tests/diff_batch.c" -o "$w/batch" & p3=$!
wait $p1; wait $p2; wait $p3
"$JAVA_HOME/bin/java" -cp "$w/classes" DiffOracle "$w/pairs" "$n" "$w/java" & p1=$!
"$w/batch" "$w/pairs" "$n" "$w/c" & p2=$!
wait $p1; wait $p2
[ -z "${CASES:-}" ] || python3 "$here/tests/keep_cases.py" "$w/pairs" "$n" "$w/java" "$CASES"
[ "$(grep -c '^# ' "$w/java")" = "$n" ] || { echo "x the oracle did not finish"; exit 1; }
if cmp -s "$w/java" "$w/c"; then echo "+ $n pairs, same report as Worldline 2 ($(grep -c '^status=DIVERGED' "$w/java") differ, $(grep -c '^status=MATCH' "$w/java") match, $(grep '^first.field' "$w/java" | sort -u | wc -l) different fields)"
else echo "x the reports part:"; i=$(diff "$w/java" "$w/c" | head -1 | grep -o '^[0-9]*'); p=$(head -"$i" "$w/java" | grep '^# ' | tail -1); echo "pair $p"; diff "$w/java" "$w/c" | head -12 | cut -c1-300; mkdir -p "$here/build"; cp "$w/pairs/${p#\# }".* "$here/build/"; exit 1; fi
