# Playtesting

Play full points at game speed. Start with what the player felt, then use the point logs and replay to investigate. These are observations from small sessions, not estimates of match difficulty.

## Motion Matching · 18 December 2026

Open [Motion Matching](../README.md#motion-matching-on-mac) for the new graph or [Movement Lab](../README.md#movement-lab-on-mac) for the baseline. Compare a whole return and the next ball. Take one early, then let one pull you wide and try to recover. Watch the other player too. Which movement would you keep? Where did you feel the character get in the way?

Press M during a point to mark the moment. In the [new graph](tennis-graph.md), the playtest log includes both players’ latest displayed pose at each sample and mark. T replays the inputs, R lets you play the return again and Backspace leaves practice. Judge the live point first. A fresh animation search on retry can choose a different step.

## Interactive movement · 18 December 2026

**James rejected both settings in `94fca79`.** Both slid, direction changes lacked weight and neither felt close to the existing rally. The settings felt almost identical. The earlier check confirmed a difference in braking distance and that the feet moved. It missed whether the shoe stayed still against the court.

**James rejected the planned steps in `4b2ea95`.** The athlete plodded sideways, lacked a convincing push out of turns and handled the racket awkwardly. The previous test had caught a doubled root displacement and reduced measured shoe travel to 4.2 cm over 380 frames. It also rewarded keeping one shoe down at all speeds. The athlete lost the flight, hip rotation and weight shifts of the [filmed examples](footwork-reference.md).

**Baseline accepted for comparison.** James found the player much better after the return to whole-body captures, though still close to the original rally. [Movement Lab](../README.md#movement-lab-on-mac) now includes the live rally. Play a few points normally. Watch the opponent hit, chase a wide ball, strike and recover for a ball behind you. Mark where the illusion breaks with M or D-pad down. R retries the incoming ball and T plays back the last inputs. Check whether the player turned into an actual run, which foot arrested the momentum and whether the free arm and racket belonged to that movement.

**Automated checks.** The warm-up drives two changes of direction and a release to neutral. Sample the actual outside forefoot on the rendered skeleton through the loaded interval around each reversal. Measure hip height and lateral support at the change of sign. Then run a seeded competitive exchange and check the selected movements, final skeletal joints, grip and shot contacts. No threshold can approve the feel.

<details>
<summary>Retired settings and scripted results at 94fca79</summary>

Both use the same skeletal player, corrected passages, racket and 4.3 m/s top speed. At 60 Hz the script holds right for one second, holds left until the player is running the other way and releases. Carry is the distance travelled from the change of input until lateral velocity first reaches zero or changes sign.

| Setting | Acceleration | Braking | Distance in first 0.5 s | Carry | Time to reverse |
|---|---|---|---|---|---|
| A | 9.5 m/s² | 11.2 m/s² | 1.21 m | 79 cm | 400 ms |
| B | 14.2 m/s² | 17.2 m/s² | 1.54 m | 50 cm | 250 ms |

These measure the controller. The athlete can appear to plant or turn at a different time. Watch for that mismatch, especially on a retreat where a lateral step can turn the player sideways.

</details>

## Movement comparison · 18 December 2026

[Watch the three versions together](../README.md#compare-movement-in-unreal-on-mac). At 4.87 s, compare how the standing shoe meets the court. At 9.73 s, look at the supporting knee as the other heel comes up. Use full speed to judge the turn before slowing it down.

The rendered check sampled 160 times across P07. The largest horizontal hip difference from the procedural recording was 0.005 cm. The deepest estimated sole penetration fell from 6.114 cm in B to 0.034 cm in C, measured at two points on each shoe. This doesn't measure sliding or prove C looks better.

**James’s review.** All three looked very similar. C might have been slightly better, but the difference was hard to distinguish and could have been expectation. Proceed with C as a starting point for interactive movement. Keep A and B available. Judge the next change on control, weight and athleticism in a real reversal. Include the [racket pass](roadmap.md#1-does-movement-feel-right) before approving locomotion.

## Baseline rally v2

**14 December 2026** · Git tag `baseline-rally-v2` · Playtested gameplay `1d14c36`. The checkpoint adds logging, report fixes and these notes without changing the rally. The earlier `baseline-rally-v1` preserves the version before contact timing. See the [physics decisions](physics.md#design-decisions) and [100 recorded results](../unreal-prototype/Scripts/check_baseline.txt).

### Issues and fixes

| What we saw | Decision | How to catch a regression |
| --- | --- | --- |
| Stretched taps against pace often died just over the net. | Plan the swing before applying delivery losses. Use incoming speed relative to the swing available from this stance. Let off-centre contact recoil and twist the racket. | [Assist checks](../unreal-prototype/Source/Baseline/AssistCheck.cpp) put 526 of 720 stretched attempts deep through the middle. No in-bounds return landed within 3.5 m of the net. Check the short angle and cramped long miss too. |
| Too many slow loops and big drives, too few ordinary rallies. | Narrow the flat and topspin swing speed range. Let the CPU aim more centrally under pressure. Keep high, deep returns playable. | On Balanced movement the [scripted player](../unreal-prototype/Source/Baseline/StressCheck.cpp) averaged 11.8 shots per point against Club and 13.4 against Competitive over 60 points each. Also play a short angle followed by a flat drive. |
| A backhand stayed selected even with 50% forehand preference. | Reduce the penalty for switching and compare the reachable stances again at load. Keep the wing fixed while aiming. | Run around a body ball. A wide backhand must remain playable even with 100% preference. |
| A well-positioned player could miss by releasing just past the planned tick. | Keep the original timing error and test contact against the moving ball on the next tick. Continue an approach when lateral momentum also carries the player towards the setup. | Test an in-reach late hit, a ball past the player and a held button in Simulation. The last two should miss. |
| Moving and aiming share a stick. Loading early can leave the player short. | Keep the current handoff at the player's request. The approach continues while the stick aims. | Compare starting from rest with loading on the run. Check the setup ring, travel and remaining gap before changing reach. |

**Watch in future sessions.** Slow balls sometimes felt late in the first v2 playtest. In points 18–28 against Club with Simulation assists and Balanced movement, 9 of 12 contacts below 35 km/h and 7 of 12 faster contacts came after green. Three other attempts ended with the button held too long. The release cue stayed within 1 ms of its time at load. Keep the timing window unchanged. The speed split describes this small sample only.

The report now distinguishes a late strike scheduled on the next tick from a moving timing cue. Four such strikes had been flagged as clock errors. The original release errors remain visible. The first 297 seconds of the session passed all 85 release checks.

### Keep the record useful

1. Mark the moment with **M** or D-pad down. Save the build, point, hit, settings and what felt wrong. Use **R** to repeat the feed and **T** to compare identical inputs while the point is still available.
2. Add a dated entry above the [earlier sessions](#unreal-rally-history). Record the observation, evidence, decision, test and any remaining doubt. A decision to leave the game alone is useful too. Keep raw sessions local.
3. Reproduce the problem and a nearby shot that should still work. Run the [checks](#test-a-change) and review changes before accepting new numbers. From `unreal-prototype`, use `git diff baseline-rally-v2 -- Scripts/check_baseline.txt` to compare later accepted results with this checkpoint. Keep earlier tags in place.

## Test a change

Run `check`, `practicecheck`, `recorded drills` and `recorded check` from `unreal-prototype` after changing the ball, the hit or movement. These run without a window. Use `recorded film` to watch the same 33 seconds in `Saved/Recorded/Recorded.mp4`.

| Command | What fails it |
| --- | --- |
| `./launch.command check` | Energy gained in flight or at a bounce, spin acting the wrong way, a release scored at the wrong time, loss of shot variety or control, or movement outside its [figures](physics.md#movement) |
| `./launch.command practicecheck` | Replaying inputs changes the flight, changing timing help has no effect, or leaving practice changes the live point. Add `screens` to capture the menu and both reviews. |
| `./launch.command recorded drills` | An upward slice, a lost weight shift, sliding forefeet during the wait, a different backhand preparation before the final contact adjustment, or a grip or contact mismatch on the [20 fixed feeds](../unreal-prototype/Source/Baseline/Drills.cpp) |
| `./launch.command recorded check` | Missing hits from either side, a wrong support grip, a misplaced far racket or a simulated face or string centre that disagrees with the recorded pose |

`check` also prints any number that differs from [check_baseline.txt](../unreal-prototype/Scripts/check_baseline.txt). A difference doesn't fail the run. Read it to see what a tuning change did elsewhere, then run `check accept` and commit the file with the change. Green describes timing. The stress checks allow errors on timed shots and check that risky drives can miss.

The last four drills cover a body ball, a lob, a short ball and a ball left to hit the fence. Watch them with `./launch.command recorded drills film`. Append new drills to the end of the list.

### Repeatable returns

Try **R** for a new attempt, then **T** twice to check the same inputs. Turn down centring or release correction for just that stroke. Compare the new return with the previous one. Use **F** for quarter speed, **P** to tune and **Backspace** to return. Try both wings and a late stretch. On Simulation hold through contact once to check the missed release.

Each practice restart restores the incoming ball, players, animation and random stream. The live clock and score resume when you leave. Practice rows have `mode=practice` and can revisit an earlier simulation time. `timingMs` is raw release error, `residualMs` is the error after help and `offsetCm` measures displacement on the string bed. A held swing has `intent=held` and no manual timing sample.

### Contact timing

Try the same incoming lob from three depths. Step forward, settle near the peak, then retreat early on the next one. Aim across court after loading and check that steering the shot leaves the contact in place. Release in green on all three.

`check` compares both wings on identical feeds and replays an early retreat into a flat return. `recorded drills` checks that drives and slices still meet the ball at each height. In the logs `fromApexMs` measures when contact happens relative to the top of the bounce, while `timingMs` measures the release relative to the chosen contact. Either can be positive or negative independently. `greenMs` is the allowed release error on either side of the cue.

### Quick returns

In Simulation, tap topspin against a fast ball with the stick centred. Repeat the feed with a wide aim, first on time, then a little early. Compare the landing positions. Move closer to the ball on the next attempt to see how crowding changes the flight. Against a slower ball, try the same short swing on time and early. Check the net clearance on both attempts.

To test the late window, load early and wait until the ball reaches you. Release while it is passing, then try again holding until it is behind you. The first can still hit with a late penalty. The second should miss. To test forehand preference, run around a ball near the body and compare 0% and 50%. On a wide backhand, even 100% should respect reach.

The `check` command samples 720 stretched flat and topspin contacts across both wings, varying speed, height, release error, spacing and preparation. It counts landings past the service line within 2.1 m of the centre separately from landings within 3.5 m of the net. Those distances are test measurements only.

Shot records include `incomingKmh` for the speed at contact and `blockWeight` for the amount of compact blocking in the swing, from zero to one. Compare those with preparation, release error and the next bounce.

### Read a playtest

Every rally writes a log to `unreal-prototype/Saved/Playtests/`. `rally-` files are yours and `auto-` files come from scripts. Press D-pad down or M during play to mark a moment. A mark can refer to the previous point.

New feed records include the initial random seed and, when launched from a Git checkout, the revision. A `-dirty` suffix means tracked Unreal project files had local edits. Check the assist preset, movement, court and CPU level at the event because they can change mid-session. A seed repeats the starting random sequence. The local event log does not store every input tick for later playback.

Run `python3 Scripts/playtest.py` for the latest rally, with `--point 3` for one point or `--practice` for practice only. Run `python3 -B Scripts/rally_timing.py --details` for release timing, spacing and misses. Coordinates are world centimetres, velocities are cm/s and spin is rad/s. Positive `timingMs` means late. `carryCm` tracks motion from the run and `assistCm` counts adjustments from a standing load. Check `quality`, `feedback` and `gapCm` alongside the shot and the subsequent bounce, net or fence event.

## Unreal rally history

These notes describe the builds they name. Commands and flags in them may no longer exist.

### Active recovery at `0ec5d2f`

James liked the move from the last running step into a small weight shift. In the 14 December session at 16:46, nine points produced 15 human hits and 10 CPU hits. The longest rally reached nine shots. The game attributed six endings to release timing and three to positioning. This session preceded the switch to recorded animation for the CPU.

For the next [gameplay playtest](roadmap.md#3-is-playing-tennis-satisfying), mark a miss that felt hittable. Check the release time, ball height and setup gap together. If the game scored a hit but the strings missed visually, save the point and timestamp for animation review.

### Ball and hit feedback after `58ec610`

James likes the movement and strokes. The rally still feels off because of the ball and the hit. The [roadmap](roadmap.md#3-is-playing-tennis-satisfying) has the plan.

- **Too late before the ball arrives.** In the last four sessions, 12 releases were scored late. In four the ball hadn't reached the hitting point. In four it was still climbing at 3–4 m/s.
- **Too safe.** Of 194 logged shots, one went out and none hit the net. All 134 released in the green landed in.
- **One shot dominates.** James hit 168 topspin, 14 slice, 11 flat and 1 loop. Cycling shots with B hides the others.
- **Body balls pass through the player**, and holding A stops them moving to the ball.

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

### What to preserve in play

James preferred `90acc05` on Club. He won four of seven points in a 38-shot session. Keep manual recovery, carry through preparation, the 56 cm final adjustment, held-stick aiming and the reward for a well-timed crosscourt shot. Those changes went in together, so the score doesn't isolate their effects.

The only mark came half a second into point 3. Point 2 had just ended on a release logged 162 ms early, just outside the 160 ms cutoff. We don't know whether that was what felt wrong. Watch for a repeat before changing the timing window.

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
