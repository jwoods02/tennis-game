#!/bin/zsh
set -eu
cd "${0:A:h:h}"
folder=Saved/Library
mkdir -p "$folder"
for mode in previous open adaptive; do
  stance_args=()
  name=Rally
  log=match
  if [[ $mode == previous ]]; then
    stance_args=(-PreviousMotion)
    name=Previous
    log=match-previous
  elif [[ $mode == open ]]; then
    stance_args=(-OpenStance)
    name=Open
    log=match-open
  fi
  ./launch.command library -BaselineMotion -LegacySkin "${stance_args[@]}"
  ./launch.command rallycheck 1080p -Continuous -BaselineMotion -LegacySkin "${stance_args[@]}" -ExportMotion -FramesFrom=0 -FramesTo=18.005
  cp Saved/rallycheck.log "$folder/$log.log"
  ffmpeg -v error -y -framerate 60 -start_number 1 -i Saved/Frames/Frame%d.png -frames:v 1080 -an \
    -c:v libx264 -crf 15 -g 12 -pix_fmt yuv420p -movflags +faststart "$folder/$name.mp4"
done
python3 -B Scripts/build_library.py
