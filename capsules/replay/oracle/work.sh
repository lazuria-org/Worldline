#!/bin/bash
# Independent complete-process workload. Setup and validation stay outside the clock.
set -euo pipefail
if [[ $1 == prepare ]]; then
  printf '%s\n' check ../table I ../first ../last >argv
  printf 'a\t%s\nbb\t%s\n' "$(printf c|sha256sum|cut -c1-64)" "$(printf dd|sha256sum|cut -c1-64)" >table
  printf '\1\0\0\0I\1\0\0\0c\2\0\0\0dd' >first
  printf '\1\0\0\0I\2\0\0\0dd\1\0\0\0c' >last
  echo '{"questions":2,"runs":2,"matched":2,"different":0,"verdict":"pass"}' >expected
else
  [[ $1 == verify ]]
  for run in run-{0..40}; do
    [[ -f $run/result && $(<"$run/result") == "$(<expected)" ]]
  done
fi
