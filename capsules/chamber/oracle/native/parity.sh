#!/bin/bash
# Compare the reviewed pre-migration CLI against the private local archive.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
cd "$here/../../../.."
export CAPSULE_C=$(realpath "${CAPSULE_C:-../capsule-c}")
work=$(mktemp -d /dev/shm/wl-parity.XXXXXXXX)
trap 'rm -rf -- "$work"' EXIT
# The retired CLI only reads uncompressed traces. Give it a disposable view.
runtime=${WL_RUNTIME:-$HOME/.local/share/worldline/independent-3}
export WORLDLINE2="$runtime/game" WORLDLINE2_EVIDENCE="$work/fixture"
mkdir -p "$work/fixture/.worldline"
for item in "$runtime/archive"/*; do ln -s "$item" "$work/fixture/"; done
for side in clientstep lockstep; do
  dir="$work/fixture/.worldline/$side"
  mkdir "$dir"
  while IFS= read -r -d '' file; do
    relative=${file#"$runtime/archive/.worldline/$side/"}
    path="$dir/${relative%.gz}"
    mkdir -p "$(dirname "$path")"
    gzip -dc -- "$file" >"$path"
  done < <(find "$runtime/archive/.worldline/$side" -name '*.trace.gz' -print0)
done
mkdir "$work/previous"
git archive 2dd0048c03a50fb207550647a5492f5d52e3f229 | tar -x -C "$work/previous"
# Discovery fingerprints its input sources. Feed the retired Java inspector
# today's identical C inputs in a separate copy. Retain both original tools,
# all source hashes, the plan key and the complete output comparison.
cp -R "$work/previous" "$work/discovery"
for source in capsules/*/*.[ch]; do
  cp "$source" "$work/discovery/$source"
done
normalize() {
  # The bound native implementation changed. Never normalize inputs, game
  # fingerprints, observations, counterexamples, verdicts or exit status.
  sed -e "s|$work/fixture|$runtime/archive|g" -e 's/"WORLDLINE2_EVIDENCE":/"WL_ARCHIVE":/g;s/"WORLDLINE2":/"WL_GAME":/g' "$1" |
  sed -E '/"artifacts": \{/,/\}/s/("(slots|transfer\+allowance|chamber|handoffs)": )"[a-f0-9]{64}"/\1"<implementation>"/;s|"[^"]*/skills/worldline-c-idiomatic/SKILL.md"|"<project-skill>"|'
}
i=0
while read -r expected line; do
  read -ra cmd <<< "$line"
  a=0 b=0
  before="$work/previous/wl"
  if [[ $line == "compose --suggest" || $line == "compose --auto "* ]]; then
    before="$work/discovery/wl"
  fi
  "$before" "${cmd[@]}" >"$work/old" 2>"$work/err1" || a=$?
  ./wl "${cmd[@]}" >"$work/new" 2>"$work/err2" || b=$?
  printf '%d %s [%d,%d]\n' "$((++i))" "${cmd[*]}" "$a" "$b"
  if [[ $a != "$b" || $a != "$expected" ]] || ! diff -u <(normalize "$work/old") <(normalize "$work/new"); then
    cat "$work/err1" "$work/err2" >&2
    exit 1
  fi
done <"$here/commands.txt"
[[ $i == 45 ]]
