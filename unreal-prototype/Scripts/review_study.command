#!/bin/zsh
set -euo pipefail
cd "${0:A:h:h}"

study_usage() {
  print 'Usage: Scripts/review_study.command [--versions ABCD] [--part all|catalog|challenge|rally|varied|paced] [--no-films] [--exports-only]'
  print 'Partial runs reuse other exports when packaging. Use --exports-only to skip packaging and the browser test.'
}

study_error() {
  print -u2 -- "$1"
  exit 1
}

versions=ABCD
part=all
films=1
package=1
while (( $# )); do
  case "$1" in
    --versions) versions=${2:?Expected A, B, C, D or a combination}; shift ;;
    --part) part=${2:?Expected all, catalog, challenge, rally, varied or paced}; shift ;;
    --no-films) films=0 ;;
    --exports-only) package=0 ;;
    --help|-h) study_usage; exit 0 ;;
    *) study_usage; exit 2 ;;
  esac
  shift
done
[[ -n $versions && $versions != *[^ABCD]* ]] || study_error 'Select one or more versions A, B, C, D.'
[[ $part == (all|catalog|challenge|rally|varied|paced) ]] || study_error 'Unknown study part.'
if [[ $part == (varied|paced) && $versions != *D* ]]; then
  study_error 'Mixed rally and Court pace use version D.'
fi
if [[ $part == (challenge|rally) && $versions != *[AD]* ]]; then
  study_error 'The rally and new feeds use versions A and D.'
fi
if (( films )) && [[ $part == (all|rally|varied|paced) && $versions == *[AD]* ]]; then
  command -v ffmpeg >/dev/null || study_error 'Install ffmpeg or pass --no-films.'
fi
[[ -s Content/Player/Groundstrokes.opt && -s Content/Player/Athlete.skin ]] || study_error 'Missing player data.'
if [[ $versions == *D* && ! -s Content/Player/CourtSteps.opt ]]; then
  study_error 'Version D requires Content/Player/CourtSteps.opt.'
fi

engine="${UE_ROOT:-/Users/Shared/Epic Games/UE_5.9}/Engine"
editor="$engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor"
project="$PWD/Baseline.uproject"
common=("$project" /Game/Academy/California -game -Rally -RallyCheck -unattended -nosplash -ModelContextProtocolPort=18761)
headless=(-nullrhi '-ExecCmds=t.MaxFPS 0')
movie=(-StudyFrames -FramesFrom=0 -windowed -ResX=1920 -ResY=1080
  '-ExecCmds=t.MaxFPS 60,r.ScreenPercentage 100,r.DynamicRes.OperationMode 0,r.MotionBlurQuality 0,r.AntiAliasingMethod 1,r.FXAA.Quality 5')

encode_study_rally() {
  local folder=$1 stamp=$2 length=$3 frame image
  for ((frame=1; frame<=length; frame++)); do
    image="$folder/Frames/Frame$frame.png"
    [[ -s $image && $image -nt $stamp ]] || study_error "Missing or stale $image"
  done
  ffmpeg -v error -y -framerate 60 -start_number 1 -i "$folder/Frames/Frame%d.png" -frames:v "$length" -an \
    -c:v libx264 -crf 15 -g 12 -pix_fmt yuv420p -movflags +faststart "$folder/Rally.pending.mp4"
  mv "$folder/Rally.pending.mp4" "$folder/Rally.mp4"
}

export_study_take() {
  local take=$1 logname=$1 complete side duration=18
  local destination=$group
  local -a options
  case $take in
    catalog|challenge)
      options=(-DriveReview -AuditOnly -Library "${headless[@]}")
      complete='Drives complete: 6960 frames'
      if [[ $take == challenge ]]; then
        options+=(-Challenge)
        complete='Drives complete: 3072 frames'
      fi ;;
    rally|varied|paced)
      logname=match
      options=(-Continuous -ExportMotion)
      if [[ $take == varied ]]; then
        duration=42
        destination=Varied
        options+=(-MixFeeds -Competitive -RallySeed=314159)
      elif [[ $take == paced ]]; then
        duration=33
        destination=Paced
        options+=(-MixFeeds -Competitive -CourtPace -RallySeed=380119)
      fi
      take=rally
      complete="Rally pacing: $((duration*60+1)) frames"
      options+=("-ReviewSeconds=$duration.005")
      if (( films )); then
        mkdir -p "$PWD/Saved/$destination/Frames"
        options+=("${movie[@]}" "-FramesTo=$duration.005")
      else
        options+=("${headless[@]}")
      fi ;;
  esac
  local folder="$PWD/Saved/$destination"
  print -- "Exporting $version · $destination · $take"
  local log="$folder/$logname.log" stamp="$folder/$logname.started"
  mkdir -p "$folder"
  touch "$stamp"
  "$editor" "${common[@]}" "${mode[@]}" "${options[@]}" "-AuditFolder=$destination" "-abslog=$log" \
    > "$folder/$logname-console.log" 2>&1 || study_error "Editor failed. Check $folder/$logname-console.log"
  [[ -s $folder/$take.bin && $folder/$take.bin -nt $stamp ]] || study_error "Missing fresh $folder/$take.bin"
  grep -F "$complete" "$log" || study_error "Incomplete capture in $log"
  for side in 0 1; do
    grep -qF "Evaluated athlete far=$side" "$log" || study_error "Missing evaluation in $log"
  done
  if grep -m1 -E 'Animation (missed evaluation|mismatch)|Invalid or missing groundstroke pack' "$log"; then
    study_error "Invalid motion in $log"
  fi
  if [[ $version == A ]]; then
    if grep -qF ' Optical ' "$log"; then study_error "Unexpected capture in control $log"; fi
  else
    grep -qF ' Optical ' "$log" || study_error "No optical samples in $log"
  fi
  if [[ $version == D ]]; then
    grep -qE 'Court library loaded [1-9][0-9]* steps' "$log" || study_error "Missing court steps in $log"
  fi
  if [[ $take == rally ]] && (( films )); then
    encode_study_rally "$folder" "$stamp" $((duration*60))
  fi
}

"$engine/Build/BatchFiles/Mac/Build.sh" BaselineEditor Mac Development "-Project=$project" -WaitMutex -NoHotReload
for version in A B C D; do
  [[ $versions == *$version* ]] || continue
  case $version in
    A) group=Control; mode=(-BaselineMotion) ;;
    B) group=Raw; mode=(-RawCapture) ;;
    C) group=Fit; mode=(-ClassicSteps) ;;
    D) group=Play; mode=() ;;
  esac
  for take in catalog challenge rally varied paced; do
    [[ $part == all || $part == $take ]] || continue
    [[ $take == catalog || $version == [AD] ]] || continue
    [[ $take != (varied|paced) || $version == D ]] || continue
    export_study_take "$take"
  done
done
if (( package )); then
  args=()
  if (( !films )); then args+=(--no-films); fi
  if [[ $versions == *D* && -s Saved/Clear/catalog.bin && -s Saved/Clear/catalog.log &&
        -s Saved/Clear/rally.bin && -s Saved/Clear/match.log ]]; then
    args+=(--first-fit)
  fi
  python3 -B Scripts/build_study.py "${args[@]}"
  node Scripts/test_study.mjs
fi
