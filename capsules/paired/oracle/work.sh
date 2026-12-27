#!/bin/bash
# Independent complete-process workload. Setup and validation stay outside the clock.
set -euo pipefail
if [[ $1 == prepare ]]; then
  printf sample >script
  pin=$(sha256sum <script |cut -c1-64)
  printf 'lockstep-trace 1\nscript %s\nend 3\n' "$pin" >trace
  hash=$(sha256sum <trace|cut -c1-64)
  printf '%s\n' server ../driver ../script >argv
  printf '%s\n' '#!/bin/bash' 'echo "$(<../trace)" >"$3"' >driver
  chmod +x driver
  printf '{"script":"%s","original":"%s","loader":"%s",' "$pin" "$hash" "$hash" >expected
else
  [[ $1 == verify ]]
  for run in run-{0..40}; do
    [[ -f $run/result && $(<"$run/result") == "$(<expected)"*'"verdict":"pass"}' ]]
  done
fi
