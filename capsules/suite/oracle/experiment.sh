#!/usr/bin/env bash
# Run a project's JVM driver against the packaged product. Never put the kit on its class path.
set -euo pipefail
kit=$(cd "$(dirname "$0")" && pwd)
if [[ $# == 2 && $1 =~ ^(chamber|reference|candidate)$ ]]; then
  exec timeout -k 5 120 "$driver_java" -Xms128m -Xmx512m -XX:ActiveProcessorCount=2 \
    -cp "$driver_cp" Experiment "$1" "$2" "$driver_case"
fi
[[ $# == 5 && $3 =~ ^(lab|chamber|profile)$ && $4 =~ ^[a-z0-9-]+$ && $5 =~ ^[0-9]{1,9}$ ]] ||
  { echo 'usage: experiment.sh JAR DRIVER_DIR lab|chamber|profile CASE SEED' >&2; exit 2; }
work=$(mktemp -d /dev/shm/experiment.XXXXXXXX)
trap 'rm -rf -- "$work"' EXIT
driver_java=${GAME_JDK:-$JAVA_HOME}/bin/java
driver_case=$4
mkdir -p build/playtest
report=$(mktemp -d "$PWD/build/playtest/$3-$4.XXXXXXXX")
echo "$report"
cp "$1" "$work/product.jar"
driver_cp=$work/classes:$work/product.jar
if [[ -n ${WL_REFERENCE_JAR:-} ]]; then driver_cp=$driver_cp:$WL_REFERENCE_JAR; fi
export driver_java driver_case driver_cp
identity() {
  "$driver_java" -version 2>&1
  sha256sum "$driver_java" "$1" "$2"/*.java "$kit/experiment" "$kit/experiment.sh"
  if [[ -n ${WL_REFERENCE_JAR:-} ]]; then sha256sum "$WL_REFERENCE_JAR"; fi
  echo "$3 $4 $5"
}
identity "$@" >"$report/identity"
"$JAVA_HOME/bin/javac" --release 8 -proc:none -Xlint:all,-options -Werror -encoding UTF-8 \
  -cp "$work/product.jar" -d "$work/classes" "$2"/*.java
cmp "$work/product.jar" "$1"
if [[ $3 == profile ]]; then
  export WL_METER=$report
  sha256sum "${WL_PROFILER:?set WL_PROFILER to meter.so}" >"$report/meter.sha256"
  timeout -k 5 120 "$driver_java" -agentpath:"$WL_PROFILER"=observe -Xms128m -Xmx512m \
    -XX:ActiveProcessorCount=2 -cp "$driver_cp" Experiment candidate "$5" "$4" > "$report/raw.tsv"
  test -s "$report/vm"
else
  "$kit/experiment" "$3" "$kit/experiment.sh" "$5" >"$report/raw.tsv" 2> >(tee "$report/summary" >&2)
fi
identity "$@" | cmp - "$report/identity"
printf 'complete\n' >"$report/status"
