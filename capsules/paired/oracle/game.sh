#!/bin/bash
# One invocation, one writable game directory. Prepared drivers stay read-only.
set -euo pipefail
out=$PWD/$3
run=$(mktemp -d "$WL_PREP/run-XXXXXX")
trap 'rm -rf -- "$run"' EXIT
cd "$run"
for i in local oracles loaders games evidence toolchains; do ln -s "$WORLDLINE2_EVIDENCE/$i"; done
if [[ ${WL_DOMAIN:-client} == server ]]; then
  mkdir -p .worldline/lockstep
  ln -s "$WL_PREP/.worldline/lockstep/classes" .worldline/lockstep/classes
  probe=ServerProbe
else
  probe=ClientProbe
  mkdir -p .worldline/clientstep
  ln -s "$WL_PREP/.worldline/clientstep/classes" .worldline/clientstep/classes
  ln -s "$WL_PREP/.worldline/clientstep/classes.stamp" .worldline/clientstep/classes.stamp
fi
cmd=("$JAVA_HOME/bin/java" -cp "$WL_PREP/runner" "$probe" "$1" "$2" "$run/out.trace")
if [[ -n ${WL_MEASURE:-} ]]; then
  export WL_METER="$WL_MEASURE/$3"
  mkdir "$WL_METER"
  agent="$WL_PREP/oracle/profile"
  export JAVA_TOOL_OPTIONS="-agentpath:$agent/meter.so=$WL_MODE"
  if [[ $WL_MODE == lab ]]; then
    export JAVA_TOOL_OPTIONS="$JAVA_TOOL_OPTIONS -javaagent:$agent/phases.jar"
    export JDK_JAVA_OPTIONS="--add-exports=java.base/jdk.internal.org.objectweb.asm=ALL-UNNAMED"
  fi
  if [[ $WL_DOMAIN == server ]]; then
    # TwinJava checks java -version separately. Send flags only to the actual proof JVM.
    export WL_SERVER_METER="$JAVA_TOOL_OPTIONS"
    unset JAVA_TOOL_OPTIONS JDK_JAVA_OPTIONS
  fi
  # The controller launches the game JVM. Exclude the controller from the native measurements.
  timeout -k 10 360 bash -c 'export WL_METER_PARENT=$BASHPID; exec "$@"' meter "${cmd[@]}" || {
    find "$run" -name '*.log' -exec tail -n 20 {} \; >&2
    exit 2
  }
else
  timeout -k 10 360 "${cmd[@]}" || {
    # keep what the failed run wrote: its folder goes away with this script
    mkdir -p "$WL_REPORT/failed/${3//\//-}"
    find "$run" -name '*.log' -exec cp --backup=numbered {} "$WL_REPORT/failed/${3//\//-}/" \;
    echo "logs of the failed run: $WL_REPORT/failed/${3//\//-}" >&2
    exit 2
  }
fi
mv out.trace "$out"
