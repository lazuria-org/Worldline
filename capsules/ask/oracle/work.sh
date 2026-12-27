#!/bin/bash
# Independent complete-process workload. Setup and validation stay outside the clock.
set -euo pipefail
if [[ $1 == prepare ]]; then
  printf sample >script
  pin=$(sha256sum <script |cut -c1-64)
  printf 'lockstep-trace 1\nscript %s\nend 3\n' "$pin" >trace
  hash=$(sha256sum <trace|cut -c1-64)
  printf '%s\n' ../driver . ../script >argv
  printf '%s\n' '#!/bin/bash' 'if [[ $# == 0 ]];then echo bench;else echo "$(<../trace)";fi' >driver
  chmod +x driver
  printf '+ %s ../script\n1 of 1 situations have an answer, 1 asked now, by bench\n' "$hash" >expected
else
  [[ $1 == verify ]]
  for run in run-{0..40}; do
    [[ -f $run/result && $(<"$run/result") == "$(<expected)" ]]
  done
fi
