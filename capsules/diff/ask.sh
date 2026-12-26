#!/bin/bash
# The oracle of `diff`: Worldline 2's own comparator. ask.sh SITUATIONS ANSWERS; WORLDLINE2 and JAVA_HOME say where it is.
# The first answer is the identity of who answered. Exit code 3: no oracle on this machine.
set -eu
[ -d "${WORLDLINE2:-}/platform" ] && [ -x "${JAVA_HOME:-}/bin/javac" ] || exit 3
here=$(cd "$(dirname "$0")/../.." && pwd); w=$(mktemp -d /dev/shm/wl-ask-XXXXXX); trap 'rm -rf "$w"' EXIT
mkdir "$w/pairs" "$w/classes"
python3 "$here/tests/echo_pairs.py" split "$1" "$w/pairs" > "$w/count"
sources=$(find "$WORLDLINE2/platform" "$WORLDLINE2/playtest" -path '*/src/main/java' -type d | paste -sd:)
"$JAVA_HOME/bin/javac" -nowarn -proc:none -d "$w/classes" -sourcepath "$sources" "$here/tests/DiffOracle.java"
"$JAVA_HOME/bin/java" -cp "$w/classes" DiffOracle "$w/pairs" "$(cat "$w/count")" "$w/said"
code=$(cd "$w/classes" && find . -name '*.class' | LC_ALL=C sort | xargs sha256sum | sha256sum | cut -c1-32)
python3 "$here/tests/echo_pairs.py" join "$w/said" "$2" "worldline-2 DomainTraceDiff, classes sha256 $code, java $(sed -n 's/^JAVA_VERSION="\(.*\)"/\1/p' "$JAVA_HOME/release")"
