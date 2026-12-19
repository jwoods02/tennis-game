#!/bin/zsh
set -eu
cd "${0:A:h}"
root="${UE_ROOT:-/Users/Shared/Epic Games/UE_5.9}"
engine="$root/Engine"
editor="$engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor"
project="$PWD/Rally.uproject"
court=("$project" /Game/Academy/California -game -nosplash)
sharp='r.ScreenPercentage 100,r.DynamicRes.OperationMode 0,r.MotionBlurQuality 0,r.AntiAliasingMethod 1,r.FXAA.Quality 5'
# seconds:forward:right[:keys held]. Facing the net: wide, reverse, stop, half-stick adjust, retreat, return.
# Then Epic's free-turning mode: run wide, reverse, stop, sprint wide, reverse, stop.
footwork='1:0:0,1.3:0:1,1.3:0:-1,0.9:0:0,0.6:0:0.5,0.6:0:0,1:-1:0,1:1:0,1:0:0'
footwork+=',0.1:0:0:Gamepad_RightThumbstick,1.3:0:1,1.3:0:-1,1:0:0'
footwork+=',1.5:0:-1:Gamepad_LeftShoulder,1.5:0:1:Gamepad_LeftShoulder,1.3:0:0'
mode="${1:-play}"
if (( $# )); then shift; fi

[[ $mode == (play|forehand|film|editor|studio) ]] || {
  print -u2 'Usage: launch.command [play | forehand [take] | film [name | 4F4 [take] [input]] | editor | studio] [engine flags]'
  exit 1
}

name=Footwork
drill=0
if [[ $mode == film && -n ${1:-} && ${1:-} != -* ]]; then name=$1; shift; fi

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
  (( ${#takes} )) || {
    print -u2 'Run ./launch.command studio and click Bake new animation first.'
    exit 1
  }
  clip=${takes[1]:r}
  if [[ ${1:-} == v* ]]; then
    [[ $1 =~ '^v[0-9]+(_[A-Za-z]+)?$' ]] || { print -u2 "Invalid take: $1"; exit 1; }
    clip="${clip:h}/A_4F4_$1"
    [[ -f "$clip.uasset" ]] || { print -u2 "No local 4F4 bake named $1."; exit 1; }
    name="4F4-$1"
    shift
  fi
  print "Forehand drill with ${clip:t}"
  court+=(-ForehandDrill "-Forehand=/Game/${clip#Content/}" -Backhand=None)
  if [[ $mode == film ]]; then
    court+=(-FilmSettle=0 -StrokeTrace)
    if [[ ${1:-} == input ]]; then
      shift
      name+="-input"
      court+=(-Close)
      # Step right through the first press, push left after contact, then press late on the next bounce.
      footwork='1.36:0:0,0.08:0:1,0.16:0:1:SpaceBar,1.06:0:0,0.65:0:-1,2.79:0:0,0.1:0:0:Gamepad_FaceButton_Bottom,1.8:0:0'
    else
      footwork='1.35:0:0,0.1:0:0:SpaceBar,2.45:0:0,0.1:0:0:V,1.45:0:0,0.1:0:0:Gamepad_FaceButton_Bottom,2.45:0:0'
    fi
  fi
fi

"$engine/Build/BatchFiles/Mac/Build.sh" RallyEditor Mac Development "-Project=$project" -WaitMutex -NoHotReload
mkdir -p Saved
case $mode in
  play|forehand)
    open -n "${editor%/Contents/*}" --args $court -windowed -ResX=1920 -ResY=1080 \
      "-ExecCmds=t.MaxFPS 60,$sharp" "-abslog=$PWD/Saved/play.log" "$@" ;;
  editor|studio)
    if [[ $mode == studio ]]; then set -- -StrokeStudio "$@"; fi
    open -n "${editor%/Contents/*}" --args "$project" -ModelContextProtocolStartServer -ModelContextProtocolPort=18759 \
      -EnablePlugins=AnimGenOffline,Kimodo -nosound "$@" ;;
  film)
    command -v ffmpeg >/dev/null || { print -u2 'Install ffmpeg to make films.'; exit 1; }
    rm -rf Saved/Film/Frames
    mkdir -p Saved/Film
    # Tests and captures never play through the speakers.
    "$editor" $court -RenderOffscreen -windowed -ResX=1280 -ResY=720 -unattended -nosound -NoSaveConfig \
      "-ExecCmds=$sharp" -Film -Trace "$@" "-Stick=$footwork" "-abslog=$PWD/Saved/Film/$name.log" \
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
