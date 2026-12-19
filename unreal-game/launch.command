#!/bin/zsh
set -eu
cd "${0:A:h}"
root="${UE_ROOT:-/Users/Shared/Epic Games/UE_5.9}"
engine="$root/Engine"
editor="$engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor"
project="$PWD/Rally.uproject"
court=("$project" /Game/Academy/California -game -nosplash)
sharp='r.ScreenPercentage 100,r.DynamicRes.OperationMode 0,r.MotionBlurQuality 0,r.AntiAliasingMethod 1,r.FXAA.Quality 5'
mode="${1:-play}"
if (( $# )); then shift; fi

[[ $mode == (play|forehand|film|editor|studio|index) ]] || {
  print -u2 'Usage: launch.command [play | forehand [take] | film [name | 4F4 [take] [input]] | editor | studio | index] [engine flags]'
  exit 1
}

name=Footwork
drill=0
if [[ $mode == film && -n ${1:-} && ${1:-} != -* ]]; then name=$1; shift; fi

if [[ $mode == film ]]; then
  command -v ffmpeg >/dev/null || { print -u2 'Install ffmpeg to make films.'; exit 1; }
  mkdir -p Saved/Film
  zmodload zsh/system
  : >> Saved/Film/film.lock
  zsystem flock -t 0 -f film_fd Saved/Film/film.lock || { print -u2 'Another film is recording.'; exit 75; }
fi

# Epic's content stays out of Git. Clone it from a Game Animation Sample project made in the Launcher,
# or borrow the engine's template mannequin until one exists.
sample="${GAME_ANIMATION_SAMPLE:-$HOME/Documents/Unreal Projects/GameAnimationSample}"
if [[ ! -e Content/Blueprints/SandboxCharacter_CMC.uasset && -d $sample/Content/Blueprints ]]; then
  for folder in Audio Blueprints Characters Input Levels MetaHumans Misc Widgets; do
    cp -cR "$sample/Content/$folder" Content/
  done
fi
if [[ ( $mode == studio || ! -e Content/Blueprints/SandboxCharacter_CMC.uasset ) && ! -d Content/Characters/Mannequins ]]; then
  mkdir -p Content/Characters
  cp -R "$root/Templates/TemplateResources/High/Characters/Content/Mannequins" Content/Characters/
fi

if [[ $mode == forehand || $name == 4F4 ]]; then
  drill=1
  takes=(Content/Generated/StrokeStudio/Forehand/A_4F4_v<->.uasset(NnOn))
  [[ -f Content/Blueprints/SandboxCharacter_CMC.uasset ]] || {
    print -u2 'The forehand drill needs Epic’s Game Animation Sample. See docs/rebuild.md.'
    exit 1
  }
  game=$(python3 -B Studio/scenarios.py forehand '')
  clip="Content/${game#/Game/}"
  if (( ${#takes} )); then clip=${takes[1]:r}; fi
  if [[ ${1:-} == v* ]]; then
    [[ $1 =~ '^v[0-9]+(_[A-Za-z]+)?$' ]] || { print -u2 "Invalid take: $1"; exit 1; }
    clip="Content/Generated/StrokeStudio/Forehand/A_4F4_$1"
    if [[ ${game:t} == "A_4F4_$1" ]]; then clip="Content/${game#/Game/}"; fi
    [[ -f "$clip.uasset" ]] || { print -u2 "No local 4F4 bake named $1."; exit 1; }
    name="4F4-$1"
    shift
  fi
  print "Forehand drill with ${clip:t}"
  scenario=play
  if [[ $mode == film ]]; then
    scenario=centred
    if [[ ${1:-} == input ]]; then
      shift
      name+="-input"
      scenario=input
    fi
  fi
  flags=$(python3 -B Studio/scenarios.py "$scenario" "/Game/${clip#Content/}")
  court+=("${(@f)flags}")
elif [[ $mode == film && -z ${(M)@:#-Stick=*} ]]; then
  stick=$(python3 -B Studio/scenarios.py stick '')
  court+=("$stick")
fi

"$engine/Build/BatchFiles/Mac/Build.sh" RallyEditor Mac Development "-Project=$project" -WaitMutex -NoHotReload
mkdir -p Saved
case $mode in
  index)
    mkdir -p Saved/TennisStudio
    "$editor" "$project" -run=pythonscript "-script=$PWD/Scripts/tennis_index.py" \
      -nullrhi -unattended -nosound -NoSaveConfig "-abslog=$PWD/Saved/TennisStudio/index.log" ;;
  play|forehand)
    open -n "${editor%/Contents/*}" --args $court -windowed -ResX=1920 -ResY=1080 \
      "-ExecCmds=t.MaxFPS 60,$sharp" "-abslog=$PWD/Saved/play.log" "$@" ;;
  editor|studio)
    if [[ $mode == studio ]]; then set -- -StrokeStudio "$@"; fi
    open -n "${editor%/Contents/*}" --args "$project" -ModelContextProtocolStartServer -ModelContextProtocolPort=18759 \
      -EnablePlugins=AnimGenOffline,Kimodo -nosound "$@" ;;
  film)
    rm -rf Saved/Film/Frames
    # Tests and captures never play through the speakers.
    "$editor" $court -RenderOffscreen -windowed -ResX=1280 -ResY=720 -unattended -nosound -NoSaveConfig \
      "-ExecCmds=$sharp" -Film -Trace "$@" "-abslog=$PWD/Saved/Film/$name.log" \
      > "Saved/Film/$name-console.log" 2>&1
    ffmpeg -v error -y -framerate 60 -start_number 1 -i Saved/Film/Frames/Frame%d.png -an \
      -c:v libx264 -crf 16 -pix_fmt yuv420p -movflags +faststart "Saved/Film/$name.mp4"
    rm -rf Saved/Film/Frames
    mv Saved/Film/trace.csv "Saved/Film/$name.csv"
    if (( drill )); then
      grep 'Rally:' "Saved/Film/$name.log"
    else
      python3 -B Scripts/envelope.py "Saved/Film/$name.csv"
    fi
    print "Film: $PWD/Saved/Film/$name.mp4" ;;
esac
