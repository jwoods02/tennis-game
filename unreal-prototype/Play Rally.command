#!/bin/zsh
set -eu
cd "${0:A:h}"
exec ./launch.command rally 1080p -MixFeeds -CourtPace -Competitive -RallySeed=380119 "$@"
