#!/bin/bash
# Bootstrap W2's compiled proof drivers in a disposable workspace.
set -euo pipefail
trap 'exit 2' ERR
if [[ $# -lt 4 || $# -gt 6 || $3 != --live || ! $2 =~ ^(client|server)$ || ! ${5:-1} =~ ^[1-8]$ ]]; then
  echo "usage: ./wl baseline client|server --live NEW_FOLDER [JOBS [CASE]]" >&2
  exit 2
fi
unset WL_SERVER_METER WL_MEASURE WL_METER WL_METER_PARENT WL_MODE
unset WORLDLINE_TWIN_JAVA WORLDLINE_GAME_JAVA JAVA_TOOL_OPTIONS _JAVA_OPTIONS JDK_JAVA_OPTIONS
unset CLIENTSTEP_COVERAGE CLIENTSTEP_COLLECT WORLDLINE_LOCKSTEP_COLLECT WORLDLINE_JVM_DEFAULT_FLAGS
here=$(cd "$(dirname "$0")" && pwd)
export WORLDLINE2_EVIDENCE=$(realpath "${WORLDLINE2_EVIDENCE:?}")
export WL_DOMAIN=$2 WL_PREP=$(dirname "$(realpath "$1")")
jobs=${5:-1}
mkdir -m 700 -- "$4"
export WL_REPORT=$(realpath "$4")
cp "$here"/{batch,game}.sh "$WL_PREP/"
cd "$WL_PREP"
base=$WORLDLINE2_EVIDENCE
for i in local oracles loaders games evidence toolchains; do ln -s "$base/$i"; done
pin=evidence/b1.7.3/lazuli-loader/$2-simulation/PIN
if [[ $2 == client ]]; then
  probe=ClientProbe
  expected=d72769ef5e2a9b7bdced74661f519a2e6d75ccd54d356070653e07334099b313
  src=$base/.worldline/clientstep
  mkdir -p .worldline/clientstep/classes
  cp -rL "$src/runner" .
  cp -rL "$src/classes/"{headless,launcher,official} .worldline/clientstep/classes
  cp "$src/classes.stamp" .worldline/clientstep/
  jdk=$JAVA_HOME
else
  probe=ServerProbe
  expected=958b61cbc9c54a896a528a45f1fdd8e8c8b05512d124d43b6725545d68bc68ce
  export WORLDLINE_TWIN_JAVA=${GAME_JDK:?}
  src=("$base"/.worldline/lockstep/classes-*)
  [[ ${#src[@]} == 1 && -d ${src[0]} ]] || { echo 'need exactly one prepared lockstep build' >&2; exit 2; }
  mkdir -p .worldline/lockstep
  cp -rL "${src[0]}" .worldline/lockstep/classes
  cp -rL "$base/.worldline/gate/classes" runner
  jdk=$GAME_JDK
fi
echo "$expected  $pin" | sha256sum -c - >&2
if [[ -n ${WL_LOADER:-} ]]; then source "$here/loader.sh"; fi
while read -r name key digest; do
  [[ -z ${6:-} || $6 == "$name" ]] || continue
  mkdir "$name"
  cp "evidence/b1.7.3/vanilla/$2-simulation/$key.script" "$name/"
  echo "$digest  $name/$key.script" | sha256sum --status -c -
  echo "$name $key" >> cases
done < "$here/$WL_DOMAIN.tsv"
[[ -s cases ]] || { echo 'unknown case' >&2; exit 2; }
mkdir profile-source profile-classes
cp "$here/$probe.java" profile-source/
"$WL_SOURCE/wl" playtest bake probe profile-source profile-classes runner
cp -R profile-classes/. runner/
"$JAVA_HOME/bin/java" -cp runner "$probe" prepare > "$WL_REPORT/profile"
{
  echo "jobs $jobs"
  if [[ -n ${WL_LOADER:-} ]]; then echo "loader $loader_sha ${WL_LOADER##*/}"; fi
  grep -m1 'model name' /proc/cpuinfo
  grep Cpus_allowed_list /proc/self/status
  "$JAVA_HOME/bin/java" -version 2>&1
  cat cases
} >> "$WL_REPORT/profile"
identity() {
  (cd "$here" && sha256sum run.sh loader.sh "$WL_DOMAIN.tsv" "$probe.java")
  sha256sum paired batch.sh game.sh "$pin" "$jdk/release" "$jdk/bin/java" "$JAVA_HOME/release"
  sha256sum "$JAVA_HOME/bin/java" "$JAVA_HOME/lib/server/libjvm.so"
  if [[ $WL_DOMAIN == server ]]; then sha256sum "$jdk/jre/lib/amd64/server/libjvm.so"; fi
  find runner .worldline -type f -print0 | LC_ALL=C sort -z | xargs -0 sha256sum
}
if [[ -f profile-request ]]; then
  source "$here/profile/collect.sh"
  exit 0
fi
identity > "$WL_REPORT/identity"
xargs -n 2 -P "$jobs" ./batch.sh < cases
identity | cmp - "$WL_REPORT/identity"
status=0
while read -r name key; do
  if [[ -f $WL_REPORT/$name/status ]]; then
    rc=$(cat "$WL_REPORT/$name/status")
    if [[ $rc == 1 ]]; then status=1; elif [[ $status == 0 ]]; then status=2; fi
  else
    test -s "$WL_REPORT/$name.json"
  fi
done < cases
printf '%s cases, status %d\n' "$(wc -l < cases)" "$status" | tee "$WL_REPORT/summary"
exit "$status"
