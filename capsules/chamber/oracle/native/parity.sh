#!/bin/bash
# Compare the reviewed pre-migration command surface. Requires the two W2
# evidence roots for archive and doctor, plus the game and tool JDKs.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
cd "$here/../../../.."
export CAPSULE_C=$(realpath "${CAPSULE_C:-../capsule-c}")
work=$(mktemp -d /dev/shm/wl-parity.XXXXXXXX)
trap 'rm -rf -- "$work"' EXIT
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
  sed -E '/"artifacts": \{/,/\}/s/("(slots|transfer\+allowance|chamber|handoffs)": )"[a-f0-9]{64}"/\1"<implementation>"/;s|"[^"]*/skills/worldline-c-idiomatic/SKILL.md"|"<project-skill>"|' "$1"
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
