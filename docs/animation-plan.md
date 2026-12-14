# Animation plan

*14 December 2026*

**The baseline rally is ready for gameplay work.** James playtested the active recovery in `0ec5d2f` and liked the result. Both ends of the court now use that animation. Keep this build as the comparison when changing [shot selection and contact](roadmap.md#next-make-the-baseline-rally-fun).

## Recorded rally

Open [Play Rally.command](../unreal-prototype/Play%20Rally.command) and press **X**. Play Recorded opens the same game. Both start on Human movement and Competitive with seed 380119. You can change either setting in the pause menu.

[RecordedRally](../unreal-prototype/Source/Baseline/RecordedRally.cpp) reads the simulation after each step. The two players share [118 swings and 2,617 candidate step starts](court-capture.md#live-rally) from 15 trials. Each matches runs to its own speed, direction and pose. When a player loads, the animation projects where the run will finish and chooses a whole swing for the expected reach and height. Backhand drives use two hands. Backhand slices use one-handed recordings. Those clips have no measured spin or slice labels.

**Preparation and recovery.** The search favours lateral steps that keep the chest facing the net and bring the feet down under braking. As the player slows, the last step keeps playing through a 300 ms blend. The current foot positions guide where the player settles and which leg takes the weight first. The next run or swing can interrupt the blend at any time. Harder swings can keep up to 80 ms more of the recorded finish.

**Waiting.** The [court drills](court-capture.md#live-rally) have no sustained wait for an opponent to hit. The ready stance borrows the hip rise and staggered heel lifts from a change of direction in P10, drill 04, samples 4945–5025. We reduced the movement, kept the forefeet planted and alternated sides. The sway eases during a long wait. Opponent contact doesn't trigger a hop or a turn.

**Late release.** In the first playtest, a backhand on point 15 had just one simulation step between release and contact. Holding the shot used to freeze the racket 95 ms early. Now the swing continues as the ball approaches. Releasing still determines whether the game awards a hit. The [drill check](../unreal-prototype/Source/Baseline/Drills.cpp) compares the racket path at every step of a backhand released on time and another released one tick before contact.

## What to preserve

- In `./launch.command recorded check`, the opening 33 seconds produced 12 hits on each side. All 1,981 player and ball samples and every playtest event matched the previous build. The [contact check](../unreal-prototype/Scripts/check_recorded.py) checks the hitter, support grip and string centre on both sides, including the far player's rotation into court coordinates.
- Run `./launch.command recorded drills` for the 20 fixed feeds, the late backhand and the weight shift after stopping in either direction. Run `./launch.command check` for the 67 simulation results. Compare [old and new films](playtesting.md#test-a-change) at game speed. The local reference is `~/git/docs/game/review/both-players/replay.mp4`.
- The game still decides reach, timing and whether a hit counts. The racket is fitted to the scheduled contact. A convincing hit can coexist with a frustrating miss. Mark those with **M** or D-pad down and check the [playtest log](playtesting.md#read-a-playtest) before changing the motion.

## When to expand the library

The [earlier coverage study](animation-review.md#how-many-balls-the-recordings-can-serve) found a matching run for 60% of balls with 15 trials and 69% with all 93, allowing one cut. That was a path test on the older movement model. Repeating the same drill leaves some situations rare.

1. Collect examples of trouble during gameplay. Start with balls at the body, backpedalling, short adjustments and recovery after a wide sprint. Compare both wings and both players. Some shoes still slide during a blend.
2. For a missing movement, first search the other 78 cached trials. For abrupt joins between usable poses, inspect the incoming speed, supporting foot and turn across the cut. For waiting, look for footage of a player reacting to a real opponent with the steps before and after the landing.
3. Once the shot controls settle, prioritise labelled slices, compact blocks and full drives at different heights. Test whether a player can read the opponent's choice with the guides off. Save serves, volleys and overheads for their gameplay work.

## Stitched replay

James would playtest at the quality of `step-2/replay.mp4`. He spotted a couple of jittery cuts. The [search](../unreal-prototype/Scripts/stitch.py) made about six cuts per ball and shifted the body a median 68 cm. Those figures alone would have ruled out a replay that looked convincing to him.

**Contact looked convincing to James** in `racket/replay.mp4`. Keep the logged ball flight and the swing timing. [Racket motion](../unreal-prototype/Scripts/racket.py) comes from [optical groundstrokes](optical-capture.md) that tracked a racket. The search favours swings with similar reach and contact height. It lines up the shaft crossing with the logged hit, turns the racket about the hand and shifts the run to meet the ball.

**Recovery and grip** are the focus of `grip/replay.mp4`. James spotted an awkward recovery at 5 seconds and an open hand during the backhand preparation at 41 seconds. A wrist jump at 5.45 seconds came from a sprint after the drill. Overlapping cuts could also interrupt the previous blend. The new replay blends those cuts together, brings the racket in front of the chest between swings and closes the fingers around the handle. The final slow-motion clip shows the recovery from the side.

To reproduce the full-speed view, run these commands from `unreal-prototype` with NumPy, the cached trials and a `rallycheck` log.

```sh
review=~/git/docs/game/review
python3 -B Scripts/stitch.py "$review/step-2/rally.log" "$review/racket"
./launch.command capture film "$review/racket/replay.opt" -CaptureView=3
```

The [viewer](../unreal-prototype/Source/Baseline/ContinuousCapture.cpp) saves `Saved/Capture/Take01.mp4`. For a closer look at contact use `-CaptureView=1` for forehands and `-CaptureView=4` for backhands.

## Step 1. Human movement mode

Human is the default in Play Rally. It changes [starting, stopping and ball pace](physics.md#movement). Switch to Sharp in the pause menu to compare with the same animation.

### Step 1 results

The [coverage test](animation-review.md#how-many-balls-the-recordings-can-serve) also checked the path at quarter intervals. With all 93 trials and one cut, recordings followed 38% of Club runs in Human and 16% in Sharp. For Competitive the figures were 63% and 22%. In a scripted 60-point run, Competitive averaged 37.6 shots per point in Human and 20.7 in Sharp. Check how that pace feels in play.
