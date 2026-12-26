#!/bin/bash
# judge.sh PROGRAM FOLDER: the answer is what the official server said of this situation, asked with capsules/play/oracle/ask.sh.
tank=$1; w=$(mktemp -d); trap 'rm -rf "$w"' EXIT
printf 'w5 7f-32 0 -32 79 60 79 1 0lp-20 70 0 2 0p5 62 5 1 0u8 60 8t8' > "$w/sand"; printf 'zz' > "$w/nothing"
is() { # criterion, expected code, expected output, arguments
  local id=$1 code=$2 want=$3; shift 3
  local out; out=$("$tank" "$@" 2>&1); local got=$?
  if [ $got = "$code" ] && [ "$out" = "$want" ]; then echo "+ $id exit code $code"; else echo "x $id: exit code $got, expected $code: $(head -1 <<< "$out")"; fi
}
is plays/sand-falls 0 "l bb0f1799572d 5deece664 -1158562568 8236 0 0- 0- 0 0
* 428800 d2bb8c93523b8da5
p bb0f1799572d 5deece664 -1158562568 8236 0 0- 0- 1 75a5a6504524c0a8
 -20 70 0 12 0
= 1 75a5a9504524c5c1
* 10 1136e8c78bede58a
p bb0f1799572d 5deece664 -1158562568 8236 0 0- 0- 1 75a5a6504524c0a8
 5 62 5 1 0
= 1 90a888f41eb8726c
* 2 be756dde432dc2da
u bb0f1799572d 5deece664 -1158562568 8236 0 0- 0- 1 75a5a6504524c0a8
t bfc9945a6a2f 5deece664 -1158562568 8235 0 73485- 45164- 1 75a5a6504524c0a8
t bfc9945a6a2f 5deece664 -1158562568 8234 0 73484- 45163- 1 75a5a6504524c0a8
t bfc9945a6a2f 5deece664 -1158562568 8233 0 73483- 45162- 1 16202e908650ca88
 -20 61 0 12 0
 -20 70 0 0 0
= 2 56d7a1f82e13fba4
* 10 8bc9109cf6b76d97
t bfc9945a6a2f 5deece664 -1158562568 8232 0 73482- 45161- 1 16202e908650ca88
t bfc9945a6a2f 5deece664 -1158562568 8231 0 73481- 45160- 1 16202e908650ca88
t bfc9945a6a2f 5deece664 -1158562568 8230 0 73480- 45159- 0 0
t bfc9945a6a2f 5deece664 -1158562568 8229 0 73479- 45158- 0 0
t bfc9945a6a2f 5deece664 -1158562568 8228 0 73478- 45157- 0 0
." "0:1 1:1 12:1" "$w/sand" "$w/nothing"
is usage 2 "wl: usage: tank PALETTE FILE..." "0:1"
is missing 2 "wl: cannot read $w/none" "0:1" "$w/none"
"$tank" "0:1" "$w/nothing" > /dev/full 2>/dev/null; [ $? = 2 ] && echo "+ output/lost exit code 2" || echo "x output/lost answers that could not be written pass"
