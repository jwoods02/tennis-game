# Court footwork capture

[Markerless Motion Capture Data of Tennis Players Derived with Varying System Specifications](https://doi.org/10.6084/m9.figshare.32085123.v1), Julie Emmerson, Laurie Needham, Sean Williams and Steffi Colyer (2026), Figshare v1, [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). Keep this credit and the modification notice with the processed data and in distribution credits.

[CourtSteps.opt](../unreal-prototype/Content/Player/CourtSteps.opt) contains 728 derived single-foot swing intervals. We selected, filtered, mirrored, rescaled and resampled trajectories for the game. The source consists of reconstructed 3D joints from eight cameras at 200 Hz, with one serve, eight alternating groundstrokes and a sprint per drill. We used the first available full-resolution trial for each of 15 players (02 for P02 and 01 for the others) and extracted the rally portion between 5.5 and 23.7 seconds. These measurements can inform direction changes, stride timing and body carriage. There are no pressure sensors, measured ball contacts or racket tracks in this pack. Both feet can contribute an interval during one split. The [optical strokes](optical-capture.md) come from a separate dataset.

## Continuous playback

Run `./launch.command capture` in `unreal-prototype` or use [Watch Capture.command](../unreal-prototype/Watch%20Capture.command). This experiment uses the same California court, player skin and material as the rally. It bypasses the gameplay simulation, stance planning, step search, stroke blending, grip and contact solvers. The cameras stay fixed. The cut at the end of a loop is intentional.

[Continuous.opt](../unreal-prototype/Content/Player/Continuous.opt) contains three continuous intervals from the credited 200 Hz eight-camera recordings above. All three use drill 01. We selected stretches with relatively few large jumps in the tracked joints.

| Player | Zero-based sample range, end excluded | Duration |
| --- | --- | --- |
| P07 | 1460–4040 | 12.90 s |
| P05 | 1190–4560 | 16.85 s |
| P14 | 1690–4640 | 14.75 s |

[The converter](../unreal-prototype/Scripts/continuous_capture.py) changes axes, centres each take, scales to the athlete's leg length, estimates floor height and flat shoe pitch once per recording, and stores millimetre coordinates. The 21 points are nose, ears, shoulders, elbows, wrists, hips, knees, ankles, forefeet, heels and hand centres, left then right for each pair. Each hand centre averages five recorded points. No source frames are spliced or skipped.

[Playback](../unreal-prototype/Source/Baseline/ContinuousCapture.cpp) interpolates between samples at display time. The hip midpoint carries the body across the court. The torso and arms follow measured directions at the character's proportions. Shoes follow the recorded heel-to-forefoot direction without toe correction. Individual fingers stay in their rest pose. Markerless tracking noise and differences in proportions can show up as jitter or slight shoe drift. There is no ball or racket in this test.

To verify the shipped asset, use Python with NumPy and run `python3 -B Scripts/continuous_capture.py --check`. Add `--download` if the three original TRC files are missing. Omit `--check` to regenerate it. `python3 -B Scripts/court_test.py -v` checks continuity and rebuilds both assets when their source files are cached.

### Stitched takes

The [stitched replay](animation-plan.md#stitched-replay) uses the same viewer. Each CTN1 take stores all its joint frames as signed 16-bit XYZ triples in millimetres relative to the baseline. CTN2 appends the ball positions in the same units, one per frame. CTN3 adds a final block with two unit directions per frame, shaft then string face normal, each stored as three signed 16-bit values scaled by 30,000. The viewer interpolates both directions and places the grip 8.5 cm along the hand from the right wrist.

For takes with a racket, the viewer anchors the handle first, fits the arms to it and uses the [rally's finger poses](../unreal-prototype/Source/Baseline/Grasp.h). The right hand stays closed. The left hand releases as it moves away from the handle. This grip is inferred from the hand and arm tracks.

The racket follows the [optical groundstrokes](optical-capture.md). The used tennis motion capture dataset was obtained from https://tennisdb.cs.pollub.pl at the Lublin University of Technology. Run `python3 -B Scripts/racket_test.py -v` to check swing alignment, recovery, overlapping cuts and all three layouts.

## Live rally

[Rally.opt](../unreal-prototype/Content/Player/Rally.opt) uses the first available drill from each of the 15 players credited above. We mirrored P03 and P06, scaled the athletes to a common leg length, centred the joints on the horizontal hip path and kept the first eight detected groundstrokes at most. The [converter](../unreal-prototype/Scripts/rally_pack.py) transfers the optical racket motion and prepares a ready position between swings. The used tennis motion capture dataset was obtained from https://tennisdb.cs.pollub.pl at the Lublin University of Technology.

RLY2 stores 200 Hz samples of 21 joints in millimetres, the two racket directions in CTN3 units and horizontal velocity in cm/s. Each take includes the sample and wing of each shaft crossing. The [live player](animation-plan.md#recorded-rally) searches these samples as the match unfolds. The game ships the pack. Only rebuilding it requires the source files.

Run `python3 -B Scripts/rally_pack.py --check` with NumPy and the same cached trials as CourtSteps. Omit `--check` to rebuild it.

## Slice recordings

[Slices.opt](../unreal-prototype/Content/Player/Slices.opt) contains four separate 1.5 s intervals from the 200 Hz eight-camera data by Emmerson, Needham, Williams and Colyer credited above. Each uses 150 samples before and after the centre below. We selected swings in which the hitting hand starts high, drops as it moves forward and finishes lower. The backhands separate the hands during the swing. The source provides no stroke labels, ball spin or racket markers, so the slice classification and contact frame are estimates.

| Trial | Wing | Centre sample, zero-based |
| --- | --- | --- |
| P02-06 | Forehand | 3879 |
| P02-06 | Backhand | 3481 |
| P01-05 | Backhand | 4316 |
| P13-02 | Backhand | 3459 |

The [converter](../unreal-prototype/Scripts/rally_pack.py) scales and centres the recorded body, estimates shaft orientation from the wrist and hand markers, sets an open face and blends into recovery. The game fits the strings to the incoming ball. To reproduce the pack, cache these three trials in `Saved/Locomotion`, then run `python3 -B Scripts/rally_pack.py --slices --check` with NumPy. Omit `--check` to rebuild.

## Reproduce the pack

From `unreal-prototype`, use Python 3 with NumPy and curl. Blender 5.3's bundled Python works on this Mac. With cached sources omit `--download`. Without `--check` the converter writes the pack to `--output`, which defaults to the game file.

```sh
python3 -B Scripts/court_capture.py --download --check
python3 -B Scripts/court_test.py -v
```

The [converter](../unreal-prototype/Scripts/court_capture.py) reads selected ZIP entries via HTTP byte ranges, checks their CRCs, and keeps the raw TRC data under `Saved/Locomotion`. The [tests](../unreal-prototype/Scripts/court_test.py) check identity, coverage, finiteness, phase and bounds. With cached data they also reproduce the file byte for byte. The shipped pack is 605,712 bytes, SHA-256 `999660882141825fdd60c867a5440ce5e81ed06862c4ff4852e59615ba7326b5`.

## Observations and interpretation

We estimate support from horizontal ankle and toe speed plus height relative to the floor. We scale to the avatar's 82.77 cm leg, subtract the arc around the forefoot, and measure horizontal travel of the same shoe from release to the next support. These are medians over accepted samples. The capture drills, avatar proportions and feed speeds differ from the game.

| Shoe travel in cm | Intervals | Swing time | Next support | Entry speed |
| --- | ---: | ---: | ---: | ---: |
| Under 55 | 110 | 185 ms | 312 ms | 0.71 m/s |
| 55–100 | 204 | 260 ms | 282 ms | 1.69 m/s |
| 100–150 | 212 | 305 ms | 295 ms | 1.89 m/s |
| 150–215 | 156 | 345 ms | 258 ms | 2.77 m/s |
| Over 215 | 46 | 415 ms | 252 ms | 3.41 m/s |

At liftoff [CourtLibrary.cpp](../unreal-prototype/Source/Baseline/CourtLibrary.cpp) compares a 16-value request against the pack with Unreal's Pose Search feature distance. The request includes timing, velocity into and out of the step, displacement, root-relative foot position and facing. The closest three samples contribute in a common phase. [CourtSteps.cpp](../unreal-prototype/Source/Baseline/CourtSteps.cpp) chooses the support foot and timing, steers the landing, blends the measured paths with the intended step, holds the planted forefoot, and guides the hips and knees. The game still determines where the player runs. The visible character uses the project's custom C++ pose and skinning path, with Unreal's two-bone solver. The stock Motion Matching AnimGraph node would require a different animation asset pipeline.

## STP1 layout

The little-endian header stores `STP1`, count, samples per interval and record size as four 32-bit words. Each 832-byte record starts with four signed 32-bit identifiers for player, drill, leg and start sample. Left steps are mirrored into right-foot coordinates. Positions use centimetres, velocities cm/s, angles degrees and intervals seconds. Forward is +X, right +Y and up +Z.

The next 17 float32 values are swing, prior support, following support, stride XY, entry and exit velocity XY, start and end shoe yaw, start and end shoe XY relative to the pelvis, and start and end hip yaw. Each of the 17 phase samples stores 11 float32 values for progress along the stride, lateral deviation, sole height, heel lift angle, shoe yaw, knee direction residual, hip height, hip yaw, shoulder yaw and trunk lean XY.
