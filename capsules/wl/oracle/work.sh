#!/bin/bash
# Independent complete-process workload. Setup and validation stay outside the clock.
set -euo pipefail
if [[ $1 == prepare ]]; then
  printf sample >script
  pin=$(sha256sum <script |cut -c1-64)
  printf 'lockstep-trace 1\nscript %s\nend 3\n' "$pin" >trace
  hash=$(sha256sum <trace|cut -c1-64)
  printf '%s\n' verify ../cases ../cases >argv
  mkdir cases
  for i in {1..64};do
    cp script "cases/$i.script"
    cp trace "cases/$i.trace"
    echo "$hash" >"cases/$i.sha256"
  done
  echo '64 of 64 cases match, 0 differ, 0 never judged' >expected
else
  [[ $1 == verify ]]
  for run in run-{0..40}; do
    [[ -f $run/result && $(<"$run/result") == "$(<expected)" ]]
  done
fi
