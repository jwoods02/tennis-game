# Stroke review

Open `unreal-prototype/Saved/Study/index.html` in a WebGL 2 browser. The folder runs offline. Keep its `takes` subfolder and scripts together. The court, lighting and orbit camera are drawn in Three.js. The athlete, racket and ball positions come from Unreal exports. **Watch rally** plays the actual Unreal movies when available, including on browsers without WebGL 2.

## First comparisons

* **Middle forehand** opens on the same ball in A and D. Play the entire movement at 1×, then select **Around hit** at 0.25×. Turn on **Path** and **Chart** to see where the strings accelerate.
* **Step-through backhand** is useful for checking recovery. Select **Feet**, turn **Follow** off and step through the trailing foot coming forward. **Grip** follows the hitting hand and shaft.
* **Stretched forehand** is the high-pressure elbow comparison. Add `#drive-34/AD/f70/Front/JTG/right` to the local URL for frame 71 with both elbow angles, the racket path and the right-elbow chart. Change to **Side** if a hand passes behind the body.
* Expand **New feeds** for 16 other inputs. They include a change of direction, a late switch of side, a short preparation and deliberate misses. **Swing** on a miss marks the first sampled frame at or after the intended stroke time. The ball continues on its actual path. The scoring event can occur later.

Choose a version from either player's menu. **Compare** switches between two synchronized views and the right pane alone. The paired set contains 40 controlled feeds, 16 additional inputs and seven near-player shots from the continuous rally.

| Version | What is displayed |
| --- | --- |
| A · Before | Earlier procedural strokes and court steps on the same character mesh. |
| B · Retargeted | The captured stroke and legs mapped to the game rig, with transitions into and out of the clip. The ball is hidden. |
| C · Fitted | The swing adjusted to the incoming ball with the earlier court steps. |
| D · Playable | The current movement and swing as evaluated in Unreal. |
| E · First fit | Optional earlier playable movement from `Clear` on the same mesh. Both the swing and footwork can differ from D. |
| Source markers | Joint samples and a rigid racket from the [optical recording](optical-capture.md). An edge label identifies held samples beyond the recorded range. |

B and C are available on the controlled non-slice strokes. The extra feeds and rally use A, D and optionally E. The capture footer identifies the trial and its original duration either side of the estimated shaft crossing. The marker view runs at the original speed aligned on this crossing. The game can change playback speed, move the player and adjust the stroke. **Blend** is the amount of captured motion mixed into the pose. At 100% the rig and contact constraints can still alter it.

## Footwork comparison

With the first fit included, select **E · First fit** above the left player and **D · Playable** above the right. For example, open `#drive-4/ED/hit/Feet` for the step-through backhand.

For the two matching mixed rallies, expand **Footwork · E + D**. Each clip opens at the same time in both runs, with 0.85 seconds before the mark and one second after it. Press **C** to return to the mark. Use **Home**, then Space, to play the full clip. Try **Chart → Left ankle height** and turn off **Follow** to check each landing against the court. A mark can fall between frames and is independent of the time the racket hits the ball.

| Film time | Movement | Add to the local URL |
| --- | --- | --- |
| 3.18 s | Wide forehand | `#footwork-318/ED` |
| 5.70 s | Low forehand | `#footwork-570/ED` |
| 7.80 s | Backhand chase | `#footwork-780/ED` |
| 8.95 s | Backhand recovery | `#footwork-895/ED` |
| 12.50 s | End of point | `#footwork-1250/ED` |
| 20.40 s | Backhand slice | `#footwork-2040/ED` |
| 23.10 s | Wide slice | `#footwork-2310/ED` |
| 23.60 s | Recovery steps | `#footwork-2360/ED` |

With both films available, **Watch rally → Footwork** plays E and D side by side until the shorter film ends. Select any time to replay the lead-in at 1×, 0.5× or 0.25×. Press Space to pause and use the arrow keys to step in 1/60-second increments. **Inspect in 3D** opens the selected mark. The browser corrects drift during movie playback. For individual frame comparisons use the 3D clips, which share an exact time index.

The [footwork reference](footwork-reference.md#compare-the-recorded-game) pairs these moments with real match sequences. It also describes the optional stacked CPU replay of the exported geometry.

## Court pace and Mixed rally

**Watch rally** has separate clocks for the two D recordings. **Court pace · D** adjusts the approach speed and recovery in the [rally simulation](../unreal-prototype/Source/Baseline/Rally.cpp). The player can choose a higher looping ball when under pressure. The film still plays at real speed at 1×. **Mixed · D** uses the same seed as the first fit. Switching between these films, **Footwork** and the 18-second **Before / Playable / Both** comparison preserves your place on each clock while the dialog is open.

| Film | Export | Duration | Launch options |
| --- | --- | --- | --- |
| Court pace · D | `Saved/Paced` | 33 s | `-MixFeeds -Competitive -CourtPace -RallySeed=380119` |
| Mixed · D | `Saved/Varied` | 42 s | `-MixFeeds -Competitive -RallySeed=314159` |

Choose a time under **Open in 3D** or expand **Court pace · D only** or **Mixed rally · D only** in the sidebar. From a shot, **Watch rally** starts just before that hit or missed swing when its film is available. Times use the selected film clock. Speed is the outgoing ball's horizontal speed. The URL includes the recording, point and source frame. For example, `#paced-1-1823/D/hit/Feet` opens the backhand slice around 30.36 s in the 33-second recording. A new simulation can shift the frame numbers, so copy the current link after selecting a shot.

Each recording has its own set of up to eight highlights in time order. The packer looks for a missed swing if recorded, the fastest lateral movement at contact for each wing and stroke, then extremes of speed, height, timing and width. The highlights show the single playable version. Return to a paired shot to compare versions.

## Controls and measurements

Drag to orbit, scroll to zoom and Shift-drag to pan. **R** resets the camera. **1–6** select the six presets. **X** hides the surrounding navigation. **V** toggles comparison. **S** saves the shot in this browser when local storage is available.

Use Space to play, left and right to step one evaluated frame, or Shift with an arrow to step five. Up and down change shots. **C** goes to the hit or swing. The URL records the selected shot, comparison, paused frame, camera preset and overlays. A frame in the URL is zero-based. The on-screen counter starts at one.

Playback uses the original 60 Hz samples. If a hit falls between frames, the separate **Interpolated** stop linearly interpolates the surrounding transforms and draws the ball at the logged contact position. Step either side to see the actual exported poses. Use the simulation logs for precise impact validation. The source tracks are sampled at 100 Hz and have no measured ball-contact timestamp.

**J** draws joint links. **T** traces the previous 200 ms of string-centre travel. **G** plots measurements against the scrubber. Drag the plot to seek. In the chart the green vertical line marks the hit or swing and the white cursor marks the current time.

* Racket speed estimates the string centre's speed over two 60 Hz frame intervals, using one-sided differences at the ends.
* Shaft angle measures the angle from the right elbow-to-wrist vector to the handle-to-tip vector. It includes both forearm and grip orientation.
* Face tilt tracks the side of the strings facing the net at the hit. Zero means vertical, positive tilts up and negative tilts down.
* Elbow angle approaches 180° as the arm straightens. Hip and ankle heights are joint positions above court. They do not measure ground reaction force or sole contact.

## Build on Mac

Install the [Unreal prototype prerequisites](../README.md#practise-on-mac), Python 3, Node, pnpm, Chrome for the browser test and ffmpeg for films. From the repository root run the web dependency install once, then build the review.

```sh
pnpm --dir web-prototype install --frozen-lockfile
cd unreal-prototype
./Scripts/review_study.command
```

The [wrapper](../unreal-prototype/Scripts/review_study.command) builds the editor module once and launches the necessary exports sequentially. Both 18-second films use 1,080 frames under `Saved/Control/Frames` and `Saved/Play/Frames`. The folders retain those PNGs. The wrapper requires fresh frames before encoding, packages the viewer and runs [the Chrome checks](../unreal-prototype/Scripts/test_study.mjs).

| Command from `unreal-prototype` | Result |
| --- | --- |
| `./Scripts/review_study.command --no-films` | Refresh every motion export headlessly and build the viewer without movie links. |
| `./Scripts/review_study.command --versions D --part challenge --exports-only` | Regenerate just D's new feeds. |
| `./Scripts/review_study.command --versions AD --part rally` | Regenerate the rallies and films, then reuse other exports and test the package. |
| `./Scripts/review_study.command --versions D --part varied` | Refresh the mixed game and its film, then reuse the paired exports. |
| `./Scripts/review_study.command --versions D --part paced` | Refresh Court pace and its film. Reuse the other exports. |
| `python3 -B Scripts/build_study.py` | Package existing exports without launching Unreal. Add `--no-films` to exclude older movies. |
| `python3 -B Scripts/build_study.py --first-fit` | Include E from existing exports, plus timed footwork clips when both mixed rallies are present. Add `--out Saved/FootworkStudy` to build separately. |
| `python3 -B Scripts/build_study.py --assets-only` | Rebundle the interface after a viewer edit. |
| `node Scripts/test_study.mjs` | Check all versions, frame stepping, chart channels, marker coverage, responsive layouts and available films. |

The [packer](../unreal-prototype/Scripts/build_study.py) reads `catalog.bin` and `catalog.log` in `Saved/Control`, `Saved/Raw`, `Saved/Fit` and `Saved/Play`. A and D also provide `rally.bin` with `match.log`, `challenge.bin` with `challenge.log`, and optionally `Rally.mp4`. Keep the corresponding `Saved/Playtests/*.jsonl` until packaging. Partial runs require the other exports to exist and use the same mesh. If the skin changes, refresh every version.

Version D requires `Content/Player/CourtSteps.opt`. The wrapper checks that Unreal loaded the steps on every D run. It also enables `--first-fit` when D is requested and the earlier catalogue and rally exports with logs exist in `Saved/Clear`.

The packer discovers `Saved/Varied` and `Saved/Paced` independently. Each needs `rally.bin` and `match.log` for its 3D shots. The optional `Rally.mp4` files become `Varied.mp4` and `Paced.mp4` in the offline folder. A movie older than its motion export is skipped. `--no-films` omits every movie link, including links to films left over from an earlier build. Re-export the corresponding rally with films enabled to refresh it.

`--first-fit` reads the earlier `catalog.bin`, `rally.bin`, optional `challenge.bin` and corresponding logs from `Saved/Clear`. To add the eight time comparisons, keep the earlier mixed `rally.bin`, `match.log` and optional `Rally.mp4` under `Saved/CheckInMixed`. Use the same seed and game settings in `Saved/Varied`. The packer checks that feeds, shots and misses align through the final window. Both exports need at least 24.62 seconds. Only the shared portion of the two movies is used in Footwork. The full D film remains available in Mixed. Test a separate build with `node Scripts/test_study.mjs Saved/FootworkStudy`.

## Compare release timing

From `unreal-prototype`, [rally_timing.py](../unreal-prototype/Scripts/rally_timing.py) reports the near player's inputs. With no paths it reads the latest manual rally. Pass one or more playtests or Unreal logs to compare separate sessions. A log needs its original `Playtest` JSONL file in `Saved/Playtests`.

```sh
python3 -B Scripts/rally_timing.py
python3 -B Scripts/rally_timing.py Saved/Playtests/rally-20261213-192546-B440E7.jsonl Saved/Paced/match.log
python3 -B Scripts/rally_timing.py --through-ms 168229 Saved/Playtests/rally-20261213-192546-B440E7.jsonl
python3 -B Scripts/rally_timing.py --point 16 --details
python3 -B Scripts/rally_timing_test.py
```

* **Releases** includes each forehand and backhand button release. Positive errors are late. The `automated` flag identifies demos even though both modes call the near player `human`. Demos can choose different feeds, preparation and movement assistance.
* **Contacts** counts racket hits among completed returns, including rescued hits. The green split uses released swings with an outcome and an absolute timing error below 78 ms. Use `--green-ms` to test a different interval. Spacing and timing misses follow the game's recorded reason. A green release can still miss for position. Unfinished returns and incoming faults are excluded.
* **Setup gap** compares the player's distance from the planned foot position at load and release, in centimetres along the court surface. The numbers in parentheses count releases with both measurements.
* **Target span** is the range of sampled target times (`ms + releaseInMs`) on each release, summarized as median / maximum with the sample count in parentheses. The first period runs through the load, the second uses only that period's moving bar (750 ms or less left), and the last runs from load to release. Each needs two observation times. Wing changes use the same periods through load and while held. The late check uses the new wing's first observed time with 300 ms or less remaining.
* Older builds freeze the clock at −205 ms. The study stops sampling there and estimates a capped release from the last live target when possible. `~` marks those offsets in `--details`. Approximately 100 ms separate regular samples. A millisecond of drift can be rounding, and brief changes between samples can be missed.
* **Hit vs target** checks every release with a logged hit for either player. The error is actual hit time minus `release.ms − timingMs + 155`. The first number is the signed median and the second is the largest absolute error. The automatic controller records its release after the 240 Hz simulation step, so a difference around −4 ms is expected. This checks game timestamps, independently of the rendered racket.
* For releases with `contactInMs`, the report also checks the remaining time against the release offset, a zero countdown on recorded hits and the locked bar position and green indication. The extra check uses the game's 78 ms threshold even with `--green-ms`. Use `--through-ms` to compare the same interval of an active recording.

## Motion data

The used tennis motion capture dataset was obtained from https://tennisdb.cs.pollub.pl at the Lublin University of Technology.

Julie Emmerson, Laurie Needham, Sean Williams and Steffi Colyer (2026). [Markerless Motion Capture Data of Tennis Players Derived with Varying System Specifications](https://doi.org/10.6084/m9.figshare.32085123.v1). Figshare v1, [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). We selected, filtered, mirrored, rescaled and resampled foot trajectories for the game. See [court footwork capture](court-capture.md) for the processing steps and limitations.
