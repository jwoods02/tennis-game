# Roadmap

Keep [the web prototype](../web-prototype/) playable while we compare engines. The choice depends on whether we can produce convincing tennis and still iterate quickly with AI assistance.

## Now: keep the rally feel, improve the picture

The Unreal 5.9 Mac rally at `90acc05` is the [gameplay reference](playtesting.md#unreal-rally-checkpoint). Keep it playable alongside the ball machine and the web prototype. The editor uses two skeletal mannequins. The packaged app is older and does not include them.

1. Check moving edges at match distance, especially the racket, arms and far player. Compare actual render size with window size. Keep the same shots and camera while changing graphics.
2. Fit one original human athlete to the playable rig before making a second. Check proportions, hand placement and clothing during a low backhand and a running forehand. Keep a mannequin toggle for comparison. Confirm we can package the assets and have rights to ship the motion sources.
3. Bring over approaches, volleys and overheads from the web reference. Test the CPU's passing shots, defensive lobs and recovery alongside the human controls. Add serves and returns once points work from both the baseline and net.
4. Revisit the body turn, foot plants and weight transfer. Compare a balanced power shot with a rushed return at the same contact height. The current player doesn't turn far enough sideways or push out of the plant convincingly. Keep the simulation in charge of contact.
5. Measure sustained frame time and memory on Mac and a physical iPhone before choosing mobile rendering settings.

## Decide before porting

If Unreal's workflow or performance gets in the way, try the same experiment in `unity-prototype/`. Keep Godot available if the priorities change. If the stroke itself is poor, fix the source motion before blaming the engine. Don't start three ports in parallel.

The final engine choice is still open. Unreal already has scored games, CPU tactics and local telemetry. Sets, complete matches, player styles and surface calibration remain open.

Keep generated caches and builds out of Git. Decide how to store large binary sources before committing them. Each prototype should document its toolchain and run independently.
