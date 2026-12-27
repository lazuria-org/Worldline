#!/bin/bash
# Independent complete-process workload. Setup and validation stay outside the clock.
set -euo pipefail
if [[ $1 == prepare ]]; then
  printf '%s\n' ../moments ../answers ../one ../two >argv
  printf 'worldline-v1\tb1.7.3\tprobe-v1\na\t4\nab\t6\n' >moments
  pin=$(sha256sum <moments | cut -c1-64)
  printf 'script %s\na\t4\nab\t6\n' "$pin" >answers
  printf 'worldline-trace 1\nscript %s\na\t4\nab\t6\nend 5\n' "$pin" >one
  cp one two
  printf 'projection=probe-v1 cases=2 input=%s verdict=pass\n' "$pin" >expected
else
  [[ $1 == verify ]]
  for run in run-{0..40}; do
    [[ -f $run/result && $(<"$run/result") == "$(<expected)" ]]
  done
fi
