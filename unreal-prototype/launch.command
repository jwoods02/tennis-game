#!/bin/zsh
set -eu
cd "${0:A:h}"
engine="${UE_ROOT:-/Users/Shared/Epic Games/UE_5.9}/Engine"
project="$PWD/Baseline.uproject"
mkdir -p Content Saved
case "${1:-play}" in
  play) args=(/Game/Academy/California -game -windowed -ResX=1280 -ResY=720 -nosplash '-ExecCmds=t.MaxFPS 60' "-abslog=$PWD/Saved/Academy.log") ;;
  controller) args=(/Engine/Maps/Entry -game -windowed -ResX=960 -ResY=720 -nosplash '-ExecCmds=t.MaxFPS 60' "-abslog=$PWD/Saved/Controller.log") ;;
  editor) args=(-ModelContextProtocolStartServer -ModelContextProtocolPort=18759) ;;
  *) echo "Usage: launch.command [play|controller|editor]" >&2; exit 1 ;;
esac
"$engine/Build/BatchFiles/Mac/Build.sh" BaselineEditor Mac Development "-Project=$project" -WaitMutex
open -n "$engine/Binaries/Mac/UnrealEditor.app" --args "$project" "${args[@]}"
