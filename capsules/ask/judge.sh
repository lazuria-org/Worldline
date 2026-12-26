#!/bin/bash
# judge.sh PROGRAM FOLDER: runs ask as a person would, with a false original that misbehaves as each situation tells it to.
program=$1; cd "$2" || exit 2
ask() { timeout -k 1 3 taskset -c $cpus "$program" "$@"; local got=$?; [ $got != 124 ] || no "ends $*: it does not"; return $got; }
one=$((RANDOM % $(nproc))) two=$one,$(((one + 1) % $(nproc))) cpus=$one # many judges may run side by side
trap 'kill $(jobs -p) $(cat pids) 2>/dev/null; :' EXIT
no() { echo "x $*"; exit 0; } # the first complaint is enough
cat > original <<'END'
#!/bin/bash
[ $# = 0 ] && { cat who; exit "$(cat who-code)"; }
echo "$1" >> started
case $(head -1 "$1") in
  dies) [ -e "$1.once" ] || { touch "$1.once"; kill -9 $$; } ;;
  refuses) printf 'first\nno such block\n' >&2; exit 3 ;;
  half) echo 'lockstep-trace 1'; exit ;;
  other) printf 'lockstep-trace 1\nscript %064d\nend 3\n' 0; exit ;;
  pair*) touch "$1.here"; for i in {1..50}; do [ "$(ls pair*.here | wc -l)" = 2 ] && break; sleep .02; done; [ $i = 50 ] && exit 1 ;;
  waits) echo $$ >> pids; trap 'echo told >> told; kill $!; exit' TERM; sleep 20 & wait ;;
esac
printf 'lockstep-trace 1\nscript %s\nend 3\n' "$(sha256sum < "$1" | cut -c1-64)"
END
chmod +x original; printf 'a warning\nfalse game 1\n' > who; echo 0 > who-code; mkdir kept
right() { printf 'lockstep-trace 1\nscript %s\nend 3\n' "$(sha256sum < "$1" | cut -c1-64)" | sha256sum | cut -c1-64; }
said() { # criterion, expected code, expected line, arguments
  local id=$1 code=$2 line=$3; shift 3
  local out; out=$(ask "$@" 2>&1); local got=$?
  [ $got != 124 ] || no "$id $*: does not end"
  if [ $got = "$code" ] && grep -qxF -- "$line" <<< "$out"; then echo "+ $id exit code $code"; else no "$id $*: exit code $got, expected $code: $(tail -2 <<< "$out" | paste -sd' ')"; fi; }
is() { if [ "$2" = "$3" ]; then echo "+ $1 $2"; else no "$1 $2, expected $3"; fi; }
for i in 1 2 3 4 5; do echo "plain $i" > "s$i"; done
said ask/answer 0 "+ $(right s1) s1" ./original kept s1
is ask/keeps-hash "$(cat kept/*)" "$(right s1)
false game 1"
said ask/once 0 "2 of 2 situations have an answer, 1 asked now, by false game 1" ./original kept s1 s2
said ask/known 0 "+ $(right s1) s1" ./original kept s1
is ask/started-once "$(paste -sd' ' started)" "s1 s2"
rm started; ask ./original kept s5 s3 s4 > /dev/null; is ask/order "$(paste -sd' ' started)" "s5 s3 s4"
echo 'false game 2' > who; said ask/who 0 "1 of 1 situations have an answer, 1 asked now, by false game 2" ./original kept s1
echo dies > d; said ask/killed 0 "+ $(right d) d" ./original kept d
for w in refuses half other; do echo $w > $w; done; before=$(ls kept | wc -l); rm started
said ask/refused 4 "? refuses the original stopped: no such block" ./original kept refuses
is ask/tries "$(paste -sd' ' started)" "refuses refuses"
said ask/half 4 "0 of 1 situations have an answer, 1 asked now, by false game 2" ./original kept half
said ask/other-script 4 "? other the trace comes from another script" ./original kept other
said ask/some 4 "2 of 3 situations have an answer, 2 asked now, by false game 2" ./original kept s1 half s2
is ask/keeps-only-whole "$(ls kept | wc -l)" $((before + 1))
echo pair1 > pair1; echo pair2 > pair2; cpus=$two; said ask/at-once 0 "2 of 2 situations have an answer, 2 asked now, by false game 2" ./original kept pair1 pair2
cpus=$one; rm started; echo pair3 > pair3; rm pair*.here; ask ./original kept pair3 s3 > /dev/null & sleep .3; is ask/no-more-than "$(paste -sd' ' started)" pair3; touch pair9.here; wait
for f in $(grep -l "$(right s1)" $(grep -l 'game 2' kept/*)); do : > "$f"; done; said ask/empty-file 0 "+ $(right s1) s1" ./original kept s1
echo waits > w; n=$(ls kept | wc -l); taskset -c $two "$program" ./original kept s4 w > /dev/null 2>&1 & a=$!
for i in {1..100}; do [ -s pids ] && [ "$(ls kept | grep -vc part)" -gt "$n" ] && break; sleep .02; done
said ask/in-use 2 "wl: kept is not a folder, or another ask is using it" ./original kept s1
kill -9 $a; wait $a 2>/dev/null; for i in {1..100}; do [ -s told ] && break; sleep .02; done
is ask/children-stop "$(cat told)" told
said ask/after-a-stop 0 "1 of 1 situations have an answer, 0 asked now, by false game 2" ./original kept s4
[ -z "$(find kept -size 0 -o -name '*.part')" ] && echo "+ ask/no-leftovers nothing half written" || no "ask/no-leftovers $(ls kept)"
said ask/no-folder 2 "wl: nowhere is not a folder, or another ask is using it" ./original nowhere s1
said ask/not-a-folder 2 "wl: s2 is not a folder, or another ask is using it" ./original s2 s1
said ask/no-situation 2 "wl: cannot read nothing" ./original kept nothing
said ask/no-original 2 "wl: the original does not say who it is: cannot run ./absent" ./absent kept s1
: > who; said ask/nobody 2 "wl: the original does not say who it is: " ./original kept s1
echo x > who; echo 5 > who-code; said ask/nobody 2 "wl: the original does not say who it is: " ./original kept s1; echo 0 > who-code
for a in "" "./original" "./original kept"; do said usage 2 "wl: usage: ask ORIGINAL KEPT SITUATION..." $a; done
ask ./original kept s2 > /dev/full 2>/dev/null; is output/lost $? 2
echo 'false game 3' > who; chmod -w kept; [ -w kept ] || said ask/read-only 2 "wl: cannot write to kept" ./original kept s2; chmod +w kept
