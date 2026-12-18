# Tennis Athlete Engine

[Launch the game](../unreal-prototype/Tennis%20Athlete%20Engine.command) on a Mac with Unreal 5.9. You play the blue athlete on the near baseline. The other player opens each point with a forehand feed. The feed gives you a split-step cue and does not count towards the rally length. The game scores points, deuce, advantage and games. This is baseline practice. There are no serves, volleys or overheads in this mode.

## Play a point

Move towards the bounce with **WASD** or the **left stick**. The stick has a single circular dead zone. Nudge it for a small adjustment or push it to the edge to run, including on a diagonal. Press **Enter** or gamepad **A** to start. Press a shot button once per incoming ball. From the press, the movement input aims the return. Forward adds depth, back shortens it, and left or right chooses a lane.

| Stroke | Keyboard | Xbox | Try it when |
| --- | --- | --- | --- |
| Flat | Space | A | You have time to set your feet under a high ball |
| Topspin | B | B | You need height over the net or a short crosscourt angle |
| Slice | X | X | You are late or need a low reply to buy time |
| Lob | Y | Y | You need time to recover from outside the singles line |

**Tap** and steer for placement. The aim stays live until the last 190 ms. A compact stroke can release you sooner if a foot can take your weight. **Hold** to build power and release as the marker enters the green band. The default Accessible assists also let you hold through contact for a safe swing. Simulation requires you to release. A late press can leave only a block or miss the window.

A tap up to 190 ms before the other player hits carries into the next return. You can also press earlier and keep the button down. A held button from your last swing will not start a new one.

Start back towards the middle as the racket comes through. A fresh direction on landing takes priority over automatic recovery. Try a second direction if the other player sends the next ball behind you. Watch for the outside foot taking the load before the hips reverse.

## Learn from a return

| Keyboard | Xbox | Action |
| --- | --- | --- |
| P | Menu | Pause and change CPU, surface, movement or assists |
| Q / E | LB / RB | Change settings page while paused |
| G | D-pad up | Show movement, predicted contact and shot paths |
| M | D-pad down | Mark a moment in the playtest log |
| R | D-pad left | Retry the incoming ball from the same state |
| T | D-pad right | Replay the recorded inputs with current settings |
| F | Right stick click | Change speed during a retry or replay |
| Backspace | View | Return to the live rally |
| C | | Toggle the close camera |
| H | | Hide or show the HUD |

Try tapping B out wide, then press R and drive the same feed. Compare ball flight, the way the shoulders turn, the distance you carry after impact and the first step back. Retry and replay restore the original ball, opponent, score and random state. The athlete launcher keeps its automatic assist settings in `Saved/AthleteAssists.txt`. The two explicitly saved custom slots are shared with the earlier rally.

## How a return works

The [reference notes](topspin/FINDINGS.md) suggested treating racket contact and the first usable exit as events in one movement. Baseline uses its own motion data, movement model, shot selection and ball physics.

1. At 240 Hz, [movement](../unreal-prototype/Source/Baseline/AthleteMovement.cpp) advances the player's velocity, foot support, balance and turning state. A planted reversal follows a recorded brake. Recovery can lead into a split as the other player hits.
2. The [interception planner](../unreal-prototype/Source/Baseline/Intercept.cpp) evaluates post-bounce samples for both wings. It prices the distance, time spent braking, carry, height, stance and first steps out. It runs short simulations of the promising approaches with the same controller that drives play.
3. A press selects a stroke and an approach. An early tap can select a quieter recording for the same wing and contact time. [Shot making](../unreal-prototype/Source/Baseline/ShotMaking.cpp) converts the direction, timing, pressure and stroke into a racket path. The ball leaves the actual simulated string bed. A shot can hit the frame, net or fence, land out, or beat an opponent who was moving the wrong way.
4. Both players use the same simulation. The [opponent](../unreal-prototype/Source/Baseline/RallyTactics.cpp) can start from the observed direction of the incoming ball, then choose a target and timing. It uses court position, momentum and the recent pattern of wide drives. Club and Competitive differ in reading time, court coverage and timing error.

## Motion coverage

The [motion bank and credits](court-capture.md#athlete-passages) describe the 93 source trials. The first launch generates two skeletal players, a ready loop, footwork sequences, an Unreal Pose Search schema, three databases, a Chooser and `ABP_Athlete` locally under `Content/MovementStudy`. Both players use Motion Matching with 400 ms of predicted movement and recent pose history. [Recorded actions](../unreal-prototype/Source/Baseline/AthletePose.cpp) blend over locomotion at the split, brake and stroke. The [rig](../unreal-prototype/Source/Baseline/AthleteRig.cpp) controls foot placement, knee reach and racket continuity. The racket stays aligned with the palm as the player brings it back in front.

[Court audio](../unreal-prototype/Source/Baseline/AthleteSound.cpp) uses sole landings, contact quality, speed and spin. The short ball trail uses the last few flight positions and restarts at a bounce or hit.

Running groundstrokes can combine the lower body from a sprint with the torso and arms from a different stroke. Some angled retreats use rotated steps. Lob height and emergency blocks adapt groundstrokes. The four cut recordings offer limited slice variety. The source does not label a measured ball impact for every stroke. Racket orientation, contact times and support are estimated. Difficult running backhands, low slices and extreme reaches deserve particular attention in playtests.

## Checks and recordings

From `unreal-prototype` run `./launch.command athlete check`. It builds the editor target and generates assets as needed. It exercises scripted inputs, scoring, unassisted timing, shot switching, replay, placement and 100 simulated points at each CPU level. It injects stalls at 30, 60 and 120 Hz to check that players and ball catch up together. It also checks 576 feeds across the 36 combinations of surface, air and movement. It then runs a warm-up and 33 seconds on the actual court, including both Unreal animation graphs. The [trace checks](../unreal-prototype/Scripts/check_athlete.py) inspect joint positions, grip depth, clearance between racket and body, foot travel and shot contacts. For contacts between frames, the check interpolates the visible strings from the two skeletal poses and compares their centre with the simulation. A scripted exchange can expose motion faults. It cannot judge how responsive the controls feel.

- `./launch.command athlete bake` regenerates the local animation assets.
- `./launch.command athlete film` needs ffmpeg and captures a 60 fps rally in `Saved/Athlete/Baseline-Rally.mp4`. Add `-AthleteClose` to study the near player or `-CleanCourt` for a clear view.
- `Saved/Athlete/points.csv` records simulated contact and landing data. `inputs.csv` compares fixed controller strategies. `Saved/Playtests/rally-*.jsonl` includes marked moments, velocity, footwork, shot choice and recording IDs. Times use the simulation clock.
