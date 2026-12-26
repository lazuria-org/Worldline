#!/bin/sh
# Builds wl. Usage: ./build.sh [output]   CC and CFLAGS may be replaced.
set -eu
cd "$(dirname "$0")"
out=${1:-build/wl}
mkdir -p "$(dirname "$out")"
${CC:-clang} -std=gnu11 ${CFLAGS:--O2 -Wall -Wextra -Wshadow -Wconversion -Werror} capsules/*/[!j]*.c src/main.c -pthread -o "$out"
