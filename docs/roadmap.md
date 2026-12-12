# Roadmap

Keep [the web prototype](../web-prototype/) playable while we compare engines. The choice depends on whether we can produce convincing tennis and still iterate quickly with AI assistance.

## Next: one convincing forehand

1. Finish the [net playtest](playtesting.md). Pin the reference build and select representative shots before translating any physics.
2. Try Unreal in `unreal-prototype/`. First compile, package, launch, edit, test and capture a frame on the development Mac. Confirm the actual agent can operate the editor, not just that an integration exists.
3. Build one court, one controllable player and one forehand. Start with original assets and test the [animation workflow](animation.md). Compare the same contacts in the browser.
4. Check visual quality, responsiveness, sustained frame rate and how often James had to open the editor. The [research](engine-research.md#proof-of-concept) proposes thresholds. None are measured results.

## Decide before porting

If Unreal's workflow or performance gets in the way, try the same experiment in `unity-prototype/`. Keep Godot available if the priorities change. If the stroke itself is poor, fix the source motion before blaming the engine. Don't start three ports in parallel.

Choose an engine only after James prefers the playable result. Then bring over movement, shot selection, CPU tactics, net play and local telemetry. Serving, returns, full scoring, player styles and surfaces follow once the core rally survives the move.

Keep generated caches and builds out of Git. Decide how to store large binary sources before committing them. Each prototype should document its toolchain and run independently.
