#!/usr/bin/env bash
# JVM experiment APIs and historical format readers, built from this checkout.
set -euo pipefail
modules=( "$WL_RUNTIME"/src/.worldline/build/classes/* )
[[ -d ${modules[0]} ]] || { echo 'run ./wl runtime build first' >&2; exit 2; }
classpath=$(IFS=:; echo "${modules[*]}")
exec "${JAVA_HOME:?}/bin/java" -cp "$classpath" worldline.cli.WorldlineCli "$@"
