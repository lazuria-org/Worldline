#!/bin/bash
# Live jobs and their inputs are staged privately. Offline gate needs only Capsule C and the saved reports.
set -euo pipefail
trap 'exit 2' ERR
here=$WL_TMP/oracle/profile
usage() {
  cat <<'END'
./wl profile build NEW_FOLDER
./wl profile observe|lab client|server --live NEW_FOLDER CASE [ROUNDS]
./wl profile gate REF_FOLDER original|loader TEST_FOLDER original|loader METRIC ALLOWANCE_PERCENT
./wl profile echo LAB_FOLDER original|loader BUDGET_US --live NEW_FOLDER [FIRST_TICK]
./wl profile search client|server original|loader BUDGET_US --live NEW_FOLDER FIRST_TICK CASE [CASE...]
./wl profile replay MOMENT_FOLDER --live NEW_FOLDER
./wl profile self [--jvm]
END
}
die() { echo "profile unresolved: $*" >&2; exit 2; }
side() { [[ $1 == original || $1 == loader ]] || die "unknown side"; }
compile() {
  clang -O2 -std=gnu11 -Wall -Wextra -Werror "$here/report.c" -o "$WL_TMP/report"
  "$CAPSULE_C/capc" build "$WL_ROOT/capsules/paired" "$WL_TMP/paired" >&2
  bash "$here/build.sh" "$here"
}
finish() (
  cd "$1"
  "$WL_TMP/report" "$(sha256sum input.script | cut -c1-64)" >summary.tmp
  mv summary.tmp summary.json
  cut -d '"' -f 8 1-on/pair.json > trace
  sha256sum "$here/report.c" | cut -c1-64 >analyzer
  (LC_ALL=C; export LC_ALL; find . -type f ! -name receipt -print0 | sort -z | xargs -0 sha256sum) >receipt
  test -s receipt
)
verify() (
  cd "$1"
  [[ -s receipt ]] || die "missing receipt"
  (LC_ALL=C; export LC_ALL; find . -type f ! -name receipt -print0 | sort -z | xargs -0 sha256sum) | cmp -s - receipt || die "incomplete or changed report"
  [[ $(sha256sum "$here/report.c" | cut -c1-64) == "$(cat analyzer)" ]] || die "different analyzer"
)
collect() {
  [[ $2 == client || $2 == server ]] || die domain
  [[ $4 =~ ^[a-z0-9-]+$ && $5 =~ ^([1-9]|1[0-2])$ ]] || die "case or rounds (1..12)"
  [[ ! -e $3 ]] || die "output already exists"
  compile
  echo "$1 $5" > "$WL_TMP/profile-request"
  local rc=0
  "$WL_TMP/oracle/run.sh" "$WL_TMP/paired" "$2" --live "$3" 1 "$4" || rc=$?
  if ((rc)); then
    if ((rc==1)); then echo "game traces disagree" >&2; exit 1; fi
    die "incomplete paired run"
  fi
  finish "$3"
}
gate() {
  local ref=$1 test=$3 metric=$5 tolerance=$6
  side "$2"; side "$4"
  [[ $metric =~ ^[a-z0-9_]+$ && $tolerance =~ ^(0|[1-9][0-9]{0,2}|1000)$ ]] || die "metric or allowance"
  verify "$ref"
  verify "$test"
  if [[ $2 == "$4" ]] && cmp -s "$ref/receipt" "$test/receipt"; then die "self comparison"; fi
  for file in runtime experiment input.script expected profile; do
    cmp -s "$ref/$file" "$test/$file" || die "different $file"
  done
  cmp -s "$ref/trace" "$test/trace" || die "different results"
  local rounds=0
  read -r _ _ _ rounds < "$ref/experiment"
  mapfile -t a < <(awk -v s="$2" -v m="$metric" '$1==s && $2==m {print $3}' "$ref/values.tsv")
  mapfile -t b < <(awk -v s="$4" -v m="$metric" '$1==s && $2==m {print $3}' "$test/values.tsv")
  local args=() rc=0
  [[ ${#a[@]} == "$((rounds*2))" && ${#b[@]} == "${#a[@]}" ]] || die "missing metric"
  for i in "${!a[@]}"; do args+=("${a[i]}" "${b[i]}"); done
  "$CAPSULE_C/capc" build "$WL_ROOT/capsules/latency" "$WL_TMP/latency" >&2
  "$WL_TMP/latency" "$tolerance" "${args[@]}" || rc=$?
  local verdict=unresolved
  if ((rc==0)); then verdict=pass; elif ((rc==1)); then verdict=fail; else rc=2; fi
  local IFS=,
  printf '{"verdict":"%s","metric":"%s","percent":%s,"reference":[%s],"candidate":[%s]}\n' "$verdict" "$metric" "$tolerance" "${a[*]}" "${b[*]}"
  exit "$rc"
}
source "$here/echo.sh"
case "${1:-help}" in
  help|-h|--help) usage ;;
  build)
    [[ $# == 2 ]] || die usage
    mkdir -m 700 -- "$2"
    bash "$here/build.sh" "$here"
    cp "$here"/{meter.so,phases.jar,marker.jar} "$2/" ;;
  observe|lab)
    [[ ($# == 5 || $# == 6) && $3 == --live ]] || die usage
    collect "$1" "$2" "$4" "$5" "${6:-2}"
    cat "$4/summary.json" ;;
  gate) [[ $# == 7 ]] || die usage; shift; gate "$@" ;;
  echo) [[ ($# == 6 || $# == 7) && $5 == --live ]] || die usage
    explore "$2" "$3" "$4" "$6" "${7:-1}" ;;
  search) [[ $# -ge 8 && $5 == --live ]] || die usage
    shift; search "$@" ;;
  replay) [[ $# == 4 && $3 == --live ]] || die usage; replay "$2" "$4" ;;
  self)
    [[ $# == 1 || ( $# == 2 && $2 == --jvm ) ]] || die usage
    source "$here/self.sh"
    if [[ $# == 2 ]]; then source "$here/jvm.sh"; fi ;;
  *) usage >&2; exit 2 ;;
esac
