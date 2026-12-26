# Offline controls. Two ABBA rounds with a repeatable spike at tick 2.
clang -O2 -std=gnu11 -Wall -Wextra -Werror "$here/report.c" -o "$WL_TMP/report"
cd "$WL_TMP"
mkdir ok
cd ok
echo 'client fixture lab 2' >experiment
echo lab >mode
printf 'client-script 1\nticks 3\n@ 1 A\n@ 2 B\n@ 3 C\n' > input.script
echo example >runtime
echo profile >profile
echo proof >identity
script=$(sha256sum input.script | cut -c1-64)
digest=$(printf original | sha256sum | cut -c1-64)
echo "$digest" >expected
for r in 1 2; do
  mkdir "$r-off" "$r-on"
  printf '{"script":"%s","original":"%s","loader":"%s","abba_us":[100,210,210,100],"abba_kib":[7,8,8,7],"verdict":"pass"}\n' \
    "$script" "$digest" "$digest" >"$r-off/pair.json"
  cp "$r-off/pair.json" "$r-on/"
  for slot in a1 b1 b2 a2; do
    dir="$r-on/data/$slot"
    mkdir -p "$dir"
    cat > "$dir/vm" <<'DATA'
mode lab
wall_ns 900000
interval_ns 5000000
instructions 10 20 20
cache_misses unavailable 2
gc 1 200
threads 4 1
contended 1 200
alloc sampled 1 16
samples 8 9 2 1 0 0
method 9 LFixture;.run()V
end
DATA
    printf 'tick 300 4\nframe 50 1\ntick 6000 6\nframe 50 2\ntick 100 1\nframe 500 3\nend 6\n' >"$dir/spans"
  done
done
cd ..
finish ok
verify ok
grep -q '"p50_ns":300,"p95_ns":6000,"p99_ns":6000,"p100_ns":6000,"allocated_bytes":11' ok/summary.json
grep -q '"cache_misses":null' ok/summary.json
[[ $(breach ok loader 5 1) == 2 && -z $(breach ok loader 6 1) ]]
[[ $(repeat ok original 5 2) == fail && $(repeat ok original 6 2) == pass ]]
(cd ok; "$WL_TMP/report" 2) >short
cmp -s short <(printf 'client-script 1\nticks 2\n@ 1 A\n@ 2 B\n')
expect() {
  local want=$1 rc=0
  shift
  bash "$here/command.sh" gate "$@" >test.out 2>&1 || rc=$?
  [[ $rc == "$want" ]] || { cat test.out; die "gate returned $rc, expected $want"; }
}
expect 0 ok original ok loader tick_p99 0
expect 1 ok original ok loader wall_us 10
expect 2 ok original ok loader cache_misses 0
expect 2 ok original ok original tick_p99 0
cp -r ok stale
echo changed >>stale/profile
expect 2 ok original stale loader wall_us 0
for bad in lost footer mismatch unstable time truncated; do
  cp -r ok "$bad"
  (
    cd "$bad"
    rm values.tsv ticks.tsv
    file=1-on/data/a1
    case $bad in
      lost) sed -i 's/method 9/method 8/' "$file/vm" ;;
      footer) sed -i 's/end 6/end 5/' "$file/spans" ;;
      mismatch) echo invalid >expected ;;
      unstable) sed -i 's/"original":"./"original":"Z/' 2-off/pair.json ;;
      time) sed -i 's/tick 300/tick -1/' "$file/spans" ;;
      truncated) sed -i '$d' "$file/vm" ;;
    esac
    rc=0
    "$WL_TMP/report" "$script" >test.out 2>&1 || rc=$?
    [[ $rc == 2 ]] || die "$bad evidence accepted or crashed"
  )
done
echo '+ profiler controls, timing ranges, input reduction, incomplete and unstable evidence'
