#!/bin/bash
set -euo pipefail
trap 'exit 2' ERR
src=$(cd "$(dirname "$0")" && pwd)
export WL_ROOT=$(cd "$src/../../../.." && pwd)
export WL_TMP=$(mktemp -d /dev/shm/wl-run.XXXXXXXX)
trap 'rm -rf -- "$WL_TMP"' EXIT
caps=$WL_ROOT/capsules
deps=${WL_JANSSON:-${HOME:-/nonexistent}/.local/share/worldline/jansson-2.14/usr}
if [[ ! -r $deps/include/jansson.h ]]; then deps=/usr; fi
lib=$deps/lib/$(gcc -dumpmachine)/libjansson.a
[[ -r $lib ]] || { echo 'wl needs libjansson-dev (or WL_JANSSON prefix)' >&2; exit 2; }
cache=/dev/shm/wl-native-$(id -u)
mkdir -p -m 700 "$cache"
[[ ! -L $cache && $(stat -c %u:%a "$cache") == "$(id -u):700" ]] || exit 2
store=$CAPSULE_C/examples/storage/capsules
inputs=("$src"/*.[ch] "$src/run.sh" "$caps"/{base,sha256,chamber,slots}/*.[ch] "$store"/{transfer,allowance}/*.[ch] "$lib" "$deps"/include/jansson*.h)
key(){ { stat -Lc '%d:%i:%s:%z' "$(command -v clang)"; sha256sum "${inputs[@]}" | cut -d' ' -f1; } | sha256sum | cut -c1-64; }
id=$(key)
if [[ ! -x $cache/$id ]]; then
 (
  flock 9
  [[ ! -x $cache/$id ]] || exit 0
  cc=(clang -std=gnu11 -O2 -Wall -Wextra -Werror -Wno-unused-function)
  for name in chamber slots; do
   "${cc[@]}" -Dmain=${name}_main -c "$caps/$name/$name.c" -o "$WL_TMP/$name.o"
  done
  "${cc[@]}" -I"$deps/include" -I"$store" "$src/main.c" "$caps/base/base.c" "$caps/sha256/sha256.c" "$store/transfer/transfer.c" "$store/allowance/allowance.c" "$WL_TMP"/*.o "$lib" -lm -o "$WL_TMP/tool"
  [[ $(key) == "$id" ]] || exit 2
  mv "$WL_TMP/tool" "$cache/$id"
 ) 9>"$cache/lock"
fi
export WL_EXEC="$cache/$id"
{
  rc=0
  "$cache/$id" "$@" || rc=$?
  exit "$rc"
}
