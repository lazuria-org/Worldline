#!/bin/sh
# Java 21 runs the workbench. The game runs separately under GAME_JDK.
set -eu
here=$(cd "$(dirname "$0")" && pwd)
export CAPSULE_C="${CAPSULE_C:-$here/../capsule-c}"
# Keep the native edit loop independent of the JVM.
case "${1:-}" in
  raw-echo) shift; exec "$CAPSULE_C/capc" echo "$@" ;;
  lab)
    if [ "$#" -eq 1 ]; then
      exec "$CAPSULE_C/capc" lab "$CAPSULE_C/examples/storage/capsules/transfer" --prove
    fi
    exec "$CAPSULE_C/capc" "$@" ;;
  watch|fast|build|shape|mutate|calibrate|time|moment|holdout|queue|record)
    exec "$CAPSULE_C/capc" "$@" ;;
esac

src=$here/capsules/chamber/oracle/tool
if [ -z "${JAVA_HOME:-}" ]; then
  if command -v javac >/dev/null; then
    JAVA_HOME=$(dirname "$(dirname "$(readlink -f "$(command -v javac)")")")
  else
    JAVA_HOME=$HOME/.local/share/jdk/21
  fi
  export JAVA_HOME
fi
jdk=$JAVA_HOME/bin/
if [ ! -x "${jdk}javac" ] || [ ! -x "${jdk}java" ]; then
  echo "wl needs JDK 21 on PATH or in JAVA_HOME" >&2
  exit 2
fi
version=$(sha256sum < "$JAVA_HOME/release")
cache=/dev/shm/worldline-$(id -u)
if ! mkdir -m 700 "$cache" 2>/dev/null; then
  [ ! -L "$cache" ] && [ "$(stat -c '%u:%a' "$cache")" = "$(id -u):700" ] || exit 2
fi
inputs=$(cd "$src"; sha256sum *.java)
key=$(printf '%s\n' "$version" "$inputs" | sha256sum | cut -c1-32)
out=$cache/$key
if [ ! -f "$out/wl/Main.class" ]; then
  (
    flock -x 9
    [ ! -f "$out/wl/Main.class" ] || exit 0
    work=$(mktemp -d "$cache/build-XXXXXX")
    trap 'rm -rf "$work"' EXIT
    "${jdk}javac" --release 21 -encoding UTF-8 -d "$work" "$src"/*.java
    [ "$(cd "$src"; sha256sum *.java)" = "$inputs" ] || { echo 'wl sources changed during build' >&2; exit 2; }
    mv -T "$work" "$out"
  ) 9>"$cache/$key.lock"
fi
exec "${jdk}java" -Dwl.root="$here" -cp "$out" wl.Main "$@"
