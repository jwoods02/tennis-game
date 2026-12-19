#!/bin/zsh
set -eu
cd "${0:A:h}"
engine="${UE_ROOT:-/Users/Shared/Epic Games/UE_5.9}/Engine"
editor="$engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor"
project="$PWD/Baseline.uproject"
court=("$project" /Game/Academy/California -game -nosplash)
if revision=$(git rev-parse --short=12 HEAD 2>/dev/null); then
  git diff --quiet HEAD -- . || revision+="-dirty"
  court+=("-PlaytestRevision=$revision")
fi
headless=(-nullrhi -unattended -nosound '-ExecCmds=t.MaxFPS 0' -ModelContextProtocolPort=18761)
sharp='r.ScreenPercentage 100,r.DynamicRes.OperationMode 0,r.MotionBlurQuality 0,r.AntiAliasingMethod 1,r.FXAA.Quality 5'
screen=(-windowed -ResX=1920 -ResY=1080 "-ExecCmds=t.MaxFPS 60,$sharp")
mode="${1:-rally}"
if (( $# )); then shift; fi

usage() {
  print -u2 'Usage: launch.command [athlete [bake | check | film] | rally | recorded [film | check | drills [film]] | compare [bake | check] | match [bake | check] | movement [bake | check] | capture [film [takes.opt]] | practicecheck [screens] | check [accept] | editor] [engine flags]'
  exit 1
}

# Replay a scripted session and check its animation trace.
replay() {
  local finish=$1
  local -a script=(${=2})
  shift 2
  local folder="$PWD/Saved/Recorded" log="$PWD/Saved/Recorded/run.log"
  local -a view=($headless)
  local film=0
  if [[ ${1:-} == film ]]; then
    shift; film=1
    command -v ffmpeg >/dev/null || { print -u2 'Install ffmpeg to make films.'; exit 1; }
    view=(${screen:#-Res*} -ResX=1280 -ResY=720 -unattended -nosound -Film)
    rm -rf "$folder/Frames"
  fi
  mkdir -p "$folder"
  "$editor" $court $view "-abslog=$log" $script "$@" > "$folder/console.log" 2>&1
  if grep -m1 -E 'LogTemp: Error: (Missing|Cannot|Baseline)' "$log"; then exit 1; fi
  grep "$finish" "$log" || { print -u2 "Incomplete run. See $log"; exit 1; }
  if (( film )); then
    ffmpeg -v error -y -framerate 60 -start_number 1 -i "$folder/Frames/Frame%d.png" -an \
      -c:v libx264 -crf 18 -pix_fmt yuv420p -movflags +faststart "$folder/Recorded.mp4"
    rm -rf "$folder/Frames"
    print "Film: $folder/Recorded.mp4"
  fi
  python3 -B Scripts/check_recorded.py "$log"
}

# Film every take in a capture file, one MP4 each. Defaults to the shipped takes.
film_capture() {
  local folder="$PWD/Saved/Capture"
  local -a takes=()
  if [[ ${1:-} == *.opt ]]; then takes=("-CaptureFile=${1:A}"); shift; fi
  command -v ffmpeg >/dev/null || { print -u2 'Install ffmpeg to make films.'; exit 1; }
  rm -rf "$folder/Frames" "$folder"/Take*.mp4(N)
  mkdir -p "$folder"
  "$editor" $court ${screen:#-Res*} -ResX=1280 -ResY=720 -unattended -nosound -ContinuousCapture -Film $takes \
    "-abslog=$folder/run.log" "$@" > "$folder/console.log" 2>&1
  grep 'Capture film:' "$folder/run.log" || { print -u2 "Incomplete run. See $folder/run.log"; exit 1; }
  for frames in "$folder"/Frames/Take*(/N); do
    ffmpeg -v error -y -framerate 60 -start_number 1 -i "$frames/Frame%d.png" -an \
      -c:v libx264 -crf 16 -pix_fmt yuv420p -movflags +faststart "$folder/${frames:t}.mp4"
  done
  rm -rf "$folder/Frames"
  print "Films: $folder/Take*.mp4"
}

[[ $mode == (athlete|recorded|capture|compare|match|movement|rally|practicecheck|check|editor) ]] || usage
build=("$engine/Build/BatchFiles/Mac/Build.sh" BaselineEditor Mac Development "-Project=$project" -WaitMutex -NoHotReload)
if [[ $mode == athlete ]]; then build+=(-MaxParallelActions=4); fi
"${build[@]}"
mkdir -p Saved
case $mode in
  athlete)
    assets=Content/MovementStudy
    rebuild=0
    for asset in AthleteSkeleton AthletePlayer AthleteOpponent M_AthleteKit AthleteReady AthleteSteps \
                 AthleteSchema AthleteReadyDB AthleteChaseDB AthleteRecoveryDB ChooseAthlete ABP_Athlete; do
      [[ -s $assets/$asset.uasset ]] || rebuild=1
    done
    for input in Content/Player/{Athlete.opt,Athlete.skin,M_Player.uasset} \
                 Source/Baseline/{BakeMovementCommandlet.cpp,BakeTennisGraph.cpp,BakeTennisGraph.h,AthletePose.cpp,AthleteBank.cpp,TennisAthlete.h,TennisAnimInstance.h,CourtRig.h,PlayerSkin.h,PlayerKinematics.h,Skin.cpp,Grasp.h,ContinuousCapture.cpp}; do
      [[ $input -nt $assets/ABP_Athlete.uasset ]] && rebuild=1
    done
    if (( rebuild )) || [[ ${1:-} == bake ]]; then
      mkdir -p "$assets"
      "$editor" "$project" -run=BakeMovement -AthleteGraph -DisablePlugins=AndroidFileServer -NoSaveConfig \
        -nullrhi -unattended -nosound -nop4 "-abslog=$PWD/Saved/athlete-bake.log"
    fi
    [[ ${1:-} != bake ]] || exit 0
    court+=(-AthleteEngine -ModelContextProtocolPort=18769 -DisablePlugins=AndroidFileServer -NoSaveConfig -nop4)
    mkdir -p Saved/Athlete
    if [[ ${1:-} == (check|film) ]]; then
      view=(-nullrhi -unattended -nosound '-ExecCmds=t.MaxFPS 0')
      output=$1
      if [[ $output == film ]]; then
        command -v ffmpeg >/dev/null || { print -u2 'Install ffmpeg to make films.'; exit 1; }
        view=(${screen:#-Res*} -ResX=1280 -ResY=720 -unattended -nosound -Film)
      else
        "$editor" "$project" -run=BakeMovement -CheckAthletes -AthletePoints=100 -AthleteTrace \
          -DisablePlugins=AndroidFileServer -NoSaveConfig -nullrhi -unattended -nosound -nop4 \
          "-abslog=$PWD/Saved/Athlete/simulation.log" > Saved/Athlete/simulation-console.log 2>&1
        grep 'Athlete simulation passed' Saved/Athlete/simulation.log
        "$editor" $court $view -PracticeCheck -RallySeed=380119 "-abslog=$PWD/Saved/Athlete/inputs.log" \
          > Saved/Athlete/inputs-console.log 2>&1
        grep 'Practice playback: passed' Saved/Athlete/inputs.log
      fi
      shift
      "$editor" $court $view -LabCheck -AthleteTrace -RallyCheck -Competitive -RallySeed=380119 -Continuous \
        -ReviewSeconds=33.005 "-abslog=$PWD/Saved/Athlete/rally.log" "$@" > Saved/Athlete/rally-console.log 2>&1
      python3 -B Scripts/check_athlete.py Saved/Athlete/rally.log
      if [[ $output == film ]]; then
        ffmpeg -v error -y -framerate 60 -start_number 1 -i Saved/Athlete/Frames/Frame%d.png \
          -f s16le -ar 24000 -ac 2 -i Saved/Athlete/Frames/Court.pcm -shortest \
          -frames:v 1980 -c:v libx264 -crf 17 -pix_fmt yuv420p -c:a aac -b:a 144k \
          -movflags +faststart Saved/Athlete/Whole-Body-Rally.mp4
        print "Film: $PWD/Saved/Athlete/Whole-Body-Rally.mp4"
      fi
    else
      open -n "${editor%/Contents/*}" --args $court $screen "-abslog=$PWD/Saved/Athlete/play.log" "$@"
    fi ;;
  compare|match|movement)
    assets=Content/MovementStudy
    rebuild=0
    for asset in CourtAthlete CourtSkeleton Recorded Grounded M_CourtKit; do
      [[ -s $assets/$asset.uasset ]] || rebuild=1
    done
    for input in Content/Player/{Continuous.opt,Athlete.skin,M_Player.uasset} \
                 Source/Baseline/{BakeMovementCommandlet.cpp,CourtRig.h,ContinuousCapture.cpp,PlayerSkin.h,Skin.cpp,PlayerKinematics.h}; do
      [[ $input -nt $assets/Grounded.uasset ]] && rebuild=1
    done
    if (( rebuild )) || [[ ${1:-} == bake ]]; then
      mkdir -p "$assets"
      "$editor" "$project" -run=BakeMovement -DisablePlugins=AndroidFileServer -NoSaveConfig -nullrhi -unattended -nosound -nop4 "-abslog=$PWD/Saved/bake.log"
    fi
    if [[ $mode == (movement|match) ]]; then
      for asset in MovementSkeleton MovementPlayer CourtSteps StepSchema StepDatabase; do
        [[ -s $assets/$asset.uasset ]] || rebuild=1
      done
      for input in Content/Player/{Rally,Runs}.opt Source/Baseline/{RecordedRally.cpp,RecordedRally.h,Grasp.h} $assets/Grounded.uasset; do
        [[ $input -nt $assets/StepDatabase.uasset ]] && rebuild=1
      done
      if (( rebuild )) || [[ ${1:-} == bake ]]; then
        "$editor" "$project" -run=BakeMovement -Steps -DisablePlugins=AndroidFileServer -NoSaveConfig -nullrhi -unattended -nosound -nop4 "-abslog=$PWD/Saved/steps.log"
      fi
      if [[ $mode == match ]]; then
        for asset in MatchOpponent ReadyLoop TennisActions TennisSchema ReadyDB ChaseDB RecoveryDB ChooseFootwork ABP_Tennis; do
          [[ -s $assets/$asset.uasset ]] || rebuild=1
        done
        for input in Content/Player/Slices.opt Source/Baseline/{BakeTennisGraph.cpp,TennisAnimInstance.h} $assets/StepDatabase.uasset; do
          [[ $input -nt $assets/ABP_Tennis.uasset ]] && rebuild=1
        done
        if (( rebuild )) || [[ ${1:-} == bake ]]; then
          "$editor" "$project" -run=BakeMovement -MatchGraph -DisablePlugins=AndroidFileServer -NoSaveConfig -nullrhi -unattended -nosound -nop4 "-abslog=$PWD/Saved/graph-bake.log"
        fi
        [[ ${1:-} != bake ]] || exit 0
        court+=(-MovementLab -TennisGraph -ModelContextProtocolPort=18765)
        if [[ ${1:-} == check ]]; then
          shift
          "$editor" $court ${screen:#-Res*} -ResX=1280 -ResY=720 -LabCheck -unattended -nosound -RallyCheck -Competitive \
            -RallySeed=380119 -Continuous -ReviewSeconds=33.005 "-abslog=$PWD/Saved/match-check.log" "$@"
          grep 'Tennis graph passed' Saved/match-check.log
          python3 -B Scripts/check_recorded.py Saved/match-check.log
        else
          open -n "${editor%/Contents/*}" --args $court $screen "-abslog=$PWD/Saved/match.log" "$@"
        fi
        exit 0
      fi
      if [[ ${1:-} == check ]]; then
        shift
        "$editor" $court ${screen:#-Res*} -ResX=1280 -ResY=720 -MovementLab -LabCheck -ModelContextProtocolPort=18763 -unattended -nosound \
          -RallyCheck -Competitive -RallySeed=380119 -Continuous -ReviewSeconds=33.005 "-abslog=$PWD/Saved/movement-check.log" "$@"
        grep 'Movement Lab passed' Saved/movement-check.log
        python3 -B Scripts/check_recorded.py Saved/movement-check.log
      elif [[ ${1:-} != bake ]]; then
        open -n "${editor%/Contents/*}" --args $court $screen -MovementLab "-abslog=$PWD/Saved/movement.log" "$@"
      fi
      exit 0
    fi
    [[ ${1:-} != bake ]] || exit 0
    if [[ ${1:-} == check ]]; then
      "$editor" $court $screen -ContinuousCapture -CompareMovement -CompareCheck -unattended -nosound "-abslog=$PWD/Saved/compare-check.log"
      grep 'Movement comparison passed' Saved/compare-check.log
    else
      open -n "${editor%/Contents/*}" --args $court $screen -ContinuousCapture -CompareMovement "-abslog=$PWD/Saved/compare.log" "$@"
    fi ;;
  capture)
    if [[ ${1:-} == film ]]; then shift; film_capture "$@"
    else open -n "${editor%/Contents/*}" --args $court $screen -ContinuousCapture "-abslog=$PWD/Saved/capture.log" "$@"
    fi ;;
  rally|recorded)
    if [[ ${1:-} == drills ]]; then
      shift
      replay 'Drives complete:' '-Drills' "$@"
    elif [[ ${1:-} == (film|check) ]]; then
      if [[ $1 == check ]]; then shift; fi
      replay 'Rally playback:' '-RallyCheck -Competitive -RallySeed=380119 -Continuous -ReviewSeconds=33.005' "$@"
    else open -n "${editor%/Contents/*}" --args $court $screen -RallySeed=380119 "-abslog=$PWD/Saved/$mode.log" "$@"
    fi ;;
  editor) open -n "${editor%/Contents/*}" --args "$project" -ModelContextProtocolStartServer -ModelContextProtocolPort=18759 "$@" ;;
  practicecheck)
    view=($headless)
    if [[ ${1:-} == screens ]]; then
      shift
      view=($screen -unattended -nosound -Film)
    fi
    mkdir -p Saved/Practice
    "$editor" $court $view -PracticeCheck "-abslog=$PWD/Saved/Practice/run.log" "$@" > Saved/Practice/console.log 2>&1
    grep 'Practice playback: passed' Saved/Practice/run.log ;;
  check)
    accept=()
    if [[ ${1:-} == accept ]]; then accept=(--accept); shift; fi
    "$editor" $court $headless -BaselineCheck "-abslog=$PWD/Saved/Check.log" "$@" > Saved/CheckConsole.log 2>&1
    python3 -B Scripts/check_report.py Saved/Check.log $accept ;;
esac
