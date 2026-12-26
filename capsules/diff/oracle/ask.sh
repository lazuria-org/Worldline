#!/bin/bash
# ask.sh SITUATIONS ANSWERS: Worldline 2's own comparator. WORLDLINE2 and JAVA_HOME (a JDK 21) say where it is.
# The first answer is the identity of who answered. Exit code 3: there is no oracle on this machine.
set -eu
[ -d "${WORLDLINE2:-}/platform" ] && [ -x "${JAVA_HOME:-}/bin/javac" ] || exit 3
here=$(cd "$(dirname "$0")" && pwd); w=$(mktemp -d /dev/shm/wl-ask-XXXXXX); trap 'rm -rf "$w"' EXIT
sources=$(find "$WORLDLINE2/platform" "$WORLDLINE2/playtest" -path '*/src/main/java' -type d | paste -sd:)
"$JAVA_HOME/bin/javac" -nowarn -proc:none -d "$w" -sourcepath "$sources" "$here/DiffOracle.java"
code=$(cd "$w" && find . -name '*.class' | LC_ALL=C sort | xargs sha256sum | sha256sum | cut -c1-32)
"$JAVA_HOME/bin/java" -cp "$w" DiffOracle "$1" "$2" "worldline-2 DomainTraceDiff, classes sha256 $code"
