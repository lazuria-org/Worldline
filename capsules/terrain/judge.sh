#!/bin/bash
# judge.sh PROGRAM FOLDER: the hashes are the official server's, asked with `stage.sh terrain` of capsules/ground.
terrain=$1; cd "$2" || exit 2
is() { # criterion, expected code, expected output, arguments
  local id=$1 code=$2 want=$3; shift 3
  local out; out=$("$terrain" "$@" 2>&1); local got=$?
  if [ $got = "$code" ] && [ "$out" = "$want" ]; then echo "+ $id exit code $code"; else echo "x $id $*: exit code $got, expected $code: $(head -1 <<< "$out")"; fi
}
is chunks/square 0 "h -1 -1 8e46deda15875013
h -1 0 0671ebe9ec68c950
h -1 1 73ff0a617c663d3d
h 0 -1 e93afa6b22f2f606
h 0 0 a42131c39070a951
h 0 1 3bc11dbc03f0d259
h 1 -1 e2f089b030865f7a
h 1 0 f62b65ad48d4ea90
h 1 1 8d5895bc43ce99de" 17320110707 -1 -1 3
is chunks/far 0 "h 999999 -999999 48d993d12f873982" -1 999999 -999999 1
usage="wl: usage: terrain SEED X Z SIDE" far="wl: X and Z go to a million, SIDE from 1 to 10000"
is usage 2 "$usage" 1 2 3
is usage 2 "$usage" 1 2 3 4 5
for bad in "1 1000001 0 1" "1 -1000001 0 1" "1 0 1000001 1" "1 0 -1000001 1" "1 0 0 0" "1 0 0 10001"; do is usage/limits 2 "$far" $bad; done
"$terrain" 1 0 0 1 > /dev/full 2>/dev/null; [ $? = 2 ] && echo "+ output/lost exit code 2" || echo "x output/lost a report that could not be written passes"
