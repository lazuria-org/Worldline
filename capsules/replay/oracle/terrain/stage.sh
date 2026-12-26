#!/bin/bash
# stage.sh STAGE SITUATIONS ANSWERS: one stage of the official server's world generator. WORLDLINE2 has the JAR in its local
# folder and GAME_JDK is the Java its evidence was sealed with. Exit code 3: they are not on this machine.
set -eu
jar=${WORLDLINE2:-}/local/workspaces/b1.7.3/jars/minecraft_server.jar
[ -f "$jar" ] && [ -x "${GAME_JDK:-}/bin/javac" ] || exit 3
here=$(cd "$(dirname "$0")" && pwd) w=$(mktemp -d /dev/shm/wl-stage-XXXXXX)
trap 'rm -rf "$w"' EXIT
"$GAME_JDK/bin/javac" -nowarn -XDignore.symbol.file -cp "$jar" -d "$w" "$here/GameStages.java"
version=$("$GAME_JDK/bin/java" -version 2>&1 | sed -n 's/.*(build \([^)]*\)).*/\1/p' | head -1)
"$GAME_JDK/bin/java" -Xmx1g -XX:+UseSerialGC -Djava.awt.headless=true -cp "$w:$jar" GameStages "$1" "$2" "$3" \
  "official server b1.7.3, jar $(sha256sum < "$jar" | cut -c1-16), Java $version, stage $1"
