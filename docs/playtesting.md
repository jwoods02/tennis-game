# Playtesting

Test one decision at a time. Start with what the player felt, then compare against point logs. These are observations from small sessions, not estimates of match difficulty.

## Unreal rally checkpoint

Use `7e5e3bd` as the Mac reference for the next athlete comparison. Run `./unreal-prototype/launch.command rally 1080p`, select Club and press X. Use the editor build, not the older packaged app. For the same upper-body movement, keep the four local [motion tracks](../README.md#test-motion-from-video) available.

### What to preserve on screen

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
