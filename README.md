# Baseline

A singles tennis game. The [native Unreal prototype](unreal-prototype/) has baseline rallies against the CPU and a separate groundstroke drill. The [Three.js prototype](web-prototype/) remains the reference for net play and overheads.

## Rally against the CPU on Mac

Double-click [Play Rally.command](unreal-prototype/Play%20Rally.command) for the 1080p competitive playtest with varied feeds, captured movement and a repeatable first ball. This uses the installed Unreal 5.9 editor in game mode. Press **X** to start. Use the left stick or **WASD** to run. Hold **A** on the controller or **Space** on the keyboard to aim and release in the green. **B** cycles the shot, **Y** shows guides, **P** pauses and **M** or D-pad down marks a moment in the playtest log. For an easier opponent, pause and change **CPU level** to Club.

The bar shows when to **release**. Green is centred 155 ms before planned contact on both wings, with 78 ms on either side. The marker freezes when you let go. A green release can still miss if you’re too close to the ball or too far away. See the [playtest checkpoint](docs/playtesting.md#unreal-rally-checkpoint) for what to try.

The launcher passes `-MixFeeds -CourtPace -Competitive -RallySeed=380119`. The CPU times its approach and recovery. You control your own run and return to centre. With mixed feeds, planned swing speed, lift, spin and timing influence the return. The regular `rally` command retains the earlier feeds and ball response for comparison.

For a closer look, open `unreal-prototype/Saved/Study/index.html` after generating the [stroke review](docs/stroke-viewer.md). It has separate timelines for the controlled rally, matched footwork, varied shots and court pace. The [groundstrokes](docs/optical-capture.md) and [court steps](docs/court-capture.md) come from different captures. Both packs and the Blender-built skin ship in the repository.

Use `./unreal-prototype/launch.command rally 1080p` for the sharper graphics test. It requests 1920×1080 at 100% render scale, disables motion blur and uses FXAA so fast swings don't blend with previous frames. Thin strings can still shimmer. Omit `1080p` for the original 720p window and Unreal's default anti-aliasing. Both use the same game code.

Run `./unreal-prototype/launch.command rally` and press X. Each point starts with a feed to you. Move into position with the left stick, then hold A to aim. Release in the green. Press B to cycle through topspin, flat, slice and high loop. The next point starts automatically. Games use deuce and advantage. There are no serves or sets yet.

Both players use [live groundstrokes](docs/animation.md#unreal-rally) and original stylised human models. A settled two-handed backhand steps into court. A late or wide one stays open. Stretched, crowded and retreating arrivals change the swing and footwork on both sides. Press H or LB to see the underlying mannequin. For the same rally without the step-through use `./unreal-prototype/launch.command rally 1080p -OpenStance`. Use `-PreviousMotion` for the same gameplay with the motion from `2a01be5`. The older pose system is available with `-LegacyPose`. Rally mode needs no Blender export or local video tracks. The packaged Mac app predates rally mode.

For the earlier procedural comparison, open `unreal-prototype/Saved/Library/index.html` for the [motion library](docs/animation.md#motion-library). It has 47 orbitable examples, including seven shots from a continuous rally. Choose a **Pressure** shot and press **Pressure** to compare the three recoveries. **Spin** lines up flat, topspin and slice for a given height and wing. **Before** replays the same feed beside the previous version. Switch to **Side** or **Feet** and turn **Follow** off to see the weight transfer against a fixed court. Toggle **Elbows**, press C for contact and step through the swing with the arrow keys. To regenerate the library and Unreal videos, run `./unreal-prototype/Scripts/review_library.command` after installing the web prototype dependencies.

The [six-feed review](docs/animation.md#compare-six-groundstrokes) lines up low, middle and high balls at contact, from behind and from court level. Open `unreal-prototype/Saved/Drives/index.html` after generating the videos.

`./unreal-prototype/launch.command check` tests the drill, rally, movement and stress simulations. It fails if any of the four doesn't pass. `./unreal-prototype/launch.command rallycheck` runs both sides automatically and saves screenshots to `unreal-prototype/Saved/Rally*.png`.

Add `-FramesFrom=16.2 -FramesTo=17.35` after the resolution to save every frame between those game times to `unreal-prototype/Saved/Frames/`. Add `-RealTime` to run at the display's pace instead of a fixed 60 frames a second. The `Rally pacing` line then reports the frame interval and how many simulation steps each frame ran.

Hold A while running to keep your momentum and use the stick to aim. With time in hand, your player eases off over the remaining distance and sets their feet at least a quarter of a second before contact. A late arrival still brakes hard. The game can adjust your position by up to 56 cm in the last 380 ms before contact. After hitting, your player carries their momentum through the plant for 240 ms, then follows the stick. The first push out of a shot has 70% of its usual strength and returns to full over the next quarter of a second. Centre the stick to stop. There’s no automatic return to the middle.

From a wide position, aim across the court and release in the green for a shorter, wider angle. Press Menu or P and use left or right on **CPU level** to switch from Club to Competitive. Club reacts later, covers less ground and aims farther inside the lines.

### Review a playtest

Press D-pad down or M during play to mark a moment for review. Run `python3 unreal-prototype/Scripts/playtest.py` for the latest human rally or add `--point 3` for the third point. No export is needed. Pass a `.jsonl` path to inspect an older session, a drill or an automated run.

Each run writes its own local file under `unreal-prototype/Saved/Playtests/`. `rally-`, `drill-` and `auto-` distinguish sessions. The game logs inputs, CPU decisions, contacts, bounces and results, with movement samples about every 100 ms during play. Coordinates are world centimetres, velocities are cm/s and spin is rad/s. Positive `timingMs` means late. On a shot, `actor` is the hitter. On a bounce in a rally it is the receiver. `carryCm` estimates travel from the existing run. `assistCm` counts the final adjustment beyond that run.

## Practise on Mac

With Unreal Engine 5.9, Xcode and the Metal toolchain installed, run `./unreal-prototype/launch.command` from the repository root. Set `UE_ROOT` if the engine isn't in `/Users/Shared/Epic Games/UE_5.9`. A packaged build opens directly from `unreal-prototype/Binaries/Mac/Baseline.app`.

| Xbox | Keyboard | Action |
| --- | --- | --- |
| X | X | Start or stop the ball machine. It alternates forehands and backhands by default. |
| Left stick | WASD | Move. While preparing, aim instead. Forward aims deep. |
| Hold A, then release | Space | Load, then swing. Release in the green. |
| B | B | Cycle topspin, flat, slice and high loop for your return. |
| Y | Y | Show the predicted path, bounce, setup, contact, movement and balance. |
| Menu, then D-pad | P, then arrows | Pause and configure feeds, hard court, air and return. Press Menu or P to resume. |

For a wide ball, start running before holding A. Your player can carry that run into the swing. Centre the stick before aiming to avoid carrying your movement direction into the shot. Without feeds, hold left as you start loading to practise a backhand.

Run `./unreal-prototype/launch.command check` for the physics, movement and stress checks and a scripted two-ball drill. The check saves frames and `Check.log` in `unreal-prototype/Saved/`. Use `controller` for the input test or `editor` to open the project with Unreal MCP on local port 18759.

## Compare strokes at court level

The editor drill starts with the skeletal mannequin. Run `./unreal-prototype/launch.command play` and use RB or R to switch between the mannequin and the procedural player. The packaged Mac app lacks the editor's AnimGenOffline mannequin. This earlier drill uses a procedural skeleton solver. Use the rally launcher for captured movement.

See the [forehand footwork study](docs/animation.md#compare-the-split-step-forehand-and-recovery) to compare the earlier rally, procedural footwork and a Blender-authored drive on the same point.

### Test motion from video

`Saved/Capture/motion.html` compares the current mannequin (A) with the same simulation driven in part by Apple Vision's 3D joint estimates (B). Choose **Side · Unreal only** to inspect depth. The reference stays at the recorded angle. No footage leaves the Mac.

From `unreal-prototype`, with `Djokovic Technique.mp4` in Downloads:

```sh
uv run --with pillow Scripts/technique.py --rig --references
swift Scripts/joints.swift Saved/Rig/Djokovic-*.jpg
swift Scripts/pose3d.swift Saved/Rig/Djokovic-*.jpg
python3 Scripts/retarget.py
./launch.command capture
uv run --with pillow Scripts/technique.py --capture
open Saved/Capture/motion.html
```

The 2D overlay is a separate estimate. The 3D pass transforms Vision's coordinates into camera space, removes pelvis translation and smooths the result. Each local `Saved/Capture/stroke*.csv` has 60 rows at 30 Hz. Row 30 (zero-based) is the intended contact. Each row contains a blend weight followed by XYZ triples in centimetres, in the order in `Scripts/retarget.py`. Replace those files to try other estimators on the same strokes.

`CapturedPose.cpp` uses these tracks in comparisons and `-LegacyPose` rallies. The simulation still controls travel, planted feet and contact. The moving forehand falls back to the game after contact because the estimate turns the torso the wrong way. A side render helps spot errors but cannot validate depth without a second recording.

### Compare the stabilised hybrid

After extracting the four 3D tracks above, run `./launch.command hybrid` and `uv run --with pillow Scripts/technique.py --hybrid`. Open `Saved/Hybrid/motion.html`. A is the game pose, B is the original Vision blend and C keeps the Vision torso and arm cues but uses the game's footsteps, a knee direction based on stance and limited wrist and racket roll.

`./launch.command audit` skips screenshots. Run `python3 Scripts/check_motion.py Saved/Hybrid/audit.log` to check the solved bones. The script reports abrupt frame changes in the controls and rejects C if it crosses the review limits, moves a foot away from its game position or changes the racket orientation at contact. The limits flag frames to inspect, not biomechanical guarantees.

### Compare timing

`Saved/Timing/motion.html` compares the previous mannequin with the revised anticipation and recovery. To rebuild from `unreal-prototype`, first preserve the four original mannequin sheets from the `8a30ebb` rig review. The comparison needs those local files. Don't substitute a fresh capture of the revised player for the original.

```sh
mkdir -p Saved/Timing
cp -n Saved/Rig/motion{1,3,5,7}.jpg Saved/Timing/
swift Scripts/joints.swift Saved/Rig/Djokovic-*.jpg
./launch.command timing
uv run --with pillow Scripts/technique.py --timing
open Saved/Timing/motion.html
```

Estimated joints are optional. Apple Vision tracks the largest visible pose in each reference frame. The orange point is its estimated pelvis, not a measurement of body weight. Missing or obscured joints can drop out. These estimates don't drive the Unreal player.

To compare the same motion on both players, run these commands from the repo root:

```sh
cd unreal-prototype
./launch.command rigcheck
uv run --with pillow Scripts/technique.py --rig
open Saved/Rig/motion.html
```

The skeletal review keeps its frames and feedback separate from the stance comparison below.

Open `unreal-prototype/Saved/Technique/motion.html` after building the review. It keeps the original reference numbers for three Djokovic backhands (#1, #2, #8) and a moving forehand (#16). Each has its own scripted setup. Press Space to pause, then use the arrow keys to step through contact. Switch to Grip close-up for the Unreal hands. Choose A, B or Neither and export the feedback before changing browsers. Reference timing is approximate.

To rebuild with Unreal 5.9, FFmpeg and uv:

```sh
cd unreal-prototype
./launch.command technique
uv run --with pillow Scripts/technique.py
open Saved/Technique/motion.html
```

The script expects `Djokovic Technique.mp4` in Downloads or the repo root. Pass a folder as the first argument to use another location. The original recordings, frame sheets and feedback stay local. The selected times are specific to this edit of the recording.

The two variations use the same feed and change forward hip travel and how closely the feet gather on the move. They aren't motion captures. `Saved/Technique/capture.log` records the simulated hip position, shoulder turn, foot heights, racket gap and pace. Hip motion is a visual cue, not a measurement of foot pressure.

## Play the web reference

Use Node 24 or newer and pnpm. From the repository root:

```sh
pnpm --dir web-prototype install --frozen-lockfile
pnpm --dir web-prototype dev --port 5173 --strictPort
```

Open [localhost:5173](http://localhost:5173/). Press Space to start. Move with WASD or the arrows. Hold Space to aim with those same keys, then release in the green. Press **4** to practise volleys or **3** to start a fresh rally session.

## Check the web reference

```sh
pnpm --dir web-prototype test
pnpm --dir web-prototype build
pnpm --dir web-prototype smoke
```

The smoke test needs the dev server on port 5173 and Google Chrome. The other checks run without a browser.

## Project notes

- [Vision](docs/vision.md) and [gameplay](docs/gameplay.md): what we're making and what the player controls.
- [Physics](docs/physics.md) and [animation](docs/animation.md): how a shot works and how to make it look convincing.
- [Playtesting](docs/playtesting.md): what changed after each test and how to interpret the local logs.
- [Engine research](docs/engine-research.md) and [roadmap](docs/roadmap.md): what to try next and how to decide.

Keep each playable version self-contained at the top level. Keep shared findings in `docs/`. A new engine should never be required to run the web game.
