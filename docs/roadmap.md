# Roadmap

Keep [the web prototype](../web-prototype/) playable while we compare engines. The choice depends on whether we can produce convincing tennis and still iterate quickly with AI assistance.

## Now: put one human athlete in the rally

The [Unreal 5.9 Mac checkpoint](playtesting.md#unreal-rally-checkpoint) at `7e5e3bd` combines the rally feel James liked at `90acc05` with the revised ball, racket and camera. Keep the 1080p rally playable alongside the ball machine and the web prototype. The editor uses two skeletal mannequins. The packaged app is older and does not include them.

1. Fit one original human athlete to the playable rig before making a second. Check proportions, hand placement and clothing during a low backhand and a running forehand. Keep a mannequin toggle for comparison. Confirm we can package the assets and have rights to ship the motion sources.
2. Bring over approaches, volleys and overheads from the web reference. Test the CPU's passing shots, defensive lobs and recovery alongside the human controls. Add serves and returns once points work from both the baseline and net.
3. Revisit the body turn, foot plants and weight transfer. Compare a balanced power shot with a rushed return at the same contact height. The current player doesn't turn far enough sideways or push out of the plant convincingly. Keep the simulation in charge of contact.
4. Measure sustained frame time and memory on Mac and a physical iPhone before choosing mobile rendering settings.

## Decide before adding more realism

The [movement review](playtesting.md#movement-review-after-98f9afc) fixed the body and foot solver. These findings from the same review are design decisions, so nothing was changed.

1. **A mistimed swing misses the ball.** A release more than 160 ms out is an air swing for both players. In 291 scripted Club points the CPU lost 113: 106 air swings and 7 balls it didn't reach. None went long or into the net. Turn large timing errors into poor shots before tuning difficulty.
2. **A timed shot cannot miss.** From a set position, all 1,296 returns released inside the green window landed in, at any aim, charge or stroke. No shot went out in the scripted Club points either. Aiming at the line carries no risk, so placement is not yet a decision.
3. **Competitive is out of reach.** The scripted player lost 152 of 180 points to balls it could not reach. Check the CPU's width and pace against the 1.18 s a shot allows before blaming movement.
4. **The ball is drawn on the HUD.** Read from the code, not tested: it can't be hidden by a player or the net, casts no real shadow and can't blur. Draw it in the scene before judging contact on a human athlete.
5. **The skeleton is posed bone by bone.** Also read from the code: `UPoseableMeshComponent` skips the animation blueprint, so a realistic human's twist and corrective bones would not move. Bone names are looked up by string each frame and a missing bone would crash. Feed the solved pose through an animation node before fitting the first human.
6. **The packaged app falls back to the procedural player.** The mannequin loads from an editor-only engine plugin and the motion tracks from `Saved/`. Neither ships.

## Decide before porting

If Unreal's workflow or performance gets in the way, try the same experiment in `unity-prototype/`. Keep Godot available if the priorities change. If the stroke itself is poor, fix the source motion before blaming the engine. Don't start three ports in parallel.

The final engine choice is still open. Unreal already has scored games, CPU tactics and local telemetry. Sets, complete matches, player styles and surface calibration remain open.

Keep generated caches and builds out of Git. Decide how to store large binary sources before committing them. Each prototype should document its toolchain and run independently.
