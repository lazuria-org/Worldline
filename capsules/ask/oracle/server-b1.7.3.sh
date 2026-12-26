#!/bin/bash
# The official Beta 1.7.3 server, for `ask`: alone it says who it is, with a script it prints the trace.
# The driver that plays the script and writes the trace is still Worldline 2's. WORLDLINE2 is a checkout where
# `--server-lockstep` has run once, which builds the driver. GAME_JDK is the Java the evidence was sealed with.
# Another one gives other answers (40 of 118 cases with Java 21), so it is refused.
set -eu
jar=$WORLDLINE2/local/workspaces/b1.7.3/jars/minecraft_server.jar java=$GAME_JDK/bin/java
driver=$(ls -dt "$WORLDLINE2"/.worldline/lockstep/classes-* | head -1)
agent=$driver/lockstep-agent-r8.jar
flags=(-XX:+UseSerialGC -XX:ActiveProcessorCount=1 -XX:CICompilerCount=2 -Djava.awt.headless=true)
if [ $# = 0 ]; then
  sealed=$(sed -n 's/^canonical.version=\(temurin-\)\?//p' "$WORLDLINE2/toolchains/artifacts/game-jdk.properties") version=$("$java" -version 2>&1)
  grep -qF "build $sealed" <<< "$version" || { echo "this Java is not $sealed: $(head -1 <<< "$version")" >&2; exit 1; }
  made_of=$({ cat "$jar" "$0" "$agent"; echo "$version"; find "$driver"/{launcher,official} -type f | LC_ALL=C sort | xargs -d '\n' cat; } | sha256sum | cut -c1-64)
  echo "official server b1.7.3, Java $sealed, jar and driver $made_of"
  for left in /dev/shm/wl-server-*; do # of an adapter that was killed before it could clean
    owner=${left#/dev/shm/wl-server-} owner=${owner%%-*}
    if [ -O "$left" ] && ! [ -e "/proc/$owner" ]; then rm -rf "$left"; fi
  done
  exit
fi
script=$(realpath "$1") room=$(mktemp -d "/dev/shm/wl-server-$$-XXXXXX")
trap 'kill $! 2>/dev/null || :; wait || :; rm -rf "$room"' EXIT
trap 'exit 143' TERM INT
cd "$room"
printf 'lockstep-policy 1\nown %s\ngame %s\n' "$driver/official" "$jar" > lockstep.policy
memory=-Xmx1g light= # two things a script asks of the JVM and not of the game
if grep -qE '^ *low-memory +1 *$' "$script"; then memory=-Xmx448m; fi
if grep -qE '^ *observe-light-updates +1 *$' "$script"; then light=-Dlockstep.observeLight=true; fi
ticks=$(sed -n 's/^ticks //p' "$script")
timeout $((120 + ${ticks:-0} / 5)) "$java" "${flags[@]}" $memory $light "-javaagent:$agent=$room/lockstep.policy" \
  -cp "$driver/launcher" LockstepLauncher "$driver/official:$jar" OfficialLockstepMain "$script" "$room/trace" "$room" >&2 &
wait $!
cat "$room/trace"
