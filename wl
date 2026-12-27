#!/bin/sh
# Native commands use Capsule C. JVMs are launched for game and Playtest work.
set -eu
here=$(cd "$(dirname "$0")" && pwd)
export WL_SOURCE=$here
export WL_RUNTIME=${WL_RUNTIME:-${HOME:?}/.local/share/worldline/independent-3}
case "$WL_RUNTIME" in /*) ;; *) echo 'WL_RUNTIME must be an absolute path' >&2; exit 2;; esac
export WL_GAME=$WL_RUNTIME/game WL_ARCHIVE=$WL_RUNTIME/archive
# The receipt pins the bytes of historical JVM launchers. Their private
# environment slot always points at this installation, regardless of caller.
unset WORLDLINE2_EVIDENCE
export WORLDLINE2=$WL_GAME
if [ -z "${PLAYTEST_HOME:-}" ] && [ -d "$WL_RUNTIME/distribution/playtest" ]; then
  export PLAYTEST_HOME=$WL_RUNTIME/distribution/playtest
fi
export CAPSULE_C="${CAPSULE_C:-$here/../capsule-c}"
# Keep the native edit loop independent of the JVM.
case "${1:-}" in
  runtime)
    shift
    exec bash "$here/capsules/suite/oracle/runtime/runtime.sh" "$@" ;;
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
      *) unset WORLDLINE2 WL_GAME WL_ARCHIVE GAME_JDK WORLDLINE_SDK CLASSPATH ;;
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
        if [ "$#" -ne 3 ] || [ "$3" != --live ] || [ ! -d "$WL_GAME" ] || [ -z "${GAME_JDK:-}" ]; then
          echo "usage: install private game inputs and set GAME_JDK, then ./wl replay SUITE|--all --live" >&2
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
  watch|fast|chambers|build|shape|mutate|calibrate|time|moment|holdout|queue|record)
    exec "$CAPSULE_C/capc" "$@" ;;
esac

if [ -z "${JAVA_HOME:-}" ]; then
  if command -v javac >/dev/null; then
    JAVA_HOME=$(dirname "$(dirname "$(readlink -f "$(command -v javac)")")")
  else
    JAVA_HOME=${HOME:-/nonexistent}/.local/share/jdk/21
  fi
  export JAVA_HOME
fi
if [ "${1:-}" = proof ] && [ "${2:-}" = render ] || [ "${1:-}" = sensitivity ]; then
  gl=${WL_GL_PREFIX:-$HOME/.local/share/worldline/render-dev}
  if [ -r "$gl/include/EGL/egl.h" ]; then
    lib=$gl/lib/$(gcc -dumpmachine)
    export CPATH="$gl/include${CPATH:+:$CPATH}" LIBRARY_PATH="$lib${LIBRARY_PATH:+:$LIBRARY_PATH}"
    export LD_LIBRARY_PATH="$lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
  fi
fi
if [ "${1:-}" = jvm ]; then shift; exec bash "$here/capsules/suite/oracle/runtime/jvm.sh" "$@"; fi
exec bash "$here/capsules/chamber/oracle/native/run.sh" "$@"
