#!/bin/bash
set -eu
bin=$1
check() {
  local label=$1 want=$2 rc=0
  shift 2
  "$bin" "$@" || rc=$?
  if [[ $rc == "$want" ]]; then echo "+ latency/$label status $rc"
  else echo "x latency/$label expected $want got $rc"; fi
}
check exact 0 10 10 11 10 10 15 11
check faster 0 0 50 20 40 30 60 39
check zero 0 0 0 0 0 0 0 0
check nonzero 1 0 0 1 0 2 0 3
check boundary 1 10 10 12 10 13 10 14
check fraction 1 9 10 11 10 11 10 11
check noisy 2 10 10 13 11 10 10 13
check tight 2 0 15 12 10 12 20 12
check equal-high 2 0 15 19 10 20 20 20
check equal-low 2 0 10 10 12 11 13 14
check peak-first 2 0 10 15 10 8 10 5
check uneven 2 0 1 1 1 1 1 1 2
check short 2 0 1 1 1 1
check missing 2
check limit 0 1000 1 11 1 11 1 11
check tolerance 2 1001 1 10 1 10 1 10
check invalid 2 -1 1 2 1 2 1 2
check empty 2 '' 1 2 1 2 1 2
check negative 2 0 0 1 -1 2 0 3
check trailing 2 0 0 1 0 2 0 3:
check whitespace 2 0 ' 0' 1 0 2 0 3
check long 2 0 0 1 0 2 0 18446744073709551616
check high 2 0 1000000000000001 1 2 1 3 1
check max 0 0 1000000000000000 1000000000000000 1000000000000000 1000000000000000 1000000000000000 1000000000000000
check four 2 10 10 10 10 10 10 10 10 12
