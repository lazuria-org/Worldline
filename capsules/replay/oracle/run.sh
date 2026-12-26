#!/bin/bash
# This private adapter accepts a reviewed suite or an ordered subset from the proof driver.
set -eu -o pipefail
export LC_ALL=C
here=$(cd "$(dirname "$0")" && pwd)
verify() {
  (cd "$here" || exit 2
   # Ignore transient compiler output. Check the exact reviewed source and data set.
   sha256sum run.sh tank/*.java tank/ask.sh tank/palette terrain/*.java terrain/stage.sh \
     block/*.java block/ask.sh set/*.java set/ask.sh history/*.palette history/*.tsv \
     world.tsv terrain.tsv | cmp -s - pins.sha256)
}
verify || exit 2
[ "$#" -ne 0 ] || exit 0
suite=$1 bin=$2 dir=$3
unset palette
prefix='official server b1.7.3, jar 033a127e4a25a60b'
runtime="$prefix, Java 1.8.0_514-b01"
table=$here/history/$suite.tsv
case "$suite" in
  world|cells|day|drop|flower|play|redstone_ore|sand|snow)
    palette=$here/history/$suite.palette
    if [ "$suite" = world ]; then table=$here/world.tsv; palette=$here/tank/palette; fi
    adapter=("$here/tank/ask.sh")
    identity="$runtime, tank of $(cat "$palette")" ;;
  terrain|ground|land|noise|caves|climate|java_random|java_math)
    if [ "$suite" = terrain ]; then table=$here/terrain.tsv; fi
    adapter=("$here/terrain/stage.sh" "$suite")
    identity="$runtime, stage $suite" ;;
  block) adapter=("$here/block/ask.sh"); identity=$prefix ;;
  java_set) adapter=("$here/set/ask.sh"); identity="java.util.HashSet of Java 1.8.0_514-b01" ;;
  *) echo "unknown suite $suite" >&2; exit 2 ;;
esac
if [ "$#" -eq 4 ]; then
  full=$table table=$4
  # All rows including their answers must come from the reviewed table.
  awk 'NR==FNR {row[$0]=1; next} !($0 in row) {exit 2}' "$full" "$table" || exit 2
fi
[ -n "${WORLDLINE2:-}" ] && [ -n "${GAME_JDK:-}" ] || exit 2
jar=$WORLDLINE2/local/workspaces/b1.7.3/jars/minecraft_server.jar
expected=033a127e4a25a60b038f15369c89305a3d53752242a1cff11ae964954e79ba4d

check_game() {
  [ "$(sha256sum < "$jar" | cut -c1-64)" = "$expected" ] &&
    "$GAME_JDK/bin/java" -version 2>&1 | grep -F 'build 1.8.0_514-b01)' >/dev/null
}
check_game || { echo 'unresolved: expected the pinned server and game JDK' >&2; exit 2; }
for order in forward reverse; do
  "$bin" "$order" "$table" > "$dir/$order.in" || exit 2
  timeout 240 "${adapter[@]}" "$dir/$order.in" "$dir/$order.out" ${palette:+"$palette"} >&2 || exit 2
done
verify && check_game || exit 2
exec "$bin" check "$table" "$identity" "$dir/forward.out" "$dir/reverse.out"
