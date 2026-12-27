#!/bin/bash
# Run the reviewed Playtest distribution in the caller's project directory.
set -eu
dist=${PLAYTEST_HOME:-$HOME/.local/share/playtest/0.3.1}
jar=$dist/worldline-test-runner-0.3.1.jar
digest=b48bc1fc3d144f2ea2ea6a9c827d6d12efc3c63e2980b2b741ca49f492d0070b
jdk=${JAVA_HOME:-$HOME/.local/share/jdk/21}
if [[ ! -f $jar || ! -x $jdk/bin/java ]]; then
  echo 'Playtest requires JDK 21 in JAVA_HOME and the 0.3.1 distribution in PLAYTEST_HOME.' >&2
  exit 101
fi
actual=$(sha256sum <"$jar") || exit 101
if [[ ${actual%% *} != "$digest" ]]; then
  echo 'Unrecognized Playtest runner. Check the distribution against the reviewed build.' >&2
  exit 101
fi
exec "$jdk/bin/java" -cp "$jar" worldline.cli.SpecRun "$@"
