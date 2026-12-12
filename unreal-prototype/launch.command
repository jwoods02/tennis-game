#!/bin/zsh
set -eu
cd "${0:A:h}"
engine="${UE_ROOT:-/Users/Shared/Epic Games/UE_5.9}/Engine"
project="$PWD/Baseline.uproject"
mkdir -p Content Saved
case "${1:-play}" in
  technique) mkdir -p Saved/Technique
    args=(/Game/Academy/California -game -windowed -ResX=960 -ResY=540 -nosplash -unattended -Technique "-abslog=$PWD/Saved/Technique/capture.log") ;;
  play) args=(/Game/Academy/California -game -windowed -ResX=1280 -ResY=720 -nosplash '-ExecCmds=t.MaxFPS 60' "-abslog=$PWD/Saved/Academy.log") ;;
  check) args=(/Game/Academy/California -game -windowed -ResX=1280 -ResY=720 -nosplash -unattended -BaselineCheck "-abslog=$PWD/Saved/Check.log") ;;
  controller) args=(/Engine/Maps/Entry -game -windowed -ResX=960 -ResY=720 -nosplash '-ExecCmds=t.MaxFPS 60' "-abslog=$PWD/Saved/Controller.log") ;;
  editor) args=(-ModelContextProtocolStartServer -ModelContextProtocolPort=18759) ;;
  *) echo "Usage: launch.command [play|check|controller|editor|technique]" >&2; exit 1 ;;
esac
"$engine/Build/BatchFiles/Mac/Build.sh" BaselineEditor Mac Development "-Project=$project" -WaitMutex -NoHotReload
if [[ ${1:-play} == technique ]]; then
  "$engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" "$project" "${args[@]}" > Saved/Technique/console.log 2>&1
  grep 'Technique .* 30:' Saved/Technique/capture.log
  exit
fi
if [[ ${1:-play} == check ]]; then
  "$engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" "$project" "${args[@]}" > Saved/CheckConsole.log 2>&1
  grep 'Baseline:' Saved/Check.log
  grep 'Practice simulation: passed' Saved/Check.log
  grep 'Baseline check: 2/2 in' Saved/Check.log
  exit
fi
open -n "$engine/Binaries/Mac/UnrealEditor.app" --args "$project" "${args[@]}"
