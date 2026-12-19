#!/bin/zsh
set -eu
cd "${0:A:h}"
exec ./launch.command movement "$@"
