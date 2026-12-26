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
timeout -k 10 360 "$JAVA_HOME/bin/java" -cp "$WL_PREP/runner" "$probe" "$1" "$2" "$run/out.trace"
mv out.trace "$out"
