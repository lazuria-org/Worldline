#!/bin/bash
# ask.sh SITUATIONS ANSWERS: the official server's own code for this stage.
exec bash "$(dirname "$0")/../../ground/oracle/stage.sh" climate "$1" "$2"
