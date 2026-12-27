#!/bin/bash
set -eu
bin=$1
cd "$2"
inputs() {
  printf 'worldline-v1\tb1.7.3\tprobe-v1\n%b' "$1" >moments
  pin=$(sha256sum <moments | cut -c1-64)
}
answers() { printf 'script %s\n%b' "$pin" "$1" >expected; }
observe() {
  printf 'worldline-trace 1\nscript %s\n%bend %s\n' "$pin" "$1" "${2:-5}" >one
  cp one two
}
check() {
  local status=0
  "$bin" moments expected one two >report 2>&1 || status=$?
  if [[ $status == "$2" ]] && grep -Fq -- "$3" report; then echo "+ suite/$1 status $status"
  else echo "x suite/$1 expected $2 $3, got $status $(head -c 100 report)"; fi
}
rows='a\t2\nab\t3\n'
inputs 'a\t4\nab\t6\n'
answers "$rows"
observe "$rows"
check equal 0 "projection=probe-v1 cases=2 input=$pin verdict=pass"
argc=0
"$bin" moments expected one two three >report 2>&1 || argc=$?
if [[ $argc == 2 ]] && grep -q 'expected moments' report; then echo '+ suite/arguments rejects extra paths'; else echo 'x suite/arguments'; fi
code=0
"$bin" moments expected one two > /dev/full || code=$?
if [[ $code == 2 ]]; then echo '+ suite/report output failure'; else echo 'x suite/report lost output'; fi
observe 'a\t2\nab\t4\n'
check divergence 1 'verdict=fail first=ab'
observe 'a\t3\nab\t4\n'
check first 1 'verdict=fail first=a'
echo other >two
check unstable 2 'unstable observations'
rm two
check missing 2 'missing input two'
observe 'a\t2\nb\t3\n'
check renamed 2 'case identity mismatch'
observe "$rows" 6
check footer 2 'counts other lines'
observe "$rows"
sed -i '1s/1/2/' one
check version 2 'unknown observation protocol'
observe 'a\t2\n' 4
check truncated 2 'tab-separated row'
observe 'a\t2\nab\t3\nac\t5\n' 6
check extra 2 'unexpected rows'
observe 'a\t2\nab\t3\nend 5\n' 6
check trailing 2 'trailing observations'
observe 'a\t2\nab\t\n'
check empty 2 'empty value'
observe 'a\t2\nab\t3\r\n'
check control 2 'printable ASCII'
observe "$rows"
inputs "$rows"
check stale 2 'expected answers for another input'
answers "$rows"
check wrong 2 'observations for another input'
observe "$rows"
answers "a\t2\n"
check incomplete 2 'incomplete row'
for label in reversed duplicate; do
  key=a
  if [[ $label == reversed ]]; then key=0; fi
  data="a\t2\n$key\t3\n"
  inputs "$data"; answers "$data"; observe "$data"
  check "$label" 2 'duplicate or unordered case'
done
inputs 'A\t4\n'
answers 'a\t2\n'; observe 'a\t2\n' 4
check identifier 2 'invalid identifier'
inputs 'ab\t1\na\t2\n'
answers 'ab\t1\na\t2\n'; observe 'ab\t1\na\t2\n'
check prefix 2 'duplicate or unordered case'
inputs 'aa\t1\nb\t2\n'
answers 'aa\t1\nb\t2\n'; observe 'aa\t1\nb\t2\n'
check ordered 0 'verdict=pass'
id=$(printf '%064d' 0)
data="$id\t1\nz9\t ~\n"
inputs "$data"; answers "$data"; observe "$data"
check boundary 0 'verdict=pass'
inputs "0$id\t1\n"
answers 'a\t1\n'; observe 'a\t1\n' 4
check limit 2 'invalid identifier'
inputs "a\t$(printf '%04094d' 1)\n"
answers 'a\t1\n'; observe 'a\t1\n' 4
check maximum 0 'verdict=pass'
sed -i '1s/script/answer/' expected
check badpin 2 'expected answers for another input'
inputs "a\t$(printf '%04095d' 1)\n"
answers 'a\t1\n'; observe 'a\t1\n' 4
check oversized 2 'bounded tab-separated row'
inputs 'a\t\r\n'
answers 'a\t1\n'; observe 'a\t1\n' 4
check leading 2 'printable ASCII'
inputs ''
check none 2 'missing projection or cases'
echo other >moments
check protocol 2 'unsupported contract'
: >moments
check blank 2 'incomplete row'
