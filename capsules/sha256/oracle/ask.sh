#!/bin/bash
# ask.sh SITUATIONS ANSWERS. Independent JDK provider, framed identity first.
if [ -z "${JAVA_HOME:-}" ] && ! command -v java >/dev/null; then
  JAVA_HOME=$HOME/.local/share/jdk/21
fi
exec "${JAVA_HOME:+$JAVA_HOME/bin/}java" "$(dirname "$0")/Hashes.java" "$1" "$2"
