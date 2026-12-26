#!/bin/bash
# ask.sh SITUATIONS ANSWERS: the block table of the official server. Exit code 3: its JAR or its Java is not on this machine.
set -eu
jar=${WORLDLINE2:-}/local/workspaces/b1.7.3/jars/minecraft_server.jar
[ -f "$jar" ] && [ -x "${GAME_JDK:-}/bin/javac" ] || exit 3
w=$(mktemp -d /dev/shm/wl-block-XXXXXX)
trap 'rm -rf "$w"' EXIT
"$GAME_JDK/bin/javac" -nowarn -cp "$jar" -d "$w" "$(dirname "$0")/BlockKinds.java"
"$GAME_JDK/bin/java" -Xmx256m -Djava.awt.headless=true -cp "$w:$jar" BlockKinds "$1" "$2" "official server b1.7.3, jar $(sha256sum < "$jar" | cut -c1-16)"
