# How the near player changes direction

Watch the hips through the shot. On a routine forehand the player can start recovering while the racket is still wrapping. On a running reach the player takes another full stride outwards before turning back. Both can briefly bring the shoes close together.

## Replay the examples

Times below use the original files in `~/Downloads`. Subtract the start time to seek within the local excerpts in `unreal-prototype/Saved/StepReference/`. The excerpts retain the source frame rates and stay out of Git.

| Excerpt | Source | Start–end | FPS |
| --- | --- | --- | --- |
| `01-adjust.mp4` | High Level Play Example.mp4 | 05:56.50–06:03.90 | 50 |
| `02-reverse.mp4` | Semi-Pro Gameplay - Similar Camera Angle.mp4 | 12:17.10–12:25.90 | 60 |
| `03-slice.mp4` | Semi-Pro Gameplay - Similar Camera Angle.mp4 | 05:51.60–05:59.00 | 60 |
| `04-run.mp4` | High Level Play Example.mp4 | 05:09.90–05:15.40 | 50 |

The semi-pro vlog's gameplay windows are 04:20–07:00 and 09:30–16:00. Left and right refer to the near player. I estimated strikes from the ball changing direction and footfalls from the soles, shadows and knee flexion. Allow several frames of uncertainty. Shoe overlap in this rear view can hide a stagger in depth. Forces and joint angles are unknown.

## What to look for

**01 · Short adjustment and reversal.** At 05:59.70 the player hits off the outside right leg. The left foot lifts, then both feet land apart by 06:00.02. The right leg passes close behind the left around 06:00.45 as the chest squares to the net. The opponent hits at 06:00.86 while the player is still travelling left.

At 06:01.10 the left foot widens to brake. The right toe opens towards the ball, the shoulders turn and the left foot gathers under the hips at 06:01.58. The right foot steps out again by 06:01.80, the left heel rises and the forehand meets the ball at 06:02.04. One short side step completes the adjustment.

**02 and 03 · Step across and recover.** Compare the one-handed backhands at 12:18.60 and 05:53.36. In 02 the player leans into a short run left at 12:17.85, carrying the racket high in both hands. The right foot reaches across, toe up at 12:18.37, then settles under a bending knee. The left heel lifts and the toe trails. The hands separate as the racket cuts through.

In both shots the hips continue left. The trailing shoe passes close to the supporting shoe about 0.15–0.24 s after contact and catches outside by about +0.35 s. The arms spread as the knees flex again. In 02 a single crossover back towards centre at 12:19.60 leads to a wide base by 12:19.90. The racket comes back in front during that step.

**03 · Split into a push.** The opponent hits around 05:55.12. The feet are already opening. In the fixed 1920 × 1080 view their horizontal separation grows from 133 pixels at 05:55.00 to 192 at 05:55.25. From 05:55.30 to 05:55.45 the right shoe holds at x = 912–913 as the left turns and the hips tip left. The right heel then peels up. These are screen measurements using the median x of the lowest 20 rows of white pixels on each shoe. They illustrate a brief anchor during a turn.

**04 · Full run and late brake.** Opponent strike around 05:10.86, split landing near 05:11.04. The player turns into the run, inclines the trunk, carries the racket low in one hand and extends the free arm behind. Alternating footfalls around 05:11.48, 05:11.72, 05:12.06 and 05:12.34 are 0.24–0.34 s apart. The reach coincides with the third. The fourth is a long right-foot brace and slide. The hips start coming back around 05:12.80. The racket still trails to the right at 05:13.08, then comes around as the chest returns towards the net.

## Checks for the game

Compare each sequence at speed, then step through the plant, strike and next landing. Check which foot can support the hips while the other turns or passes. Allow the heel to lift around a planted forefoot. Reserve repeated leg passes for a turned run. Vary the feed so the same stroke can finish balanced or require another braking step. These timings describe individual rallies.

## Compare the recorded game

From `unreal-prototype` on macOS, run [step_movie.py](../unreal-prototype/Scripts/step_movie.py) with Python 3, Xcode command line tools and FFmpeg with libx264. The script compiles a temporary [CPU renderer](../unreal-prototype/Scripts/step_movie.cpp). It reads existing `rally.bin` files without launching Unreal. See [stroke review](stroke-viewer.md#build-on-mac) for the export procedure. Keep the earlier `Saved/CheckInMixed` checkpoint for the paired test.

```sh
python3 -B Scripts/step_movie.py
python3 -B Scripts/step_movie.py --start 7.5 --end 9.8 --poster 7.867
python3 -B Scripts/step_movie.py --at 23.30
python3 -B Scripts/step_movie.py Paced --single --label "Court pace"
```

The first command writes `Saved/StepMovies/Footwork-Varied.mp4` and a PNG. **E · First fit** above uses `Saved/CheckInMixed`. **D · Court footwork** below uses `Saved/Varied`. The shared portion is 25 seconds. The single view uses the whole selected recording, including all 33 seconds of `Saved/Paced`. Supply a different folder or file as the positional argument for D or with `--before` for E. Use `--out` for another output directory and `--name` for a custom filename stem.

The player mesh, racket and ball come from the same evaluated geometry and samples exported by Unreal. The court, lighting, shadows and orthographic camera are drawn locally. Both views share one pan and scale. A short tick is 25 cm along the baseline. Use the ticks to judge foot sliding while the camera moves. **TIME ONLY** appears if the two ball tracks differ within the selected interval.

Clip times are source seconds, rounded to the closest 60 Hz sample. The end is exclusive. Frame 1 is 0.000 s. No poses are inserted between samples. The whole-second captures have an extra boundary sample that the movie omits.

| Mixed rally, seed 314159 | Real match comparison |
| --- | --- |
| 03.18–04.40 s · Wide forehand | Compare with 04. Follow the outside shoe as the arm extends around 03.88 s. How much distance remains to brake after impact? |
| 07.80–09.60 s · Backhand chase and return | Compare with 01. At 07.87 s E's shoes cross while D steps out. Watch through the return towards centre to distinguish a travelling crossover from repeated swivels. |
| 20.33 s and 22.95 s · Backhand slices | Compare with 02 and 03. Advance 12 frames, then another 10. Look for a trailing foot passing, then catching the moving hips. Check the wider shot separately from the more balanced one. |

For the game camera and the ability to orbit a pose, see the [Unreal movies and interactive footwork clips](stroke-viewer.md#footwork-comparison). The [motion data credits](stroke-viewer.md#motion-data) apply to this replay too.
