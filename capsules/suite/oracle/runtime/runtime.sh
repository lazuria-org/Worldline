#!/usr/bin/env bash
# Build the JVM adapters. Only the local install step needs the private game archive.
set -euo pipefail
umask 077
export LC_ALL=C.UTF-8
here=$WL_SOURCE/capsules/suite/oracle/runtime
source_dir=$WL_SOURCE/capsules/suite/oracle/proofs
base=$WL_RUNTIME
frozen=2544d324b92ad621c0e438ee07d9c8c02cd71d8fe3c2a5e0c86514986bfd8a1e
die() { echo "runtime: $*" >&2; exit 2; }
check_private() (
    cd "$1"
    [[ -f frozen.sha256 && ! -L frozen.sha256 ]] || die "missing private manifest"
    echo "$frozen  frozen.sha256" | sha256sum -c --quiet
    # A receipt must cover the complete input tree including directory links.
    find inputs game archive -type l -printf '%p %l\n' | sort | cmp "$here/runtime.links" -
    find inputs game archive ! -type l ! -type d -print0 | sort -z | xargs -0 sha256sum |
        cmp frozen.sha256 -
    echo "private inputs verified"
)
copy_private() (
    from=$(realpath -e "$1")
    dest=$2
    check_private "$from"
    [[ ! -e $dest && ! -L $dest ]] || die "destination already exists"
    mkdir -m 700 -- "$dest"
    cp -a "$from"/{inputs,game,archive,frozen.sha256} "$dest/"
    check_private "$dest"
)
playtest() (
    cd "$1"
    sha256sum -c --quiet <<'HASHES'
7ce7cceed689c77151369bf0df2cb51c2d934dd21f1032fdde4d9b26ee0b9b88  worldline-test-api-0.3.1.jar
b48bc1fc3d144f2ea2ea6a9c827d6d12efc3c63e2980b2b741ca49f492d0070b  worldline-test-runner-0.3.1.jar
863a2b14d253dbb930f3a4f8860e81571f5c919c636af0584befe919fc6628d0  worldline-test-provider-b173-server-lifecycle-0.3.1.jar
HASHES
)
# Materialize only the inputs of the reviewed Atlas revision. Do not silently mix
# the active verifier's evidence with a different historical research snapshot.
refresh() (
    cd "$base/src"
    work=$(mktemp -d "$base/refresh.XXXXXX")
    trap 'rm -rf -- "$work"' EXIT
    mkdir "$work"/{data,classes}
    cut -c67- research/inputs.sha256 | tar cf - -T - | tar xf - -C "$work/data"
    cp -R research/overlay/. "$work/data/"
    modules=( "$base/src"/.worldline/build/classes/* )
    cp=$(IFS=:; echo "${modules[*]}")
    javac -proc:none --release 21 -cp "$cp" -d "$work/classes" \
        research/java/worldline/atlas/*.java research/java/Snapshot.java
    cd "$work/data"
    sha256sum -c --quiet "$base/src/research/inputs.sha256"
    java -cp "$work/classes:$cp" Snapshot >"$work/new.atlas"
    sha256sum "$work/new.atlas"
    cmp "$work/new.atlas" "$WL_SOURCE/capsules/chamber/oracle/atlas/data.atlas"
    echo "Atlas reproduced"
)
unpack() (
    stage=$1
    (cd "$here"; sha256sum -c --quiet fixtures.sha256)
    tar cf - -C "$source_dir" . | tar xf - -C "$stage"
    tar xzf "$here/fixtures.tar.gz" -C "$stage" --keep-old-files
    (cd "$stage"; sha256sum --quiet -c sources.sha256)
)
sources() (
    cd "$base/src"
    cmp sources.sha256 "$source_dir/sources.sha256"
    sha256sum --quiet -c sources.sha256
)
build() (
    # Compile the JVM-only parts from the repository. No existing installation required.
    : "${GAME_JDK:?set GAME_JDK to the reviewed Java 8 JDK}"
    mkdir -p "$base"/{bin,build,distribution}
    if [[ ! -e $base/src ]]; then
        stage=$(mktemp -d "$base/sources.XXXXXX")
        unpack "$stage"
        mv -T "$stage" "$base/src"
    fi
    sources
    cd "$base/src"
    export WORLDLINE_GATE_CONTROL=$base/build
    out=$(mktemp -d "$base/build/compiler.XXXXXX")
    mkdir "$out"/{drivers,agent,hooks}
    javac -proc:none --release 21 -d "$out/drivers" \
        {gate,gate/pins,gate/crosscheck,gate/docvalues,oracles/harness,oracles/server-simulation,oracles/protocol,census/subsystems}/*.java \
        research/BuildProofs.java
    java -cp "$out/drivers" BuildProofs
    java playtest/packaging/PlaytestPackage.java
    playtest .worldline/dist/playtest
    refresh
    "$GAME_JDK/bin/javac" -proc:none -XDignore.symbol.file -d "$out/agent" \
        oracles/harness/HexDigest.java oracles/server-simulation/agent/*.java oracles/harness/sensitivity/agent/*.java
    "$GAME_JDK/bin/javac" -proc:none -d "$out/hooks" oracles/harness/sensitivity/*Hooks.java
    printf 'Premain-Class: AtlasAgent\n' >"$out/agent.mf"
    jar cfm "$out/lockstep-agent.jar" "$out/agent.mf" -C "$out/agent" .
    jar cf "$out/hooks.jar" -C "$out/hooks" .
    cp -R .worldline/dist/playtest "$base/distribution/"
    cp -R "$out"/{drivers,lockstep-agent.jar,hooks.jar} "$base/bin/"
    echo "JVM drivers and Playtest ready"
)
if [[ -n ${JAVA_HOME:-} ]]; then export PATH="$JAVA_HOME/bin:$PATH"; fi
case "${1:-}:$#" in
    sources:2) mkdir -m 700 -- "$2"; unpack "$2" ;;
    build:1) build ;;
    export:2) copy_private "$base" "$2" ;;
    install:2) copy_private "$2" "$base"; build ;;
    atlas:1) refresh ;;
    audit:1) check_private "$base"; sources; playtest "$base/distribution/playtest"; refresh ;;
    *) echo './wl runtime sources NEW_FOLDER | build | audit | atlas | export NEW_PRIVATE_FOLDER | install PRIVATE_FOLDER'
       [[ ${1:-} == --help ]] || exit 2 ;;
esac
