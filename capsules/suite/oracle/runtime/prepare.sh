#!/usr/bin/env bash
# One writable working tree per JVM experiment, including mutable ledgers.
set -euo pipefail
base=${WL_RUNTIME:?}
target=${WL_TMP:?}/experiment
umask 077
cd "$base/src"
cmp sources.sha256 "$WL_ROOT/capsules/suite/oracle/proofs/sources.sha256"
sha256sum -c --quiet sources.sha256
mkdir "$target"
# Keep compiled modules, skip packaging intermediates. Only private raw traces
# supplement the repository evidence. A recording never edits either source.
cp -R census contracts evidence games gate loaders oracles platform playtest release toolchains "$target/"
(cd "$base/archive"; find evidence -name '*.trace' -print0 | tar cf - --null -T -) | tar xf - -C "$target"
ln -s "$base/inputs" "$target/local"
mkdir -p "$target/.worldline/gate"
cp -R .worldline/build "$target/.worldline/"
cp -R "$base/bin/drivers" "$target/.worldline/gate/classes"

# JVM protocol row keys enumerate tracked paths. Provide a local index of these
# inputs only. No history, working repository or client Git hooks are involved.
unset GIT_DIR GIT_WORK_TREE GIT_INDEX_FILE
cd "$target"
git -c init.defaultBranch=inputs init --template= -q
git -c core.autocrlf=false -c core.hooksPath=/dev/null add -- \
    census contracts evidence games gate loaders oracles platform playtest release toolchains ':(exclude)**/*.trace'
