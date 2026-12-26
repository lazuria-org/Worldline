#!/bin/bash
# ask.sh SITUATIONS ANSWERS [CAPSULE]: the official server's own World plays each situation. The blocks a situation may use are the
# PALETTE of the capsule's judge. WORLDLINE2 has the JAR in its local folder and GAME_JDK is the Java its evidence was sealed
# with. Exit code 3: they are not on this machine.
set -eu
jar=${WORLDLINE2:-}/local/workspaces/b1.7.3/jars/minecraft_server.jar
[ -f "$jar" ] && [ -x "${GAME_JDK:-}/bin/javac" ] || exit 3
here=$(cd "$(dirname "$0")" && pwd) w=$(mktemp -d /dev/shm/wl-tank-XXXXXX)
trap 'rm -rf "$w"' EXIT
palette=$(sed -n 's/^#define PALETTE "\(.*\)"$/\1/p' "${3:-$here/..}/judge.c")
"$GAME_JDK/bin/javac" -nowarn -XDignore.symbol.file -cp "$jar" -d "$w" "$here"/Tank*.java 2> "$w/log" || { cat "$w/log" >&2; exit 1; }
version=$("$GAME_JDK/bin/java" -version 2>&1 | sed -n 's/.*(build \([^)]*\)).*/\1/p' | head -1)
"$GAME_JDK/bin/java" -Xmx1g -Xss4m -XX:+UseSerialGC -Djava.awt.headless=true -cp "$w" Tank "$w" "$jar" "$palette" "$1" "$2" \
  "official server b1.7.3, jar $(sha256sum < "$jar" | cut -c1-16), Java $version, tank of $palette"
