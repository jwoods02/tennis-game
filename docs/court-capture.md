# Court footwork capture

[Markerless Motion Capture Data of Tennis Players Derived with Varying System Specifications](https://doi.org/10.6084/m9.figshare.32085123.v1), Julie Emmerson, Laurie Needham, Sean Williams and Steffi Colyer (2026), Figshare v1, [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). Keep this credit and the modification notice with the processed data and in distribution credits.

[CourtSteps.opt](../unreal-prototype/Content/Player/CourtSteps.opt) contains 728 derived single-foot swing intervals. We selected, filtered, mirrored, rescaled and resampled trajectories for the game. The source consists of reconstructed 3D joints from eight cameras at 200 Hz, with one serve, eight alternating groundstrokes and a sprint per drill. We used the first available full-resolution trial for each of 15 players (02 for P02 and 01 for the others) and extracted the rally portion between 5.5 and 23.7 seconds. These measurements can inform direction changes, stride timing and body carriage. There are no pressure sensors, measured ball contacts or racket tracks in this pack. Both feet can contribute an interval during one split. The [optical strokes](optical-capture.md) come from a separate dataset.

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
