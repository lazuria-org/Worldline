#!/bin/bash
# This file is the standalone consumer entry point. Paths belong to the caller.
set -euo pipefail
trap 'echo "worldline: incomplete run" >&2; exit 2' ERR
here=$(cd "$(dirname "$0")" && pwd)
(cd "$here"; sha256sum --status -c SHA256SUMS)
if [[ $# == 1 && $1 == version ]]; then echo worldline-v1; exit 0; fi
if [[ ${1:-} == playtest ]]; then shift; exec "$here/playtest" "$@"; fi
if [[ $# != 3 || $1 != check ]]; then echo 'usage: wl version | wl playtest ... | wl check PRODUCT.jar PROBE.jar' >&2; exit 2; fi
if [[ ! -x ${JAVA_HOME:-}/bin/java || -z ${JAVA_HOME:-} ]]; then echo 'set JAVA_HOME to the test JDK' >&2; exit 2; fi
jdk=$(realpath "$JAVA_HOME")
unset JAVA_TOOL_OPTIONS _JAVA_OPTIONS JDK_JAVA_OPTIONS CLASSPATH
work=$(mktemp -d /dev/shm/wl-observe-XXXXXX)
trap 'rm -rf "$work"' EXIT
cp -- "$2" "$work/product.jar"
cp -- "$3" "$work/driver.jar"
data=src/playtest/resources
# Unmigrated v1 projects can still run. Never mix old and new answers.
if [[ ! -e src/playtest && -d worldline ]]; then
  echo 'Legacy v1 inputs. Move both TSV files to src/playtest/resources.' >&2
  data=worldline
fi
cp -- "$data"/{moments,expected}.tsv "$here"/{probe.jar,suite,SHA256SUMS} "$work/"
cd "$work"
vm=$jdk/lib/server/libjvm.so
if [[ ! -f $vm ]]; then vm=$jdk/jre/lib/amd64/server/libjvm.so; fi
sha256sum "$jdk/bin/java" "$jdk/release" "$vm" product.jar driver.jar probe.jar suite moments.tsv expected.tsv SHA256SUMS >identity
for repeat in one two; do
  mkdir "$repeat"
  cp moments.tsv "$repeat/"
  (cd "$repeat"; timeout 30 "$jdk/bin/java" -cp ../probe.jar:../driver.jar:../product.jar worldline.Recorder >&2)
done
sha256sum --status -c identity
cat identity
sha256sum one/observed two/observed
rc=0
./suite moments.tsv expected.tsv one/observed two/observed || rc=$?
case $rc in 0|1) exit "$rc";; *) exit 2;; esac
