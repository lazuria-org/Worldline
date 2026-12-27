#!/bin/bash
# From the project root, pass the native target and a fresh output directory.
# A Windows build can also be launched under WSL with the output on NTFS.
set -euo pipefail
export LC_ALL=C
mode=${3:-native}
[[ $# == 2 || $# == 3 ]] || { echo 'expected TARGET NEW_DIRECTORY [link|emulated]' >&2; exit 2; }
target=$1
out=$2
suite=capsules/wl/oracle/targets
libs='base diff file sealed sha256 whole'
programs='ask chamber latency paired questions replay slots suite wl'
hash() {
  if command -v sha256sum >/dev/null; then sha256sum "$@"; else shasum -a 256 "$@"; fi
}
digest() { hash | cut -c1-64; }
inputs() (
  cd capsules
  for n in *; do
    [[ -f $n/$n.c ]] || continue
    case " $libs $programs " in *" $n "*) ;; *) exit 2;; esac
    hash "$n/$n.c" "$n/capsule.h"
    if [[ -f $n/platform.h ]]; then hash "$n/platform.h"; fi
  done
  hash */oracle/targets/*.c */oracle/targets/*.sh
)
key=$(inputs | digest)
mkdir "$out"
mkdir "$out/bin" "$out/obj"
cc=(clang)
ext=
link=(-pthread)
case "$mode/$target" in
  link/macos-x64) cc=(zig cc -target x86_64-macos);;
  link/macos-arm64) cc=(zig cc -target aarch64-macos);;
  emulated/linux-arm64) cc=(zig cc -target aarch64-linux-musl);;
  native/windows-x64) cc=(zig cc -target x86_64-windows-gnu); ext=.exe; link+=(-lpsapi);;
  native/linux-x64) test "$(uname -sm)" = 'Linux x86_64';;
  native/linux-arm64) test "$(uname -sm)" = 'Linux aarch64';;
  native/macos-x64) test "$(uname -sm)" = 'Darwin x86_64'; test "$(sysctl -n hw.optional.arm64 2>/dev/null || echo 0)" = 0;;
  native/macos-arm64) test "$(uname -sm)" = 'Darwin arm64';;
  *) exit 2;;
esac
"${cc[@]}" --version
cc+=(-O2 -Wall -Wextra -Werror -ffp-contract=off -Icapsules)
for n in $libs; do
  "${cc[@]}" -c "capsules/$n/$n.c" -o "$out/obj/$n.o"
done
for n in $programs probe; do
  src="capsules/$n/$n.c"
  if [[ $n == probe ]]; then src=$suite/probe.c; fi
  "${cc[@]}" "$src" "$out"/obj/*.o "${link[@]}" -o "$out/bin/$n$ext"
done
bins=$(cd "$out/bin"; for n in $programs probe; do hash "$n$ext"; done | digest)
if [[ $mode == link ]]; then
  test "$key" = "$(inputs | digest)"
  printf '%s\tlink\t%s\t%s\t-\n' "$target" "$key" "$bins"
  exit 0
fi
if [[ $mode == emulated ]]; then
  # Explicit wrappers cover child processes too, without configuring host binfmt.
  command -v qemu-aarch64-static >/dev/null
  for n in $programs probe; do
    mv "$out/bin/$n" "$out/bin/$n.arm64"
    printf '%s\n' '#!/bin/sh' 'exec qemu-aarch64-static "$0.arm64" "$@"' >"$out/bin/$n"
    chmod +x "$out/bin/$n"
  done
fi
test "$("$out/bin/probe$ext" platform)" = "$target"
check() {
  local want=$1 program=$2 rc=0
  shift 2
  "../bin/$program$ext" "$@" >result 2>err || rc=$?
  if [[ $rc != "$want" ]]; then
    echo "$program $* returned $rc, expected $want" >&2
    cat result err >&2
    exit 1
  fi
  printf '%s %s\n' "$program" "$rc" >>observed
  if [[ $program == paired ]]; then
    grep -Eq '"abba_us":\[[0-9]+(,[0-9]+){3}\],"abba_kib":\[[0-9]+(,[0-9]+){3}\],"verdict":"pass"' result
    sed -E 's/"abba_us":\[[0-9,]+\],"abba_kib":\[[0-9,]+\],//' result >>observed
  else
    cat result >>observed
  fi
}
round() (
  mkdir "$out/$1"
  cd "$out/$1"
  printf abc >script
  : >empty
  check 0 probe self
  check 0 chamber 5 0 0 1 2 1 1
  check 1 chamber 5 0 0 0 3 0 1
  check 2 chamber 4294967296 0 0 0 0 0 0
  check 0 latency 10 10 11 10 10 15 11
  check 1 latency 0 0 1 0 2 0 3
  check 2 latency 10 10 13 11 10 10 13
  for i in {0..67}; do items[$i]=-; done
  items[0]=10:20:90
  items[66]=7:1:8
  check 0 slots right 0 "${items[@]}"
  check 0 questions sample 44 6 123
  printf '2:1 4:16 23:9\n' >tiny
  mkdir generated
  check 0 questions situations tiny 12 9223372036 generated
  test "$(cd generated; hash * | digest)" = 46ffc4786b8e1d5fdcbab0329c4136058e6645629bc160f967d5ff3adfe24fa3
  check 2 questions situations tiny 12 9223372036 generated
  check 2 questions situations tiny 1 9223372036854775807 generated
  printf 'a\t%s\nbb\t%s\n' "$(printf c | digest)" "$(printf dd | digest)" >table
  printf '\1\0\0\0I\1\0\0\0c\2\0\0\0dd' >first
  printf '\1\0\0\0I\2\0\0\0dd\1\0\0\0c' >last
  check 0 replay check table I first last
  printf 'worldline-v1\tb1.7.3\tprobe-v1\na\t4\nab\t6\n' >moments
  pin=$(digest <moments)
  printf 'script %s\na\t4\nab\t6\n' "$pin" >answers
  printf 'worldline-trace 1\nscript %s\na\t4\nab\t6\nend 5\n' "$pin" >one
  cp one two
  check 0 suite moments answers one two
  mkdir ev tr kept
  printf 'lockstep-trace 1\nscript %s\nend 3\n' "$(digest <script)" >tr/c.trace
  cp script ev/c.script
  digest <tr/c.trace >ev/c.sha256
  check 0 wl verify ev tr
  check 0 wl diff tr/c.trace tr/c.trace
  check 0 ask "../bin/probe$ext" kept script
  check 0 ask "../bin/probe$ext" kept script
  grep -q '0 asked now' result
  check 0 paired server "../bin/probe$ext" script
)
round one
round two
cmp "$out/one/observed" "$out/two/observed"
observed=$(digest <"$out/one/observed")
# The reviewed transcript includes exit codes, reports, cache hit and trace identities.
# Only elapsed time and resident sizes vary. Both arrays must have four samples.
if [[ $observed != 2a5007d744f1eb1b05f378fed8627880a1c87328fce19fa983303785fd670d43 ]]; then
  cat "$out/one/observed" >&2
  exit 1
fi
test "$key" = "$(inputs | digest)"
printf '%s\t%s\t%s\t%s\t%s\n' "$target" "$mode" "$key" "$bins" "$observed"
