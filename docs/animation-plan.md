# Animation plan

*14 December 2026*

Can [recorded human movement](court-capture.md) follow a rally that James controls, and does that rally feel good to play? James reviews each film and playtests the game. Check the hits before sharing a single local film with one question. Keep films and notes in `~/git/docs/game/review/`.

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

## Next playtest

1. Move the search into the game. Let the stick and the live ball drive the rally and choose recorded movement as it unfolds. Keep Sharp unchanged.
2. Play a point against the CPU. Address what stands out most, whether that's the grip, the missing split step or the opponent's movement.
3. James can start a ten-minute phone recording with a real player and racket when the missing movements are clear. The metronome drill alternates sides and has little backward movement. It lacks a split step and a turn back to the same side without a swing.

### Recorded rally

[Play Recorded.command](../unreal-prototype/Play%20Recorded.command) feeds balls to a predetermined run. James found the straight forearm racket and the contact distracting. Retire this experiment once the live version is playable.

## Step 1. Human movement mode

Choose **Movement → Human** in the pause menu or use `-HumanMovement`. It changes [starting, stopping and ball pace](physics.md#movement). James has yet to play it.

### Step 1 results

The [coverage test](animation-review.md#how-many-balls-the-recordings-can-serve) also checked the path at quarter intervals. With all 93 trials and one cut, recordings followed 38% of Club runs in Human and 16% in Sharp. For Competitive the figures were 63% and 22%. In a scripted 60-point run, Competitive averaged 37.6 shots per point in Human and 20.7 in Sharp. Check how that pace feels in play.
