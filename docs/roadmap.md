# Movement first

18 December 2026

Our next milestone is an athlete James enjoys controlling on an empty court. Keep [Play Rally](../README.md#rally-against-the-cpu-on-mac) and [baseline rally v2](playtesting.md#baseline-rally-v2) as a playable comparison. Pause work on scoring, CPU difficulty and shot balance. The web prototype remains a reference for net play.

Keep the animation migration together in [draft PR #8](https://github.com/jwoods02/tennis-game/pull/8). Push each tested milestone as a commit on `codex/native-movement-comparison`. James decides when the migration is ready for review and merge.

## 1. Does movement feel right?

**[First experiment](../README.md#compare-movement-in-unreal-on-mac).** Compare one uninterrupted [court recording](court-capture.md#continuous-playback) on the existing procedural athlete, a native Unreal skeletal athlete and the same skeletal athlete with foot and body corrections. Keep the model, court, camera and clock matched. Watch at full speed first. Compare weight transfer, shoe contact, knee stability and the rhythm of the turn. Review a short adjustment and a full reversal in slow motion. Ignore the loop cut. Start without a racket because P07 has no measured racket track. Fitting a handle changes the hands, elbows and sometimes the shoulders.

If all three look wrong at the same instant, inspect the source markers and shared reconstruction first. If only the native version breaks, check the bind pose, joint axes and bone lengths. If the corrected version feels sticky, reduce or remove that correction. Keep an uncorrected reference. This test isolates playback. It cannot tell us how responsive control feels.

**Judge the next pass against real tennis.** Matching the original hip path is a conversion check for this first experiment only. All three panels share a pose reconstruction and can share the same unnatural movement. James can reject all three. Compare the next version with [filmed footwork](footwork-reference.md) from the gameplay angle. Allow the athlete to change posture, stride length, timing, support foot and hip path. Judge whether the body can make the next push and whether the player feels in control. Preserve a reference for comparison without turning it into a target.

**Bring the racket in early.** Take the preferred playback and compare the same movement with and without the racket before approving locomotion. Start with the [optical racket recordings](optical-capture.md) and the existing [grip and recovery work](animation-plan.md#recorded-rally). Label transferred motion as inferred. Preserve the original timing and lower body. Check the support hand in the ready position, the release into a sprint, how the racket trails a hard reversal and when it comes back in front. Watch for a locked wrist, a floating grip or a camera crop hiding the head of the racket. Keep a racket-off view for diagnosis. Leave ball contact, aiming and shot scoring for later.

**Interactive movement.** Use Unreal Animation Sequences, an Animation Blueprint and Pose Search to try motion matching on tennis recordings. Use the [Game Animation Sample](https://dev.epicgames.com/documentation/unreal-engine/game-animation-sample-project-in-unreal-engine) as a reference. Compare how well each candidate preserves support, momentum and the requested route. Measure when the stick changes, when the body responds and when the player actually changes direction. Keep corrections small enough that a missing step is visible. Check [coverage gaps](animation-review.md#what-the-recordings-lack) before expanding the library.

**[Movement Lab](../README.md#movement-lab-on-mac) is the current experiment.** James rejected both interactive presets. The athlete slid across the court and a direction change felt weightless. Keep Play Rally as the minimum quality bar. Test one [new approach](court-capture.md#interactive-movement) that plans where the feet land and keeps a supporting forefoot on court through the turn. Watch a player sprint wide, carry momentum into the outside leg, lower the hips and push out. Compare both directions with the original and [real examples](footwork-reference.md). A technically stable foot can still belong to a stiff or mistimed stride.

Move on when James enjoys free movement with the racket, can reliably place the athlete and likes the weight of both a short reversal and a full sprint. Preserve favourite sequences alongside faults.

## 2. Does movement flow into a satisfying shot?

Start with one forehand against repeatable feeds. Give the player generous contact help so timing difficulty doesn't obscure the transition. Choose an approach, stance, stroke and exit that fit the ball, supporting foot and momentum. A routine forehand can recover during the finish. A running reach may need another stride outwards. Test a ball behind the recovering player as well as one into open court.

Use Control Rig and Sequencer to refine poses. Add tennis controls for planted feet, racket path, contact and synchronised comparisons where the native tools fall short. Try limited IK corrections. Check both the hand on the handle and the strings at contact. Keep the [existing simulation checks](playtesting.md#test-a-change). Test new captured, authored or generated clips through the same import and review process.

Expand to backhands, compact blocks, full drives, slices and lobs once the forehand works. With guides off, James should be able to read an early power load, recognise a defensive stroke and feel the difference on recovery. Include a rushed return and an intentional miss.

## 3. Is playing tennis satisfying?

Bring the preferred movement and shots back into the rally. Use a ball machine to vary incoming height, pace, spin and angle. Test reach, timing, aim, shot commitment and assists independently. Compare accessible and demanding controls on the same feeds. A beginner should sustain a rally and a skilled player should earn options from anticipation, spacing and release. Tune camera, sound, vibration and ball feedback against clean hits and mishits.

Revisit short angles, CPU recovery, ball visibility and [tactical variety](vision.md). Then add approaches, volleys, overheads, serves, returns, sets and tiebreaks. Check a packaged build and sustained frame time before distribution.

## How we decide together

1. James plays or watches at normal speed first, marks a moment and describes what he felt. Keep the controls and diagnostics out of the way. Include examples worth preserving.
2. Codex reproduces it and checks the capture, inputs, selected clips and transitions. Use Unreal's Rewind Debugger for pose choices. Extend [practice replay](playtesting.md#repeatable-returns) to save inputs, state, build and settings across launches for interactive trials.
3. Check the change at game speed before asking James to play. Reject sliding or abrupt turns internally. Use one candidate against the existing rally by default. Reserve A/B playtests for visibly different choices with a clear trade-off. Keep small parameter sweeps internal.
4. James judges athleticism, control and satisfaction. Codex records the preference, trade-offs and a repeatable test in the [playtest log](playtesting.md). Revisit disagreements between the metrics and the feel in person at game speed.

Keep raw captures and generated caches local. Preserve source credits and modification notes. Only promote a change to the rally after comparison.
