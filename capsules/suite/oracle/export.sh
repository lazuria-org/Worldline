#!/bin/bash
# Publish a local, relocatable, development-only CLI and Java 8 probe API.
set -euo pipefail
trap 'exit 2' ERR
root=$(cd "$(dirname "$0")/../../.." && pwd)
src=$root/capsules/suite/oracle
jdk=${JAVA_HOME:-$HOME/.local/share/jdk/21}
if [[ $# != 1 || -z $1 ]]; then echo 'usage: wl sdk NEW_DIRECTORY | --self' >&2; exit 2; fi
jdk=$(realpath "$jdk")
work=$(mktemp -d /dev/shm/wl-sdk-XXXXXX)
trap 'rm -rf "$work"' EXIT
kit=$work/kit
mkdir "$kit"
"$root/capc" build "$root/capsules/suite" "$kit/suite" >&2
"$jdk/bin/javac" -encoding UTF-8 --release 8 -Xlint:all,-options -Werror -d "$work/api" "$src/Probe.java" "$src/Recorder.java"
"$jdk/bin/jar" --create --file "$kit/probe.jar" --date=2020-01-01T00:00:00Z -C "$work/api" .
bash "$src/compile.sh" "$kit"
clang -std=c11 -O2 -Wall -Wextra -Werror "$src/experiment.c" -o "$kit/experiment"
install -m755 "$src/experiment.sh" "$kit/experiment.sh"
cp "$kit/playtest" "$kit/wl"
(cd "$kit"; sha256sum wl playtest suite probe.jar bytecode.jar experiment experiment.sh >SHA256SUMS)
if [[ $1 == --self ]]; then
  [[ $("$jdk/bin/jdeps" --print-module-deps "$kit/probe.jar") == java.base ]]
  cd "$work"
  env -i PATH=/usr/bin:/bin JAVA_HOME="$jdk" bash "$src/self.sh"
else
  mkdir -- "$1"
  dest=$(realpath -- "$1")
  cp -p "$kit/"* "$dest/"
  "$dest/wl" version
fi
