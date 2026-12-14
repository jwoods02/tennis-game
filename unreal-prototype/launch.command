#!/bin/zsh
set -eu
cd "${0:A:h}"
engine="${UE_ROOT:-/Users/Shared/Epic Games/UE_5.9}/Engine"
editor="$engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor"
project="$PWD/Baseline.uproject"
court=("$project" /Game/Academy/California -game -nosplash)
headless=(-nullrhi -unattended '-ExecCmds=t.MaxFPS 0' -ModelContextProtocolPort=18761)
sharp='r.ScreenPercentage 100,r.DynamicRes.OperationMode 0,r.MotionBlurQuality 0,r.AntiAliasingMethod 1,r.FXAA.Quality 5'
screen=(-windowed -ResX=1920 -ResY=1080 "-ExecCmds=t.MaxFPS 60,$sharp")
mode="${1:-rally}"
if (( $# )); then shift; fi

usage() {
  print -u2 'Usage: launch.command [recorded [film] | capture [film [takes.opt]] | rally | check [accept] | drills [film] | rallycheck [film] | editor] [engine flags]'
  exit 1
}

# Replay a scripted session, then check every pose it drew.
replay() {
  local name=$1 finish=$2
  local -a script=(${=3})
  shift 3
  local folder="$PWD/Saved/$name" log="$PWD/Saved/$name/run.log"
  local -a view=($headless)
  local film=0
  if [[ ${1:-} == film ]]; then
    shift; film=1
    command -v ffmpeg >/dev/null || { print -u2 'Install ffmpeg to make films.'; exit 1; }
    view=(${screen:#-Res*} -ResX=1280 -ResY=720 -unattended -Film)
    rm -rf "$folder/Frames"
  fi
  mkdir -p "$folder"
  "$editor" $court $view -ExportMotion "-abslog=$log" $script "$@" > "$folder/console.log" 2>&1
  if grep -m1 -E 'Animation (missed evaluation|mismatch)|LogTemp: Error: (Missing|Cannot|Baseline)' "$log"; then exit 1; fi
  grep "$finish" "$log" || { print -u2 "Incomplete run. See $log"; exit 1; }
  if (( film )); then
    ffmpeg -v error -y -framerate 60 -start_number 1 -i "$folder/Frames/Frame%d.png" -an \
      -c:v libx264 -crf 18 -pix_fmt yuv420p -movflags +faststart "$folder/$name.mp4"
    rm -rf "$folder/Frames"
    print "Film: $folder/$name.mp4"
  fi
  python3 -B Scripts/check_poses.py "$log"
}

# Film every take in a capture file, one MP4 each. Defaults to the shipped takes.
film_capture() {
  local folder="$PWD/Saved/Capture"
  local -a takes=()
  if [[ ${1:-} == *.opt ]]; then takes=("-CaptureFile=${1:A}"); shift; fi
  command -v ffmpeg >/dev/null || { print -u2 'Install ffmpeg to make films.'; exit 1; }
  rm -rf "$folder/Frames" "$folder"/Take*.mp4(N)
  mkdir -p "$folder"
  "$editor" $court ${screen:#-Res*} -ResX=1280 -ResY=720 -unattended -ContinuousCapture -Film $takes \
    "-abslog=$folder/run.log" "$@" > "$folder/console.log" 2>&1
  grep 'Capture film:' "$folder/run.log" || { print -u2 "Incomplete run. See $folder/run.log"; exit 1; }
  for frames in "$folder"/Frames/Take*(/N); do
    ffmpeg -v error -y -framerate 60 -start_number 1 -i "$frames/Frame%d.png" -an \
      -c:v libx264 -crf 16 -pix_fmt yuv420p -movflags +faststart "$folder/${frames:t}.mp4"
  done
  rm -rf "$folder/Frames"
  print "Films: $folder/Take*.mp4"
}

[[ $mode == (recorded|capture|rally|check|drills|rallycheck|editor) ]] || usage
"$engine/Build/BatchFiles/Mac/Build.sh" BaselineEditor Mac Development "-Project=$project" -WaitMutex -NoHotReload
mkdir -p Saved
case $mode in
  capture)
    if [[ ${1:-} == film ]]; then shift; film_capture "$@"
    else open -n "${editor%/Contents/*}" --args $court $screen -ContinuousCapture "-abslog=$PWD/Saved/capture.log" "$@"
    fi ;;
  recorded)
    if [[ ${1:-} == film ]]; then
      shift
      folder="$PWD/Saved/Recorded"
      rm -rf "$folder/Frames"; mkdir -p "$folder"
      "$editor" $court ${screen:#-Res*} -ResX=1280 -ResY=720 -unattended -RecordedRally -AutoPlay -Film -ReviewSeconds=40 \
        "-abslog=$folder/run.log" "$@" > "$folder/console.log" 2>&1
      grep 'Recorded playback:' "$folder/run.log" || { print -u2 "Incomplete run. See $folder/run.log"; exit 1; }
      ffmpeg -v error -y -framerate 60 -start_number 1 -i "$folder/Frames/Frame%d.png" -an \
        -c:v libx264 -crf 18 -pix_fmt yuv420p -movflags +faststart "$folder/Recorded.mp4"
      rm -rf "$folder/Frames"
      print "Film: $folder/Recorded.mp4"
    else open -n "${editor%/Contents/*}" --args $court $screen -RecordedRally "-abslog=$PWD/Saved/recorded.log" "$@"
    fi ;;
  rally) open -n "${editor%/Contents/*}" --args $court $screen "-abslog=$PWD/Saved/rally.log" "$@" ;;
  editor) open -n "${editor%/Contents/*}" --args "$project" -ModelContextProtocolStartServer -ModelContextProtocolPort=18759 "$@" ;;
  check)
    accept=()
    if [[ ${1:-} == accept ]]; then accept=(--accept); shift; fi
    "$editor" $court $headless -BaselineCheck "-abslog=$PWD/Saved/Check.log" "$@" > Saved/CheckConsole.log 2>&1
    python3 -B Scripts/check_report.py Saved/Check.log $accept ;;
  drills) replay Drills 'Drives complete:' '-Drills' "$@" ;;
  rallycheck) replay Rally 'Rally playback:' '-RallyCheck -Competitive -RallySeed=380119 -ReviewSeconds=33.005 -Continuous' "$@" ;;
esac
