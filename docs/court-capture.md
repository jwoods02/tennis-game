# Court footwork capture

[Markerless Motion Capture Data of Tennis Players Derived with Varying System Specifications](https://doi.org/10.6084/m9.figshare.32085123.v1), Julie Emmerson, Laurie Needham, Sean Williams and Steffi Colyer (2026), Figshare v1, [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). Keep this credit and the modification notice with the processed data and in distribution credits.

[CourtSteps.opt](../unreal-prototype/Content/Player/CourtSteps.opt) contains 728 derived single-foot swing intervals. We selected, filtered, mirrored, rescaled and resampled trajectories for the game. The source consists of reconstructed 3D joints from eight cameras at 200 Hz, with one serve, eight alternating groundstrokes and a sprint per drill. We used the first available full-resolution trial for each of 15 players (02 for P02 and 01 for the others) and extracted the rally portion between 5.5 and 23.7 seconds. These measurements can inform direction changes, stride timing and body carriage. There are no pressure sensors, measured ball contacts or racket tracks in this pack. Both feet can contribute an interval during one split. The [optical strokes](optical-capture.md) come from a separate dataset.

## Athlete passages

[Athlete.opt](../unreal-prototype/Content/Player/Athlete.opt) derives from the Emmerson et al. dataset credited above. [The converter](../unreal-prototype/Scripts/athlete_pack.py) scans all 93 full-resolution trials, rejects unusable sections and exports 1.44 seconds around each estimated strike, turn, split, recovery or running stride. We scaled, centred, smoothed and resampled to 100 Hz, mirrored left-handers for the drive and footwork sets, and inferred racket orientation from hand and arm movement. The four cut strokes were selected by hand trajectory. Spin, physical contact and shoe loading are estimates. Reproduce the pack with NumPy and `python3 -B Scripts/athlete_pack.py --check` from `unreal-prototype` with the source trials in `Saved/Locomotion`.

The current pack has 361 forehand drives, 226 backhand drives, one forehand and three backhand cuts, 48 plants, 30 splits, 71 recoveries and 386 running passages. The [athlete graph](tennis-athlete.md#motion-coverage) also turns and scales selected passages for angled running and retreats. The used tennis motion capture dataset was obtained from https://tennisdb.cs.pollub.pl at the Lublin University of Technology.

ATH1 contains a little-endian sample rate, window length and count followed by zlib-compressed passages. Each has kind, side, player and trial bytes, a 32-bit source sample index, then 16-bit first differences of 21 root-relative joint triples in millimetres, two racket unit vectors scaled by 30,000 and horizontal velocity in cm/s. The first sample is absolute. The runtime integrates velocity and sets the centre sample to the origin so the same track can be evaluated before and after contact.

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

### Native movement comparison

[Compare Movement](../README.md#compare-movement-in-unreal-on-mac) plays only the first take, P07 samples 1460–4039. All three panels use the same recording, time, tracked camera, athlete geometry and colours. Each panel renders just its own athlete. P07's hip midpoint drives the horizontal path. No motion matching, shot logic or gameplay assistance runs here.

- **A · Procedural.** The continuous viewer reconstructs the body from the markers and skins the athlete directly. Marker noise can change the apparent length of the legs.
- **B · Unreal skeleton.** The [baker](../unreal-prototype/Source/Baseline/BakeMovementCommandlet.cpp) converts the same weighted mesh to a skeletal mesh, derives a root track and local bone transforms at 200 Hz, and preserves the measured upper and lower leg directions at the model's fixed lengths. The hands stay in their rest shape. The body and joint rotations use the same reconstruction as A. Differences between A and B can come from retargeting as well as rendering.
- **C · Unreal with corrections.** Estimate support from the height of the heel and forefoot. Move a low sole towards the floor, damp forefoot drift over a local window of up to 120 ms either side and let the heel rise. Lower the hips by up to 5 cm where leg reach requires it and solve the two leg segments towards the ankle using the recorded knee as a guide. This is baked offline with future samples. Check for overcorrection, especially knee snaps or a delayed push-off.

The launcher generates five local assets in `Content/MovementStudy/`. They are disposable and regenerated by `./launch.command compare bake`. Duplicate any asset elsewhere before editing it. The [source credit](#court-footwork-capture) applies to the retargeted and adjusted clips too. The rendered check samples 160 times across the take. It checks that both native hip paths follow the procedural one horizontally and the two foot paths differ. It also checks that C reduces the worst estimated sole penetration compared with B. The hip check only guards against a conversion or synchronisation error on this take. James judges whether the correction helps and can reject all three versions.

### Interactive movement

[Movement Lab](../README.md#movement-lab-on-mac) combines 103 recoveries from the [rally pack](#live-rally) and 15 sprints from [Runs.opt](../unreal-prototype/Content/Player/Runs.opt). The recovery passages use gaps of 1.5 to 3 seconds between strikes, leaving half a second clear of each contact. The [converter](../unreal-prototype/Scripts/rally_pack.py) extracts each player's run from half a second after the last detected stroke to the end of the usable trial. It uses the same first trials and [source credit](#court-footwork-capture) as the footwork pack. We scaled, centred and smoothed the captures, mirrored P03 and P06, retained the arm swing and inferred a low one-handed racket carry from the shoulders and right forearm. Use `python3 -B Scripts/rally_pack.py --runs --check` with NumPy and the cached court trials to reproduce it. RUN1 stores sample rate and take count, then frame count and the [rally frame format](#live-rally) per take.

Run `./launch.command movement bake` to rebuild the local assets. The [baker](../unreal-prototype/Source/Baseline/BakeMovementCommandlet.cpp) integrates the recorded velocity into a root track and indexes each range separately on the 50 Hz CourtSteps animation. Force root lock to prevent the index counting movement twice. The [lab](../unreal-prototype/Source/Baseline/MovementLab.cpp) maps Unreal Pose Search features back to the original 200 Hz frames. The live selector scores travel at 160 and 320 ms, entry speed, foot position and velocity, racket hand, change of direction and continuity. On a predicted backhand the shoulders and arms gather towards a recorded two-handed preparation while the legs continue the chase. The controller predicts using the same 240 Hz movement rules as the rally. The native player and offline clips share a [bone hierarchy and transform conversion](../unreal-prototype/Source/Baseline/CourtRig.h). The opponent still uses procedural skinning.

For a hard lateral reversal or stop, [the controller](../unreal-prototype/Source/Baseline/Movement.cpp) predicts where braking will finish. It builds braking force through the approach and eases into acceleration on exit. The [animation system](../unreal-prototype/Source/Baseline/RecordedRally.cpp) looks for captured velocity reversals with a wide outside foot and shoulders open to the net. It aligns the recorded turn with the stop. During loading, the outside forefoot holds a court position and Unreal two-bone IK fits the leg around it. Elsewhere, low, slow shoes can briefly anchor. Running allows flight. Strike timing takes priority over the turn as contact approaches.

During a slower recovery, the opponent’s predicted contact cues a recorded split with both shoes rising before a wide landing and hip drop. The cue can be interrupted by a chase or swing. It is a tuning choice informed by [the reference clips](footwork-reference.md) and the variability in [split-step timing](https://pmc.ncbi.nlm.nih.gov/articles/PMC5304278/). Contact and load are estimates from joint tracks. The data contain no measured ground forces. Straight retreats, transitions from sprint to stretched contact and awkward last-second changes still need evaluation.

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

The [offline tests](../unreal-prototype/Scripts/court_test.py) use these step intervals to check the conversion. The live player selects movement from the recorded rally pack in [RecordedRally.cpp](../unreal-prototype/Source/Baseline/RecordedRally.cpp).

## STP1 layout

The little-endian header stores `STP1`, count, samples per interval and record size as four 32-bit words. Each 832-byte record starts with four signed 32-bit identifiers for player, drill, leg and start sample. Left steps are mirrored into right-foot coordinates. Positions use centimetres, velocities cm/s, angles degrees and intervals seconds. Forward is +X, right +Y and up +Z.

The next 17 float32 values are swing, prior support, following support, stride XY, entry and exit velocity XY, start and end shoe yaw, start and end shoe XY relative to the pelvis, and start and end hip yaw. Each of the 17 phase samples stores 11 float32 values for progress along the stride, lateral deviation, sole height, heel lift angle, shoe yaw, knee direction residual, hip height, hip yaw, shoulder yaw and trunk lean XY.
