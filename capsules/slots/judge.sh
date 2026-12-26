#!/bin/bash
set -eu
program=$1
judge() {
  local name=$1 button=$2 slot=$3 first=$4 hand=$5 after=$6 cursor=$7 i input=() want got rc=0
  for ((i=0; i<68; i++)); do input+=(-); done
  input[66]=7:1:8
  input[0]=$first
  input[67]=$hand
  got=$("$program" "$button" "$slot" "${input[@]}") || rc=$?
  if [ "$after" = invalid ]; then
    [ "$rc" = 2 ] && [ -z "$got" ] || { echo "x slots/$name invalid input returned $rc"; return; }
  else
    input[0]=$after
    input[67]=$cursor
    want=$(IFS=,; echo "${input[*]}")
    [ "$rc" = 0 ] && [ "$got" = "$want" ] || { echo "x slots/$name incorrect transition, status $rc"; return; }
  fi
  echo "+ slots/$name status $rc"
}
judge take left 0 4:9:0 - - 4:9:0
judge last left 62 4:9:0 - 4:9:0 -
judge digits right 0 10:20:90 - 10:10:90 10:10:90
judge delimiter left 0 4:2:: - invalid -
judge split right 0 4:9:1 - 4:4:1 4:5:1
judge place right 0 - 3:7:2 3:1:2 3:6:2
judge merge left 0 1:62:0 1:4:0 1:64:0 1:2:0
judge full right 0 1:64:0 1:4:0 1:64:0 1:4:0
judge swap left 0 65535:2:0 1:4:0 1:4:0 65535:2:0
judge meta left 0 1:1:65535 1:2:0 1:2:0 1:1:65535
judge armor left 63 - - invalid -
judge wrong wheel 0 - - invalid -
judge missing left '' - - invalid -
judge negative left -1 - - invalid -
judge trailing left 1x - - invalid -
judge badmeta left 0 1:1:x - invalid -
judge too-big left 0 1:1:65536 - invalid -
judge zero left 0 0:1:0 - invalid -
judge empty left 0 4:0:0 - invalid -
judge excess left 0 1:65:0 - invalid -
judge truncated left 0 1:2 - invalid -
judge bad-end left 0 1:2:3x - invalid -
rc=0
"$program" left 0 || rc=$?
if [ "$rc" = 2 ]; then echo '+ slots/short refused'; else echo 'x slots/short accepted'; fi
args=()
for ((i=0; i<68; i++)); do args+=(-); done
rc=0
"$program" left 0 "${args[@]}" > /dev/full || rc=$?
if [ "$rc" = 2 ]; then echo '+ output/lost refused'; else echo 'x output/lost accepted'; fi
