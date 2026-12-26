#!/bin/bash
# judge.sh PROGRAM FOLDER: runs wl as a person would. The folder is empty and is thrown away.
wl=$1; cd "$2" || exit 2
said() { # criterion, expected code, expected last line, arguments
  local id=$1 code=$2 line=$3; shift 3
  local out; out=$("$wl" "$@" 2>&1); local got=$?
  if [ $got = "$code" ] && grep -qxF -- "$line" <<< "$out"; then echo "+ $id exit code $code"; else echo "x $id $*: exit code $got, expected $code: $(tail -1 <<< "$out")"; fi
}
make() { # a case and its trace
  printf '%s' "$2" > "ev/$1.script"; printf 'lockstep-trace 1\nscript %s\nend 3\n' "$(sha256sum < "ev/$1.script" | cut -c1-64)" > "tr/$1.trace"; sha256sum < "tr/$1.trace" > "ev/$1.sha256"; }
mkdir ev tr none; touch ev/notes.txt ev/script
make c1 "ticks 1"; said verify/one 0 "1 of 1 cases match, 0 differ, 0 never judged" verify ev tr
for i in $(seq 40); do make "c$i" "ticks $i"; done
[ "$("$wl" verify ev tr | wc -l)" = 1 ] && echo "+ verify/quiet a case that matches is not listed" || echo "x verify/quiet cases that match are listed"
said verify/holds 0 "40 of 40 cases match, 0 differ, 0 never judged" verify ev tr
rm tr/c7.trace; said verify/not-run 4 "39 of 40 cases match, 0 differ, 1 never judged" verify ev tr
said verify/not-run-why 4 "$(printf '? %-40s %s' c7 'no trace: this case was not run')" verify ev tr
rm ev/c9.sha256; said verify/no-hash 4 "$(printf '? %-40s %s' c9 'its script or its frozen hash cannot be read')" verify ev tr
sed -i 's/end 3/end 4/' tr/c8.trace; said verify/differs 1 "37 of 40 cases match, 1 differ, 2 never judged" verify ev tr
# Keep a complete trace so the worker reaches the script comparison. A truncated trace
# returns before hashing and may finish even when the caller forgets to join the worker.
mkdir slow; truncate -s 64M slow/slow.script # hashing it outlasts everything else wl does
printf 'lockstep-trace 1\nscript %s\nend 3\n' "$(sha256sum < slow/slow.script | cut -c1-64)" > tr/slow.trace; sha256sum < tr/slow.trace > slow/slow.sha256
said verify/waits 0 "1 of 1 cases match, 0 differ, 0 never judged" verify slow tr; rm slow/slow.script
said verify/nothing 2 "wl: no .script in none" verify none tr
said verify/no-folder 2 "wl: no .script in nowhere" verify nowhere tr
said diff/same 0 "WORLDLINE_PLAYTEST_DIFF=MATCH" diff tr/c1.trace tr/c1.trace
said diff/differs 3 "WORLDLINE_PLAYTEST_DIFF=DIVERGED" diff tr/c1.trace tr/c2.trace
said diff/labels 3 "actual.label=tr/c2.trace" diff tr/c1.trace tr/c2.trace
said diff/missing 2 "wl: cannot read nowhere" diff nowhere tr/c1.trace
said diff/missing 2 "wl: cannot read nowhere" diff tr/c1.trace nowhere
said diff/other-kind 2 "wl: ev/c1.script is not a lockstep trace, the only kind supported so far" diff ev/c1.script tr/c1.trace
said usage 2 "usage: wl diff EXPECTED ACTUAL | wl verify EVIDENCE TRACES"
said usage 2 "usage: wl diff EXPECTED ACTUAL | wl verify EVIDENCE TRACES" verify ev
said usage 2 "usage: wl diff EXPECTED ACTUAL | wl verify EVIDENCE TRACES" sing ev tr
"$wl" diff tr/c1.trace tr/c1.trace > /dev/full 2>/dev/null; [ $? = 2 ] && echo "+ output/lost exit code 2" || echo "x output/lost a report that could not be written passes"
