#!/bin/bash
# Build from the frozen probe sources. The marker class must be visible to each driver loader.
set -eu
cd "$1"
mkdir classes
clang -std=c11 -O2 -fPIC -shared -pthread -Wall -Wextra -Werror -Wno-unused-parameter \
  -I"$JAVA_HOME/include" -I"$JAVA_HOME/include/linux" meter.c -o meter.so
mkdir agent-src
cp Phases.java Span.java agent-src/
"$WL_SOURCE/wl" playtest bake agent agent-src classes
printf 'Premain-Class: Phases\nBoot-Class-Path: marker.jar\n' >manifest
(cd classes && "$JAVA_HOME/bin/jar" --create --file ../marker.jar --date=2020-01-01T00:00:00Z wl &&
 "$JAVA_HOME/bin/jar" --create --file ../phases.jar --date=2020-01-01T00:00:00Z --manifest ../manifest Phases*.class)
