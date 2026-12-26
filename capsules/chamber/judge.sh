#!/bin/bash
set -eu
program=$1
check() {
  local id=$1 want=$2 status=0; shift 2
  "$program" "$@" || status=$?
  if [ "$status" = "$want" ]; then echo "+ balance/$id status $status"
  else echo "x balance/$id expected $want got $status"; fi
}
check transfer 0 5 0 0 1 2 1 1
check lost 1 5 0 0 0 3 0 1
check extra 1 5 0 0 0 5 1 0
check recipe 0 9 11 3 5 4 3 5
check zero 0 0 0 0 0 0 0 0
check wide 0 4294967295 4294967295 0 0 4294967295 0 4294967295
check missing 2 0 0 0 0 0 0
check extra-field 2 0 0 0 0 0 0 0 0
check overflow 2 4294967296 0 0 0 0 0 0
check empty 2 0 0 0 0 0 0 ''
check negative 2 0 0 0 0 0 -1 0
check junk 2 0 0 0 0 0 0 1a
