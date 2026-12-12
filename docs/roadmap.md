# Roadmap

Keep [the web prototype](../web-prototype/) playable while we compare engines. The choice depends on whether we can produce convincing tennis and still iterate quickly with AI assistance.

## Playable checkpoint

James preferred the [1080p Mac rally](playtesting.md#unreal-rally-checkpoint) at `eace237`. Use it as the reference for movement, preparation and weight transfer. Both players use the [native animation pipeline](animation.md#unreal-rally). Keep the ball machine and web prototype playable. The older packaged app does not reproduce this rally.

## Feedback to revisit, one playtest at a time

The order below is a proposal. The test of tactical variety is whether a player can pull the CPU wide with a controlled topspin angle, then hit a flat winner down the line. Trying to hammer the first ball should be a different bet.

1. **Make room for a centre feed.** Prepare early without touching the stick. With time to spare, the player should take small steps to create space for a forehand. Reward ideal spacing with shot quality. Compare an early load, a rushed body ball and a wide feed. Keep the neutral ready stance until the player shows intent, and don't bring back automatic chasing or centre recovery.
2. **Choose the shot directly.** Try A for topspin, X for flat, B for slice, Y for lob and LB+B for a drop shot. These are candidate bindings, not the current controls. Decide where start and guides move, and keep keyboard alternatives.
3. **Make power a choice.** Early preparation should leave the option of a controlled shot. Compare angle, pace, precision, timing and recovery off the same feed. A hard drive down the line should demand more precision than a crosscourt rally ball. Decide how the player asks for power separately from getting ready.
4. **Show the difference without the HUD.** From behind, look for a deeper leg load, a grounded push through contact and a convincing landing. A balanced full drive can lift the player briefly. A rushed return should stay compact. Check knee and calf twitches, traction and foot slip on reversals. Try a split step at opponent contact and subtle weight shifts while waiting.
5. **Fit one original human athlete.** Compare the mannequin and athlete on a low backhand and running forehand before making another player. Check grip, clothing, proportions, asset rights and packaging.
6. **Play a complete singles match.** Bring over approaches, volleys and overheads from the web reference. Add first and second serves, faults, returns, sets and tiebreaks. Test passing shots and defensive lobs against the CPU.
7. **Improve presentation.** Revisit court materials, lighting, the ball and sound. Measure sustained frame time and memory on Mac and a physical iPhone before choosing mobile settings.

## Decide before adding more realism

The [movement review](playtesting.md#movement-review-after-98f9afc) exposed the following limits. The scripted results describe those test cases, not every player or shot.

1. **A mistimed swing misses the ball.** A release more than 160 ms out is an air swing for both players. In 291 scripted Club points the CPU lost 113: 106 air swings and 7 balls it didn't reach. None went long or into the net. Turn large timing errors into poor shots before tuning difficulty.
2. **The tested shots were too safe.** From a set position, all 1,296 returns released inside the green window landed in across the sampled aims, charges and strokes. No shot went out in the scripted Club points either.
3. **Competitive is out of reach.** The scripted player lost 152 of 180 points to balls it could not reach. Check the CPU's width and pace against the 1.18 s a shot allows before blaming movement.
4. **The ball is drawn on the HUD.** Read from the code, not tested: it can't be hidden by a player or the net, casts no real shadow and can't blur. Draw it in the scene before judging contact on a human athlete.
5. **The [native animation instance](animation.md#unreal-rally) still targets the mannequin.** Verify retargeting and corrective bones on one athlete before building a library of clips.
6. **The packaged app falls back to the procedural player.** The mannequin loads from an editor-only engine plugin and the motion tracks from `Saved/`. Neither ships.

## Decide before porting

If Unreal's workflow or performance gets in the way, try the same experiment in `unity-prototype/`. Keep Godot available if the priorities change. If the stroke itself is poor, fix the source motion before blaming the engine. Don't start three ports in parallel.

The final engine choice is still open. Unreal already has scored games, CPU tactics and local telemetry. Sets, complete matches, player styles and surface calibration remain open.

Keep generated caches and builds out of Git. Decide how to store large binary sources before committing them. Each prototype should document its toolchain and run independently.
