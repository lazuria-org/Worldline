#!/bin/bash
# Each worker has private traces. Only disagreements keep trace bytes.
set -euo pipefail
name=$1
script=$2
cd "$WL_PREP/$name"
echo "$WL_DOMAIN $name" >&2
rc=0
"$WL_PREP/paired" "$WL_DOMAIN" "$WL_PREP/game.sh" "$PWD/$script.script" > row || rc=$?
if ((rc)); then
  cp -r "$PWD" "$WL_REPORT/$name"
  echo "$rc" > "$WL_REPORT/$name/status"
else
  cp row "$WL_REPORT/$name.json"
  rm a1 b1 b2 a2
fi
