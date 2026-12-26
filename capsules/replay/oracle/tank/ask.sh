#!/bin/bash
# Play the supplied scripts on the official server. The suite pins the palette and runtime.
set -eu
jar=${WORLDLINE2:-}/local/workspaces/b1.7.3/jars/minecraft_server.jar
[ -f "$jar" ] && [ -x "${GAME_JDK:-}/bin/javac" ] || exit 3
here=$(cd "$(dirname "$0")" && pwd) w=$(mktemp -d /dev/shm/wl-tank-XXXXXX)
trap 'rm -rf "$w"' EXIT
palette=$(cat "${3:-$here/palette}")
"$GAME_JDK/bin/javac" -nowarn -XDignore.symbol.file -cp "$jar" -d "$w" "$here"/Tank*.java 2> "$w/log" || { cat "$w/log" >&2; exit 1; }
version=$("$GAME_JDK/bin/java" -version 2>&1 | sed -n 's/.*(build \([^)]*\)).*/\1/p' | head -1)
"$GAME_JDK/bin/java" -Xmx1g -Xss4m -XX:+UseSerialGC -Djava.awt.headless=true -cp "$w" Tank "$w" "$jar" "$palette" "$1" "$2" \
  "official server b1.7.3, jar $(sha256sum < "$jar" | cut -c1-16), Java $version, tank of $palette"
