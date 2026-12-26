#!/bin/bash
bin=$1
cd "$2" || exit 2
cat >driver <<'END'
#!/bin/bash
echo "$1 $3" >> order
header="client-trace 5"
case $MODE in
  server) header='lockstep-trace 4' ;;
  first) header='client-trace 1' ;;
  future) header='client-trace 6' ;;
  old) header='client-trace 0' ;;
  short) header='client-trace ' ;;
  wide) header='client-trace 12' ;;
  empty) exit 0 ;;
  crash) exit 2 ;;
esac
id=$(sha256sum < "$2" | cut -c1-64)
data=same
case $MODE:$3 in
  other:*) id=$(printf different | sha256sum | cut -c1-64) ;;
  wrong:b*|drift:b2|unstable:a2) data=other ;;
esac
printf '%s\nscript %s\n%s\nend 4\n' "$header" "$id" "$data" > "$3"
if [[ $MODE == cut ]]; then echo >> "$3"; fi
exit 0
END
chmod +x driver
echo example >script
: >blank
check() {
  local id=$1 expected=$2 mode=$3 actual=0
  shift 3
  rm -f a1 a2 b1 b2 order
  if [[ $mode == stale ]]; then touch a1; fi
  MODE=$mode "$bin" "$@" >out 2>err || actual=$?
  case $id in
    arguments) grep -q 'expected domain, driver and script' err || actual=99 ;;
    domain) grep -q 'expected client or server' err || actual=99 ;;
    empty) grep -q 'missing trace a1' err || actual=99 ;;
    crash|executable) grep -q 'driver failed for a1' err || actual=99 ;;
    other) grep -q 'wrong input for a1' err || actual=99 ;;
    drift) grep -q 'unstable loader' err || actual=99 ;;
    unstable) grep -q 'unstable original' err || actual=99 ;;
  esac
  if ((actual == expected)); then echo "+ pairs/$id status $actual"; else echo "x pairs/$id got $actual"; fi
}
run() { check "$1" "$2" "$1" "${3:-client}" ./driver script; }
run equal 0
if grep -q '"verdict":"pass"' out && [[ $(cat order) == $'original a1\nloader b1\nloader b2\noriginal a2' ]] &&
   grep -q "$(sha256sum < script | cut -c1-64)" out && grep -q "$(sha256sum < a1 | cut -c1-64)" out; then
  echo '+ pairs/order ABBA and both identities'
else echo 'x pairs/order wrong schedule or report'; fi
run first 0
run server 0 server
run wrong 1
grep -q '"verdict":"fail"' out && echo '+ pairs/report disagreement' || echo 'x pairs/report disagreement'
for failure in drift unstable empty crash other cut short old wide future stale; do run "$failure" 2; done
check domain 2 equal other ./driver script
check crossed 2 server client ./driver script
check arguments 2 equal client
check missing 2 equal client ./driver absent
check blank 2 equal client ./driver blank
check executable 2 equal client ./absent script
rm -f a1 a2 b1 b2
"$bin" client ./driver script >/dev/full 2>err
[[ $? == 2 ]] && echo '+ pairs/output broken pipe' || echo 'x pairs/output lost verdict'
