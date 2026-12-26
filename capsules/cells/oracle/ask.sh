#!/bin/bash
# ask.sh SITUATIONS ANSWERS: the official server plays them.
exec bash "$(dirname "$0")/../../play/oracle/ask.sh" "$1" "$2" "$(dirname "$0")/.."
