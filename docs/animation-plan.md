# Animation plan

*14 December 2026*

Can [recorded human movement](court-capture.md) follow a rally that James controls, and does that rally feel good to play? James reviews each film and playtests the game. Check the hits before sharing a single local film with one question. Keep films and notes in `~/git/docs/game/review/`.

## Recorded rally

Open [Play Recorded.command](../unreal-prototype/Play%20Recorded.command) and press **X**. The blue player uses recorded motion. The far player uses the usual CPU animation. Both this launcher and Play Rally start on Competitive with the same seed. Play Recorded starts on Human. You can change either setting in the pause menu.

[RecordedRally](../unreal-prototype/Source/Baseline/RecordedRally.cpp) reads the simulation after each step. It matches recorded runs to the current speed, direction and pose. When you load, it projects where the run will finish and chooses a whole swing for the expected reach and height. Backhand drives use two hands. Backhand slices use one-handed recordings. Those clips have no measured spin or slice labels.

**Preparation and recovery.** The search favours lateral steps that keep the chest facing the net and bring the feet down under braking. As the player slows, the last step keeps playing through a 300 ms blend. The current foot positions guide where the player settles and which leg takes the weight first. The next run or swing can interrupt the blend at any time. Harder swings can keep up to 80 ms more of the recorded finish.

**Waiting.** The [court drills](court-capture.md#live-rally) have no sustained wait for an opponent to hit. The ready stance borrows the hip rise and staggered heel lifts from a change of direction in P10, drill 04, samples 4945–5025. We reduced the movement, kept the forefeet planted and alternated sides. The sway eases during a long wait. Opponent contact doesn't trigger a hop or a turn.

**Late release.** In the first playtest, a backhand on point 15 had just one simulation step between release and contact. Holding the shot used to freeze the racket 95 ms early. Now the swing continues as the ball approaches. Releasing still determines whether the game awards a hit. The [drill check](../unreal-prototype/Source/Baseline/Drills.cpp) compares the racket path at every step of a backhand released on time and another released one tick before contact.

**Next playtest.** James found the weight of the direction change broadly reasonable. Watch the plant and push back towards centre, especially after a sprint or a hard drive. Mark awkward moments with **M** or D-pad down. Revisit speed-dependent braking and recovery time after judging the new animation. The player movement rules and hitboxes are unchanged.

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

Choose **Movement → Human** in the pause menu or use `-HumanMovement`. It changes [starting, stopping and ball pace](physics.md#movement). Play Recorded starts with this setting.

### Step 1 results

The [coverage test](animation-review.md#how-many-balls-the-recordings-can-serve) also checked the path at quarter intervals. With all 93 trials and one cut, recordings followed 38% of Club runs in Human and 16% in Sharp. For Competitive the figures were 63% and 22%. In a scripted 60-point run, Competitive averaged 37.6 shots per point in Human and 20.7 in Sharp. Check how that pace feels in play.
