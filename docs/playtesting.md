# Playtesting

Test one decision at a time. Start with what the player felt, then compare against point logs. These are observations from small sessions, not estimates of match difficulty.

## Unreal rally checkpoint

### Captured movement · `e1b7e27`

Open [Play Rally.command](../unreal-prototype/Play%20Rally.command) on Mac and press **X**. This launches the competitive mixed-feed rally with the committed motion packs. Blender and the local reference videos are only needed for authoring or reference work.

1. Try a settled forehand and backhand, then a running return with a short hold. Watch the transition from the split step into the load, the racket through contact and the first push back into court.
2. Check the release marker against the result. The contact prediction can move during the approach. Holding fixes the target. The centre of green is 155 ms before contact on both wings. The bar freezes on release. A positioning miss can still occur inside green.
3. Press **M** or D-pad down to mark a suspect moment. From `unreal-prototype`, run `python3 -B Scripts/rally_timing.py --details` to inspect the latest manual rally. See [timing diagnostics](stroke-viewer.md#compare-release-timing) for how to read the fields.

In the playtest before the marker fix, all 49 successful manual returns in the first 234 seconds landed within 1 ms of the predicted game time. Six of 44 green releases missed for spacing. The follow-up paired Unreal test kept all 22 release markers fixed and all 18 successful hits on schedule. These checks measure simulation timing. For a visual comparison, include manual play because automatic rallies generally prepare earlier.

### Next pass

Keep this build as the movement reference. Revisit [ball flight and display](physics.md#unreal-rally), tracking, contact detection and positioning assistance together. Try letting a ball pass through to the back fence, holding while approaching a reachable ball and making room when a ball comes straight at the body. Look for continuous ball travel, a convincing racket intersection and small adjustment steps before the plant.

### Native animation after `0a640c8`

James preferred the [native animation](animation.md#unreal-rally) in the 1080p rally. Keep the one-handed ready stance, the left hand joining on the backhand, the closed racket face during the drop and the firmer wrist through contact. Check the trailing step and the finish from behind, especially after a wide sprint.

Power is still hard to read in the legs. Compare a controlled topspin angle with a fully loaded drive off the same feed. Also try a centre feed without moving the stick. With time to prepare, the player should make room for a forehand rather than let the ball pass through their body. These are goals for the next playtest, not behaviours verified here.

### Movement review after `98f9afc`

James approved the revised 1080p rally after a second pass on preparation. Stay neutral on centre feeds until the player holds A or builds lateral momentum towards the stroke. Check both the procedural pose and the captured upper body. When a sprint would carry the player through the ball, brake harder within the existing 56 cm adjustment budget. The running-load regression includes that forehand and a wrong-direction miss that should still miss.

James reported that movement and weight still felt off. His six rally logs showed why. In 99 of 2,566 movement samples the player travelled at least 8 cm less than their speed implied, mostly while accelerating. The foot solver was holding the body within 46 cm of the planted foot. Depending on which foot stepped first, a start could stop the player dead for 58 ms and cost 18 cm. The same clamp cut short the carry through a plant.

The body now leads and the feet follow. See [movement](physics.md#movement) for the model. Other changes in the same review:

- **Acceleration:** the first step is as strong as before, then the push fades towards a sprint. Top speed arrives after 0.48 s, not 0.32 s.
- **Arriving:** with time in hand the player slows steadily into the setup instead of sprinting and stopping dead.
- **Leaving:** the push out of a shot builds over a quarter of a second.
- **Body:** longer strides with a flight phase, a lean into each push and a camera that eases after the player.
- **CPU:** it keeps recovering until it reacts to your shot. It used to stop the moment you made contact.

A scripted stand-in plays Club by hand in `check`. It reacts after 200 to 275 ms, presses A 300 to 650 ms before the release and releases 50 ms early on average, like the logged sessions. It measures how the court plays, not how it feels.

| Build | Balls out of reach | Points won |
| --- | --- | --- |
| `98f9afc` | 2.6% of 2,765 shots | 100 of 229 |
| Foot solver fixed, nothing else | 1.4% of 2,812 shots | 94 of 193 |
| This review | 2.2% of 3,710 shots | 113 of 291 |

The fix alone made Club easier, so the gentler acceleration spends that gain. Three or four seeded runs of 60 to 90 points each give these figures. Treat the difference between 2.2% and 2.6%, and between the win rates, as noise.

Check these first, in this order:

1. Start a run in each direction from a standstill. Both should leave at once.
2. Sprint wide and hold A early. The player should glide into the setup. Compare with pressing A late.
3. Hit on the run, then reverse. The plant carries about 15 cm further than before at the same speed, and the first steps back are softer. Say if recovery feels late.
4. Watch the court while you change direction. It should no longer jump with each first step.


James preferred the visibility and camera changes at `7e5e3bd`. The final session was a visual check, not a difficulty test: six of seven points ended without a swing.

- **Ball:** A fixed-size ball looked oversized beside the opponent. At true scale it was only about three pixels across at the far baseline. The [visibility adjustment](physics.md#scale-and-visibility) makes that about six pixels at 1080p while retaining perspective. Bounces, line calls and racket contact still use a 6.70 cm ball.
- **Court:** The camera tracks sideways without turning. The far service line had gaps up to 95 pixels long as the camera turned. No gaps appeared in the nine revised 1080p samples. Check again at other resolutions or after changing the camera.
- **Swing:** The 1080p preset uses 100% render scale, FXAA and no motion blur. The racket moves as one rigid object. Check that the rim stays visible through contact and that the strings don't distract in motion. The mannequin's reference height is 182.6 cm and the adult racket is 68.5 cm long.

Run `./unreal-prototype/launch.command check` for the practice and rally regressions, then `./unreal-prototype/launch.command rallycheck 1080p` for the scripted visual comparison. Both passed at this checkpoint. Inspect `unreal-prototype/Saved/Rally*.png` before another run overwrites them. These checks don't establish sustained frame rate or iPhone performance.

### What to preserve in play

James preferred `90acc05` on Club. He won four of seven points in a 38-shot session. Keep manual recovery, carry through preparation, the 56 cm final adjustment, held-stick aiming and the reward for a well-timed crosscourt shot. Those changes went in together, so the score doesn't isolate their effects.

The only mark came half a second into point 3. Point 2 had just ended on a release logged 162 ms early, just outside the 160 ms cutoff. We don't know whether that was what felt wrong. Watch for a repeat before changing the timing window.

Run `python3 unreal-prototype/Scripts/playtest.py` to read the latest local rally. Use `--point 2` to see individual decisions and input events. A mark can refer to the previous point. See the [controls and log format](../README.md#review-a-playtest).

Compare the first human athlete with the mannequin on the same low backhand and running forehand. Keep the camera, contact timing and controls fixed. Dedicated face buttons for shot types are still an option, not part of this test.

## Three.js reference

| Reference build | What we learned |
| --- | --- |
| `a6f3b8c` → `bed28f7` | Automatic contact made it possible to stand still holding Space. Moving, committing to a direction and releasing to swing created a meaningful trade-off. |
| `fadf2c5` | Players needed visible preparation, assisted spacing and a way to hit a clean shot without charging. |
| `7c1a253` → `858fec4` | The first CPU was hard to read. We added visible preparation, earlier shot selection, local logs and a grace period for held aim keys. |
| `858fec4` | James lost nine recorded points. In point six, four deep drives came back hard despite the CPU taking them below 60 cm, within 100 ms of the bounce. |
| `eb8b0ea` | Softer, central replies made attacking possible. James won one of seven points. Five losses were early releases aimed at full width, all wide. |
| `3da0965` | Safer aim, depth assistance and power drives. Two wins in six points, both finished with drives. An approach stalled at the old movement boundary after forcing a floater. |
| `382d751` | Net play added. Automated tests cover the approach, volley and lob mechanics. The next question is whether approaching feels worth the risk. |

### Reading the web logs

The local Vite server appends one JSON object per completed point to `~/.local/state/baseline/playtests.jsonl`. Chrome smoke tests use `smoke.jsonl` separately. Production builds don't save these logs. Keep raw logs out of Git.

Group by `session`, `round` and `mode` before comparing points. Mode 3 is competitive play. `events` holds simulation times in milliseconds, excluding pauses. `contactIfStationaryMs` is a prediction at the receiver's current depth. `firstInput` records a control change, not when the player noticed the shot. Check movement already in progress, load and release, contact height, charge, bounce, and the final reason together. Older records lack some fields.

### Net play reference

Try a deep approach, an approach off a weak ball and a deliberate retreat against a lob. Note whether the character steps the wrong way, whether the volley cue arrives in time, and whether the CPU punishes an unearned approach. Compare those points with the isolated feeds in mode 4.
