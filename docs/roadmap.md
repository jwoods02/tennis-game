# A playable tennis point

18 December 2026

**Superseded on 19 December by [the rebuild plan](rebuild.md).** The approach below kept the custom skeleton and capture data. Read it as a record of what we tried.

Our next milestone is a complete point that feels like playing tennis. Judge movement, stroke preparation and recovery together at game speed. The empty court is a warm-up. Keep [Play Rally](../README.md#rally-against-the-cpu-on-mac) and [baseline rally v2](playtesting.md#baseline-rally-v2) as a playable comparison. In the [Tennis Athlete Engine](tennis-athlete.md), keep scoring stable and use the CPU to test the choices made on each side of the net. The web prototype remains a reference for net play.

Preserve [PR #8](https://github.com/jwoods02/tennis-game/pull/8) at `e6f84b4` as the Movement Lab baseline. James found this much better than the earlier experiments, and similar to the original rally. Keep [PR #9](https://github.com/jwoods02/tennis-game/pull/9) on `codex/tennis-motion-matching` stacked above it. The [athlete draft](https://github.com/jwoods02/tennis-game/pull/11) builds directly on #9 in `codex/tennis-athlete-engine`. Keep small iterations as commits in the same layer. Leave a weaker experiment behind and branch from the last preferred version. James decides what gets marked ready and merged.

Every layer must support complete points with both athletes, rackets, ball, shots and controls. A large change in the timing or silhouette is welcome. Judge the result against the filmed examples and the feeling of playing. Preserve scoring, physical contact and input semantics while testing animation. Matching the previous skeleton or clip choices carries no value on its own.

## 1. Does movement feel right?

**Play the whole point.** Start [Tennis Athlete Engine](../README.md#tennis-athlete-engine-on-mac). Read the opponent, split, chase, prepare the racket, strike, brake and recover under live input. The next ball should find the athlete in a posture they earned. A wrong-footed return, a routine adjustment and a desperate reach need visibly different movement. Use the [four filmed examples](footwork-reference.md) to judge the footwork. The reference notes on [timing and movement](topspin/FINDINGS.md) suggest watching how early a player can leave one stroke to prepare for the next.

**What we retired.** The [three playback panels](../README.md#compare-movement-in-unreal-on-mac) looked almost identical. Both movement settings slid. A procedural planner then kept one foot down through every sprint. James saw a crab walk, loose limbs and a spinning racket. Keep these findings in the [playtest log](playtesting.md#interactive-movement--18-december-2026). A stable shoe is one check within a point.

**Baseline.** The [lab](court-capture.md#interactive-movement) uses whole-body tennis captures, including end-of-drill sprints. A hard lateral reversal has a shared braking clock for the controller, captured turn and outside foot. Recovery can flow into a recorded split around the opponent’s hit. Both players use the rally’s selection and contact logic. The near player runs through an Unreal skeletal mesh and animation instance. The racket stays in hand from warm-up onwards.

**Native animation experiment.** Both players run the same [tennis Animation Blueprint](tennis-graph.md). Follow the [Game Animation Sample](https://dev.epicgames.com/documentation/unreal-engine/game-animation-sample-project-in-unreal-engine) pattern of predicted trajectory, recent pose history, context filtering and [Motion Matching](https://dev.epicgames.com/documentation/en-us/unreal-engine/motion-matching-in-unreal-engine). Keep timing constraints on plants, splits and strokes tied to events on court. Use the live graph to see where its decisions diverge from the footage.

**Athlete playtest.** Compare the same ball with a tap and a drive. The athlete chooses a contact window, a recorded stroke, supporting steps and a landing together. Repeat a wide return after recovering in opposite directions. Watch the turn, the distance carried beyond impact and the first step back. The current [coverage](tennis-athlete.md#motion-coverage) relies on combining runs and groundstrokes for many of these replies. True running backhands and more slices are priorities for the next capture session.

**Review before handoff.** Watch at full speed from the gameplay camera, then check marked moments close up. Check for drifting shoes, identical step spacing, a forced turn away from the net, late racket preparation, hand flips or a reset between finish and recovery. Record input, approach speed, foot support and the chosen passage when a transition fails. Use [coverage gaps](animation-review.md#what-the-recordings-lack) to decide which motions need capture or authoring. James judges whether the entire player reads as an athlete and feels good under control.

## 2. Does movement flow into a satisfying shot?

Use repeatable feeds inside the playable rally. Give the player generous contact help so timing difficulty doesn't obscure the transition. Choose an approach, stance, stroke and exit that fit the ball, supporting foot and momentum. A routine forehand can recover during the finish. A running reach may need another stride outwards. Test a ball behind the recovering player as well as one into open court.

Use Control Rig and Sequencer to refine poses. Add tennis controls for planted feet, racket path, contact and synchronised comparisons where the native tools fall short. Try limited IK corrections. Check both the hand on the handle and the strings at contact. Keep the [existing simulation checks](playtesting.md#test-a-change). Test new captured, authored or generated clips through the same import and review process.

Review backhands, compact blocks, full drives, slices and lobs alongside forehands. With guides off, James should be able to read an early power load, recognise a defensive stroke and feel the difference on recovery. Include a rushed return and an intentional miss.

## 3. Is playing tennis satisfying?

Use a ball machine to vary incoming height, pace, spin and angle. Test reach, timing, aim, shot commitment and assists independently. Compare accessible and demanding controls on the same feeds. A beginner should sustain a rally and a skilled player should earn options from anticipation, spacing and release. Tune camera, sound, vibration and ball feedback against clean hits and mishits.

Revisit short angles, CPU recovery, ball visibility and [tactical variety](vision.md). Then add approaches, volleys, overheads, serves, returns, sets and tiebreaks. Check a packaged build and sustained frame time before distribution.

## How we decide together

1. James plays or watches at normal speed first, marks a moment and describes what he felt. Keep the controls and diagnostics out of the way. Include examples worth preserving.
2. Codex reproduces it and checks the capture, inputs, selected clips and transitions. Use Unreal's Rewind Debugger for pose choices. Extend [practice replay](playtesting.md#repeatable-returns) to save inputs, state, build and settings across launches for interactive trials.
3. Check the change at game speed before asking James to play. Reject sliding or abrupt turns internally. Compare each candidate with the last preferred playable build. Reserve A/B playtests for visibly different choices with a clear trade-off. Keep small parameter sweeps internal.
4. James judges athleticism, control and satisfaction. Codex records the preference, trade-offs and a repeatable test in the [playtest log](playtesting.md). Revisit disagreements between the metrics and the feel in person at game speed.

Keep raw captures and generated caches local. Preserve source credits and modification notes. Only promote a change to the rally after comparison.
