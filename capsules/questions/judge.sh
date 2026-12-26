#!/bin/bash
bin=$1
cd "$2" || exit 2
testcase() {
  local name=$1 code=$2 why=$3 actual=0
  shift 3
  "$bin" "$@" >out 2>err || actual=$?
  if [[ $actual == "$code" ]] && { [[ -z $why ]] || grep -Fq "$why" err; }; then
    echo "+ questions/$name exit $actual"
  else echo "x questions/$name got $actual"; fi
}
verify() {
  if [[ $2 == "$3" ]]; then echo "+ questions/$1 matches"; else echo "x questions/$1 differs"; fi
}
printf ' 0:1 1:1 12:1 73:1 74:1 78:8 3:1 89:1 35:16 37:1\n' >world
echo '2:1 4:16 23:9' >tiny
for item in \
  world:1:9593cab84e54399ce5ffe394c537cf992fde70f18970ee741ff39a71b88e3084 \
  world:0:23dbb02d9c0726388240757df7f593bae62811794d2f906f144ff92904324a50 \
  world:-4294967:4ac5bd75bf25166b391c0ab1baac3d98506399c76e063257d56d3c41f069aff9 \
  tiny:9223372036:46ffc4786b8e1d5fdcbab0329c4136058e6645629bc160f967d5ff3adfe24fa3; do
  IFS=: read -r palette seed expected <<<"$item"
  mkdir "d$seed"
  testcase "generate$seed" 0 '' situations "$palette" 12 "$seed" "d$seed"
  digest=$(cd "d$seed" && sha256sum * | sha256sum)
  verify "bytes$seed" "${digest:0:64}" "$expected"
done
testcase existing 2 'cannot create' situations world 1 2 d1
testcase zero 0 '' situations world 0 9223372036854775807 d1
testcase overflow 2 'seed overflow' situations world 1 9223372036854775807 d1
testcase invalid 2 'invalid integer' situations world 1 9223372036854775808 d1
testcase negative 2 'invalid count' situations world -1 1 d1
testcase missing 2 'cannot read palette' situations gone 1 1 d1
for spec in '1:17' '1:0' '1:' '1' '1x2' '1:2y' '3000000000:1' '1:2  2:1'; do
  echo "$spec" >bad
  testcase "palette$((++i))" 2 '' situations bad 1 1 .
done
echo '0:1' >air
mkdir empty
testcase air 0 '' situations air 1 1 empty
testcase arity 2 'expected situations' unpack
testcase sparse 0 '' sample 44 3 123
verify indices "$(xargs <out)" '3 17 5'
testcase dense 0 '' sample 44 6 123
verify swapped "$(xargs <out)" '3 17 5 26 42 6'
testcase all 0 '' sample 5 5 0
verify distinct "$(sort -n <out | xargs)" '0 1 2 3 4'
testcase too-many 2 'invalid sample' sample 3 4 5
testcase capacity 2 'invalid sample' sample 55 4 5
testcase word 2 'invalid integer' sample '1x' 0 5
testcase leading 2 'invalid integer' sample ' 1' 0 5
testcase no-file 2 'cannot read cases' unpack gone .
printf '\1\0\0\0x\1\0\0\0a\0\0\0\0\1\0\0\0b' >cases
testcase incomplete 2 'short frame' unpack cases .
[[ ! -e kept000 ]] && echo '+ questions/atomic no partial output' || echo 'x questions/atomic partial output'
printf '\1\0\0\0c' >>cases
testcase complete 0 '' unpack cases .
verify extracted "$(cat kept000 kept001)" ab
testcase protected 2 'cannot create' unpack cases .
printf '\0\0\0\1' >cases
testcase truncated 2 'invalid length' unpack cases .
printf '\377\377\377\377' >cases
testcase huge 2 'invalid length' unpack cases .
echo '1:2y2:1' >bad
testcase separator 2 'expected space' situations bad 1 1 .
testcase path 2 'output path too long' situations world 1 1 "$(printf '%04100d' 0)"
testcase retry 0 '' sample 22 5 2
verify retry-indices "$(xargs <out)" '1 2 11 5 21'
"$bin" sample 3 2 1 >/dev/full 2>err
[[ $? == 2 ]] && echo '+ questions/full output refused' || echo 'x questions/full lost indices'
mkdir limited
( trap '' XFSZ; ulimit -f 0; "$bin" situations world 1 1 limited 2>/dev/null )
[[ $? == 2 ]] && echo '+ questions/write short file rejected' || echo 'x questions/write silent loss'
