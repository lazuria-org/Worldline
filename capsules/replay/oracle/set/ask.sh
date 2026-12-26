#!/bin/bash
# ask.sh SITUATIONS ANSWERS: the HashSet of the game's Java. Exit code 3: that Java is not on this machine.
set -eu
[ -x "${GAME_JDK:-}/bin/javac" ] || exit 3
w=$(mktemp -d /dev/shm/wl-set-XXXXXX)
trap 'rm -rf "$w"' EXIT
"$GAME_JDK/bin/javac" -nowarn -d "$w" "$(dirname "$0")/SetOrder.java"
"$GAME_JDK/bin/java" -Xmx256m -cp "$w" SetOrder "$1" "$2"
