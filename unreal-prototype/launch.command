#!/bin/zsh
set -eu
cd "${0:A:h}"
engine="${UE_ROOT:-/Users/Shared/Epic Games/UE_5.9}/Engine"
project="$PWD/Baseline.uproject"
mkdir -p Content Saved
verify_pose() {
  grep 'Evaluated athlete far=0' "$1"
  if grep -m1 -E 'Animation (missed evaluation|mismatch)' "$1"; then exit 1; fi
}
case "${1:-play}" in
  library)
    folder="$PWD/Saved/Library"
    catalog_log="$folder/catalog.log"
    for flag in "${@:2}"; do
      case "$flag" in
        -OpenStance) catalog_log="$folder/catalog-open.log" ;;
        -PreviousMotion) catalog_log="$folder/catalog-previous.log" ;;
      esac
    done
    mkdir -p "$folder"
    args=(/Game/Academy/California -game -Rally -RallyCheck -DriveReview -AuditOnly -Library -unattended -nosplash -nullrhi
      '-ExecCmds=t.MaxFPS 0' "-abslog=$catalog_log" "${@:2}") ;;
  drives)
    [[ ${2:-} == court || ${2:-} == rear ]] || { echo "Usage: launch.command drives court|rear [-AuditOnly] [-LegacyPose]"; exit 1; }
    folder="$PWD/Saved/Drives/$2"
    mkdir -p "$folder"
    args=(/Game/Academy/California -game -Rally -RallyCheck -DriveReview -unattended -nosplash -windowed -ResX=1280 -ResY=720
      '-ExecCmds=t.MaxFPS 120,r.ScreenPercentage 100,r.DynamicRes.OperationMode 0,r.MotionBlurQuality 0,r.AntiAliasingMethod 1,r.FXAA.Quality 5' "-abslog=$folder/run.log" "${@:3}")
    if [[ $2 == court ]]; then args+=(-CourtLevel); fi ;;
  footwork)
    [[ ${2:-} == [ABC] && ( ${3:-} == court || ${3:-} == rally || ${3:-} == grip ) ]] || { echo "Usage: launch.command footwork A|B|C court|rally|grip"; exit 1; }
    if [[ $2 != A && ! -f "Saved/Footwork/$2.csv" ]]; then echo "Generate $2.csv first. See docs/animation.md."; exit 1; fi
    folder="$PWD/Saved/Footwork/$2-$3"
    mkdir -p "$folder"
    args=(/Game/Academy/California -game -Rally -RallyCheck "-FootworkStudy=$2" -unattended -nosplash -windowed -ResX=1280 -ResY=720
      '-ExecCmds=t.MaxFPS 120,r.ScreenPercentage 100,r.DynamicRes.OperationMode 0,r.MotionBlurQuality 0,r.AntiAliasingMethod 1,r.FXAA.Quality 5' "-abslog=$folder/run.log")
    if [[ $3 == court ]]; then args+=(-CourtLevel); fi
    if [[ $3 == grip ]]; then args+=(-GripCamera); fi ;;
  rally|rallycheck)
    mkdir -p Saved/Frames
    case "${2:-720p}" in
      720p) display=(-ResX=1280 -ResY=720 '-ExecCmds=t.MaxFPS 60') ;;
      1080p) display=(-ResX=1920 -ResY=1080 '-ExecCmds=t.MaxFPS 60,r.ScreenPercentage 100,r.DynamicRes.OperationMode 0,r.MotionBlurQuality 0,r.AntiAliasingMethod 1,r.FXAA.Quality 5') ;;
      *) echo "Usage: launch.command $1 [720p|1080p]" >&2; exit 1 ;;
    esac
    args=(/Game/Academy/California -game -Rally -windowed "${display[@]}" -nosplash "-abslog=$PWD/Saved/$1.log")
    if [[ $1 == rallycheck ]]; then args+=(-RallyCheck -unattended); fi
    args+=("${@:3}") ;;
  hybrid|audit) mkdir -p Saved/Hybrid
    args=(/Game/Academy/California -game -Rig -Technique -CapturePose -HybridReview -windowed -ResX=960 -ResY=540 -nosplash -unattended "-abslog=$PWD/Saved/Hybrid/${1}.log")
    if [[ $1 == audit ]]; then args+=(-AuditOnly); fi ;;
  capture) mkdir -p Saved/Capture
    args=(/Game/Academy/California -game -Rig -Technique -CapturePose -windowed -ResX=960 -ResY=540 -nosplash -unattended "-abslog=$PWD/Saved/Capture/capture.log") ;;
  timing) mkdir -p Saved/Timing
    args=(/Game/Academy/California -game -Rig -Technique -Timing -windowed -ResX=960 -ResY=540 -nosplash -unattended "-abslog=$PWD/Saved/Timing/capture.log") ;;
  rig) args=(/Game/Academy/California -game -Rig -windowed -ResX=1440 -ResY=810 -nosplash '-ExecCmds=t.MaxFPS 60' "-abslog=$PWD/Saved/RigPlay.log") ;;
  rigcheck) mkdir -p Saved/Rig
    args=(/Game/Academy/California -game -Rig -Technique -windowed -ResX=960 -ResY=540 -nosplash -unattended "-abslog=$PWD/Saved/Rig/capture.log") ;;
  technique) mkdir -p Saved/Technique
    args=(/Game/Academy/California -game -windowed -ResX=960 -ResY=540 -nosplash -unattended -Technique "-abslog=$PWD/Saved/Technique/capture.log") ;;
  play) args=(/Game/Academy/California -game -windowed -ResX=1280 -ResY=720 -nosplash '-ExecCmds=t.MaxFPS 60' "-abslog=$PWD/Saved/Academy.log") ;;
  check) args=(/Game/Academy/California -game -windowed -ResX=1280 -ResY=720 -nosplash -unattended -BaselineCheck "-abslog=$PWD/Saved/Check.log") ;;
  controller) args=(/Engine/Maps/Entry -game -windowed -ResX=960 -ResY=720 -nosplash '-ExecCmds=t.MaxFPS 60' "-abslog=$PWD/Saved/Controller.log") ;;
  editor) args=(-ModelContextProtocolStartServer -ModelContextProtocolPort=18759) ;;
  *) echo "Usage: launch.command [rally|rallycheck|library|drives|footwork|play|check|controller|editor|technique|rig|rigcheck|timing|capture|hybrid|audit]" >&2; exit 1 ;;
esac
"$engine/Build/BatchFiles/Mac/Build.sh" BaselineEditor Mac Development "-Project=$project" -WaitMutex -NoHotReload
if [[ ${1:-play} == footwork || ${1:-play} == drives || ${1:-play} == library ]]; then
  "$engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" "$project" "${args[@]}" > "$folder/console.log" 2>&1
  if [[ $1 == library ]]; then
    verify_pose "$catalog_log"
    grep 'Drives complete:' "$catalog_log"
    exit
  fi
  verify_pose "$folder/run.log"
  if [[ $1 == drives ]]; then grep 'Drives complete:' "$folder/run.log"
  else grep 'StudyPose 464 ' "$folder/run.log"; fi
  exit
fi
if [[ ${1:-play} == rallycheck ]]; then
  "$engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" "$project" "${args[@]}" > Saved/RallyConsole.log 2>&1
  verify_pose Saved/rallycheck.log
  grep 'Evaluated athlete far=1' Saved/rallycheck.log
  grep 'Rally pacing:' Saved/rallycheck.log
  grep 'Rally playback:' Saved/rallycheck.log
  exit
fi
if [[ ${1:-play} == hybrid || ${1:-play} == audit ]]; then
  "$engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" "$project" "${args[@]}" > Saved/Hybrid/console.log 2>&1
  verify_pose "Saved/Hybrid/$1.log"
  grep 'Rig loaded' "Saved/Hybrid/$1.log"
  grep 'Technique .* 30:' "Saved/Hybrid/$1.log"
  exit
fi
if [[ ${1:-play} == capture ]]; then
  "$engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" "$project" "${args[@]}" > Saved/Capture/console.log 2>&1
  grep 'Rig loaded' Saved/Capture/capture.log
  grep 'Technique .* 30:' Saved/Capture/capture.log
  exit
fi
if [[ ${1:-play} == timing ]]; then
  "$engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" "$project" "${args[@]}" > Saved/Timing/console.log 2>&1
  grep 'Rig loaded' Saved/Timing/capture.log
  grep 'Technique .* 30:' Saved/Timing/capture.log
  exit
fi
if [[ ${1:-play} == rigcheck ]]; then
  "$engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" "$project" "${args[@]}" > Saved/Rig/console.log 2>&1
  grep 'Rig loaded' Saved/Rig/capture.log
  grep 'Technique .* 30:' Saved/Rig/capture.log
  exit
fi
if [[ ${1:-play} == technique ]]; then
  "$engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" "$project" "${args[@]}" > Saved/Technique/console.log 2>&1
  grep 'Technique .* 30:' Saved/Technique/capture.log
  exit
fi
if [[ ${1:-play} == check ]]; then
  "$engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" "$project" "${args[@]}" > Saved/CheckConsole.log 2>&1
  verify_pose Saved/Check.log
  grep 'Baseline:' Saved/Check.log
  grep 'Practice simulation: passed' Saved/Check.log
  grep 'Rally simulation: passed' Saved/Check.log
  grep 'Movement simulation: passed' Saved/Check.log
  grep 'Stress simulation: passed' Saved/Check.log
  grep 'Baseline check: 2/2 in' Saved/Check.log
  exit
fi
open -n "$engine/Binaries/Mac/UnrealEditor.app" --args "$project" "${args[@]}"
