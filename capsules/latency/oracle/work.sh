#!/bin/bash
# Independent complete-process workload. Setup and validation stay outside the clock.
set -euo pipefail
if [[ $1 == prepare ]]; then
  printf '%s\n' 10 10 11 10 10 15 11 >argv
  : >expected
else
  [[ $1 == verify ]]
  for run in run-{0..40}; do
    [[ -f $run/result && $(<"$run/result") == "$(<expected)" ]]
  done
fi
