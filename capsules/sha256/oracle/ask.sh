#!/bin/bash
# ask.sh SITUATIONS ANSWERS: SHA-256 by Python's hashlib. The first answer is the identity of who answered.
exec python3 -I "$(dirname "$0")/hashes.py" "$1" "$2"
