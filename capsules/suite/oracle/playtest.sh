#!/bin/bash
# Bootstrap the same native CLI that the standalone kit exports.
set -euo pipefail
src=$(cd "$(dirname "$0")" && pwd)
caps=$(cd "$src/../.." && pwd)
export JAVA_HOME=${JAVA_HOME:-$HOME/.local/share/jdk/21}
dir=/dev/shm/worldline-sdk-$(id -u)
mkdir -pm700 "$dir"
[[ ! -L $dir && $(stat -c %u:%a "$dir") == "$(id -u):700" ]] || exit 101
key=$(sha256sum "$src"/{compile.sh,Bytecode.java,playtest.c,consumer.h} "$caps/chamber/oracle/native/runtime.h" "$caps"/{sha256,base}/*.[ch] "$JAVA_HOME/release" | sha256sum | cut -c1-64)
if [[ ! -x $dir/$key/playtest ]]; then
 (
  flock 9
  [[ ! -x $dir/$key/playtest ]] || exit 0
  stage=$(mktemp -d "$dir/tmp.XXXXXXXX")
  trap 'rm -rf -- "$stage"' EXIT
  bash "$src/compile.sh" "$stage"
  mv -T "$stage" "$dir/$key"
 ) 9>"$dir/lock"
fi
exec "$dir/$key/playtest" "$@"
