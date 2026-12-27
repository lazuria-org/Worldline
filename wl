#!/bin/sh
# Native commands use Capsule C. The compatibility workbench needs Java 21.
set -eu
here=$(cd "$(dirname "$0")" && pwd)
export CAPSULE_C="${CAPSULE_C:-$here/../capsule-c}"
# Keep the native edit loop independent of the JVM.
case "${1:-}" in
  playtest)
    shift
    exec bash "$here/capsules/suite/oracle/playtest.sh" "$@" ;;
  sdk)
    shift
    exec bash "$here/capsules/suite/oracle/export.sh" "$@" ;;
  profile)
    shift
    t=$(mktemp -d /dev/shm/wl-profile-XXXXXX) || exit 2
    trap 'rm -rf "$t"' EXIT
    cp -R "$here/capsules/paired/oracle" "$t/oracle" || exit 2
    export WL_ROOT=$here WL_TMP=$t
    bash "$t/oracle/profile/command.sh" "$@"
    exit $? ;;
  baseline)
    if [ "$#" = 2 ] && { [ "$2" = --help ] || [ "$2" = -h ]; }; then
      echo './wl baseline client|server --live NEW_FOLDER [JOBS [CASE]]'
      exit 0
    fi ;;
esac
case "${1:-}" in
  check|gate)
    case " $* " in
      *" --live "*) ;;
      *) unset WORLDLINE2 WORLDLINE2_EVIDENCE GAME_JDK WORLDLINE_SDK CLASSPATH ;;
    esac
    sh "$here/wl" sdk --self || exit 2
    "$here/capsules/replay/oracle/run.sh" || exit 2
    sh "$here/wl" profile self || exit 2 ;;
  diff|verify|ask|replay|baseline|situations|unpack)
    # Native paths do not start the Java 21 workbench. Only live probes use the game JVM.
    t=$(mktemp -d /dev/shm/wl-native-XXXXXX) || exit 2
    trap 'rm -rf "$t"' EXIT
    case $1 in
      diff|verify) name=wl ;;
      baseline) name=paired ;;
      situations|unpack) name=questions ;;
      *) name=$1 ;;
    esac
    "$CAPSULE_C/capc" build "$here/capsules/$name" "$t/$name" >&2 || exit 2
    case $name in
      wl) "$t/wl" "$@" ;;
      questions)
        if [ "$#" = 2 ] && { [ "$2" = --help ] || [ "$2" = -h ]; }; then
          case $1 in
            situations) echo './wl situations world COUNT SEED FOLDER' ;;
            unpack) echo './wl unpack CASES FOLDER' ;;
          esac
        elif [ "$1" = situations ] && [ "$#" = 5 ]; then
          palette=$2/palette
          if [ "$2" = world ]; then palette=$here/capsules/replay/oracle/tank/palette; fi
          mkdir -p -- "$5" || exit 2
          "$t/questions" situations "$palette" "$3" "$4" "$5"
        elif [ "$1" = unpack ] && [ "$#" = 3 ]; then
          "$t/questions" "$@"
        else
          echo "usage: see ./wl $1 --help" >&2
          exit 2
        fi ;;
      paired)
        shift
        # A long batch must keep the same adapters and inputs while the checkout changes.
        cp -R "$here/capsules/paired/oracle" "$t/oracle" || exit 2
        "$t/oracle/run.sh" "$t/paired" "$@" ;;
      ask)
        shift
        if [ "$#" -ge 2 ]; then mkdir -p -- "$1"; fi
        "$t/ask" "$here/capsules/ask/oracle/server-b1.7.3.sh" "$@" ;;
      replay)
        if [ "$#" -ne 3 ] || [ "$3" != --live ] || [ -z "${WORLDLINE2:-}" ] || [ -z "${GAME_JDK:-}" ]; then
          echo "usage: set WORLDLINE2 and GAME_JDK, then ./wl replay SUITE|--all --live" >&2
          exit 2
        fi
        driver=$here/capsules/replay/oracle
        if [ "$2" = --all ]; then
          for table in "$driver"/history/*.tsv "$driver"/terrain.tsv "$driver"/world.tsv; do
            suite=${table##*/}; suite=${suite%.tsv}
            echo "replaying $suite" >&2
            "$driver/run.sh" "$suite" "$t/replay" "$t"
          done
        else
          "$driver/run.sh" "$2" "$t/replay" "$t"
        fi ;;
    esac
    exit $? ;;
  raw-echo) shift; exec "$CAPSULE_C/capc" echo "$@" ;;
  lab)
    if [ "$#" -eq 1 ]; then
      exec "$CAPSULE_C/capc" lab "$CAPSULE_C/examples/storage/capsules/transfer" --prove
    fi
    exec "$CAPSULE_C/capc" "$@" ;;
  watch|fast|build|shape|mutate|calibrate|time|moment|holdout|queue|record)
    exec "$CAPSULE_C/capc" "$@" ;;
esac

src=$here/capsules/chamber/oracle/bridge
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
