#!/bin/sh
# One entry for the b1.7.3 development tools. Game code stays in C capsules.
set -eu
here=$(cd "$(dirname "$0")" && pwd)
export CAPSULE_C="${CAPSULE_C:-$here/../capsule-c}"
exec python3 -B "$here/capsules/chamber/oracle/guide.py" "$@"
