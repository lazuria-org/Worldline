#!/bin/bash
# Independent complete-process workload. Setup and validation stay outside the clock.
set -euo pipefail
if [[ $1 == prepare ]]; then
  for i in {0..67};do items+=(-);done
  items[66]=7:1:8
  items[0]=10:20:90
  printf '%s\n' right 0 "${items[@]}" >argv
  items[0]=10:10:90
  items[67]=10:10:90
  (IFS=,;echo "${items[*]}") >expected
else
  [[ $1 == verify ]]
  for run in run-{0..40}; do
    [[ -f $run/result && $(<"$run/result") == "$(<expected)" ]]
  done
fi
