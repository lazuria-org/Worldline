#!/bin/bash
bin=$1; cd "$2" || exit 2
say() {
  local label=$1 expected=$2; shift 2
  "$bin" "$@" >out 2>err; local actual=$?
  if ((actual == expected)); then echo "+ $label exit $actual"; else echo "x $label expected $expected, got $actual"; fi
}
row() { printf '%s\t%s\n' "$1" "$(printf %s "$2" | sha256sum | cut -c1-64)"; }
{ row a c; row bb dd; } > table
printf '\1\0\0\0a\2\0\0\0bb' >a
printf '\2\0\0\0bb\1\0\0\0a' >b
id='\1\0\0\0I'
printf "$id\1\0\0\0c\2\0\0\0dd" >first
printf "$id\2\0\0\0dd\1\0\0\0c" >last
say order/forward 0 forward table
cmp -s out a && echo '+ order/bytes forward' || echo 'x order/bytes forward'
say order/reverse 0 reverse table
cmp -s out b && echo '+ order/reversed bytes' || echo 'x order/reversed bytes'
say official/match 0 check table I first last
grep -qxF '{"questions":2,"runs":2,"matched":2,"different":0,"verdict":"pass"}' out && echo '+ report/pass counts' || echo 'x report/pass counts'
say official/unknown 2 check table X first last
say official/unstable 2 check table I first first
say official/absent 2 check table I first missing
{ row a d; row bb dd; } >wrong
say official/divergence 1 check wrong I first last
grep -q '"first_row":1,"verdict":"fail"' out && echo '+ report/first difference' || echo 'x report/first difference'
cat last first >extra
say frame/trailing 2 check table I first extra
printf "$id\0\0\0\0" >bad
say frame/empty 2 check table I first bad
printf "$id\377\377\377\377" >bad
say frame/truncated 2 check table I first bad
printf "$id" >bad
say frame/absent 2 check table I first bad
cat table table >bad
say manifest/duplicate 2 forward bad
sed 's/^a/A/' table >two
say manifest/valid 0 forward two
sed '1s/.$/Z/' table >bad
say manifest/digest 2 forward bad
sed '1s/^a/\t/' table >bad
say manifest/request 2 forward bad
printf x >bad
say manifest/short 2 forward bad
: >bad
say manifest/empty 2 forward bad
say arguments/missing 2
say arguments/unknown 2 odd table
"$bin" forward table >/dev/full 2>/dev/null; [ $? = 2 ] && echo '+ output/full detected' || echo 'x output/full ignored'
reason() {
  local label=$1 message=$2; shift 2
  "$bin" "$@" >out 2>err; local actual=$?
  if ((actual == 2)) && grep -qxF "wl: $message" err; then echo "+ $label $message"; else echo "x $label wanted $message"; fi
}
{ head -c 65536 /dev/zero | tr '\0' a; row a c; } >bad
reason manifest/large 'request too long' forward bad
sed '1s/\t/ /' table >bad
reason manifest/columns 'invalid replay table' forward bad
printf "$id" >bad
reason frame/before-header 'missing frame' check table I first bad
printf "$id\4\0\0\0d" >bad
reason frame/incomplete 'empty or truncated frame' check table I first bad
printf '\1\0\0\0Z\2\0\0\0dd\1\0\0\0c' >bad
reason identity/reversed 'wrong oracle identity' check table I first bad
reason identity/forward 'wrong oracle identity' check table I bad last
{ row a b; row aa b; row aaa b; row aaaa b; } >bad
say manifest/neighbors 0 forward bad
{ row a b; row aa b; row a c; } >bad
reason manifest/conflict 'duplicate request' forward bad
{ row '@' c; row '@0d09ff' dd; } >binary
printf '\0\0\0\0\3\0\0\0\r\t\377' >expected
say binary/empty 0 forward binary
cmp -s out expected && echo '+ binary/bytes exact' || echo 'x binary/bytes changed'
row '@0' c >bad
reason binary/odd 'odd hex request' forward bad
row '@gg' c >bad
reason binary/malformed 'invalid hex request' forward bad
{ row '@61' c; row a dd; } >bad
reason binary/alias 'duplicate request' forward bad
