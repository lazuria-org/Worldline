#!/bin/bash
set -euo pipefail
src=$(cd "$(dirname "$0")" && pwd)
caps=$(cd "$src/../.." && pwd)
kit=$1
jdk=${JAVA_HOME:-$HOME/.local/share/jdk/21}
deps=${WL_JANSSON:-$HOME/.local/share/worldline/jansson-2.14/usr}
if [[ ! -r $deps/include/jansson.h ]];then deps=/usr;fi
lib=$deps/lib/$(gcc -dumpmachine)/libjansson.a
[[ -r $lib ]] || { echo 'Install libjansson-dev or set WL_JANSSON to its prefix.' >&2; exit 2; }
clang -I"$deps/include" -std=gnu11 -O2 -Wall -Wextra -Wno-unused-function -Wno-unused-variable -Werror "$src/playtest.c" "$caps/base/base.c" "$caps/sha256/sha256.c" "$lib" -lm -o "$kit/playtest"
work=$(mktemp -d /dev/shm/wl-agent.XXXXXXXX)
trap 'rm -rf -- "$work"' EXIT
"$jdk/bin/javac" --add-exports java.base/jdk.internal.org.objectweb.asm=ALL-UNNAMED -proc:none -d "$work/classes" "$src/Bytecode.java"
printf 'Premain-Class: worldline.kit.Bytecode\n' > "$work/agent.mf"
"$jdk/bin/jar" --create --date=2020-01-01T00:00:00Z --manifest="$work/agent.mf" --file "$kit/bytecode.jar" -C "$work/classes" .
