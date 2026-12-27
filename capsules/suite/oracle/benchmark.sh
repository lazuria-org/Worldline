#!/bin/bash
# Isolated Playtest 0.3.1 vs SDK comparison. Time includes a fresh runner JVM.
# Test verdicts, filters, compile invalidation and concurrent publication too.
set -euo pipefail
kit=$(realpath "${WORLDLINE_SDK:?point WORLDLINE_SDK to the installed kit}")
aero=$(realpath "${1:?supply the Aero checkout}")
runner=${PLAYTEST_HOME:-$HOME/.local/share/playtest/0.3.1}/worldline-test-runner-0.3.1.jar
native=("$kit/playtest" test)
direct=("$JAVA_HOME/bin/java" -cp "$runner" worldline.cli.SpecRun test)
work=$(mktemp -d /dev/shm/playtest-trial.XXXXXXXX)
trap 'rm -rf -- "$work"' EXIT
export TMPDIR=$work WORLDLINE_CACHE=$work/bytecode
unset WL_NO_BAKE
cd "$work"
mkdir -p projects/one
cd projects/one
cp -R "$aero"/{aero,playtest.toml,src} .
./aero build
sha256sum build/aero.jar > "$work/product"
cp -R . ../two
run() {
  local expected=$1 leg=$2 code=0
  shift 2
  /usr/bin/time -a -o "$work/stat" -f "$leg %e %M %O" "$@" >"$work/out" 2>&1 || code=$?
  if [[ $code != "$expected" ]];then cat "$work/out"; exit 1; fi
  for f in report.json report.html junit.xml;do test -s "build/playtest/$f";done
  sed -E 's/"durationMillis":[0-9]+/"durationMillis":0/g' build/playtest/report.json >"$work/$leg"
}
compare() {
  run "$1" reference "${direct[@]}" "${@:2}"
  run "$1" candidate "${native[@]}" "${@:2}"
  diff -u "$work/reference" "$work/candidate"
}
run 0 old-first "${direct[@]}"
run 0 new-first "${native[@]}"
diff -u "$work/old-first" "$work/new-first"
for i in {1..7};do
  if (( i % 2 ));then
    run 0 old "${direct[@]}"
    run 0 new "${native[@]}"
  else
    run 0 new "${native[@]}"
    run 0 old "${direct[@]}"
  fi
  diff -u "$work/old" "$work/new"
done
echo "Playtest elapsed_s peak_process_KiB filesystem_outputs"
cat "$work/stat"
for leg in old new; do
  echo "$leg medians"
  for column in 2 3 4;do
    awk -v k="$leg" -v c="$column" '$1==k {print $c}' "$work/stat" |sort -n|sed -n '4p'
  done
done
du -sb "$WORLDLINE_CACHE" build/playtest
compare 0 --name=phase
export WL_CACHE_LOG=1 WORLDLINE_CACHE=$work/concurrent
"$kit/playtest" batch 2 --under "$work/projects" --report "$work/results.json" >"$work/batch" 2>&1 || { cat "$work/batch";exit 1; }
[[ $(grep -c 'bytecode miss spec' "$work/batch") == 1 && $(grep -c 'bytecode hit spec' "$work/batch") == 1 ]]
[[ $(grep -c '"exit": 0' "$work/results.json") == 3 ]]
sha256sum -c "$work/product"
sed -i 's/toEqual(4.5f)/toEqual(4.25f)/' src/playtest/java/aero/PistonSpec.java
compare 1
rc=0
"$kit/playtest" batch 2 . ../two --report "$work/failed.json" >"$work/bad" 2>&1 || rc=$?
[[ $rc == 1 && $(grep -c '"exit": 1' "$work/failed.json") == 2 ]]
for file in "$WORLDLINE_CACHE"/*/classes/aero/PistonSpec.class; do
  echo damage >> "$file"
done
rc=0
"${native[@]}" >"$work/corrupt" 2>&1 || rc=$?
[[ $rc == 101 ]] && grep -q 'invalid bytecode' "$work/corrupt" || { cat "$work/corrupt";exit 1; }
echo 'Playtest parity, filtering, one producer, invalidation, failing batch and corrupt cache passed'
