#!/bin/bash
# ask.sh SITUATIONS ANSWERS: the official server's own code for this stage.
exec bash "$(dirname "$0")/../../ground/oracle/stage.sh" java_math "$1" "$2"
