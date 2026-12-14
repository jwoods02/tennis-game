# Roadmap

Keep [the web prototype](../web-prototype/) playable while we compare engines. The choice depends on whether we can produce convincing tennis and still iterate quickly with AI assistance.

## Next: make the baseline rally fun

Follow the [animation plan](animation-plan.md) for the sequence of experiments and who does each part. The [Animation North Star](animation-north-star.md) has the design behind it. Compare each one with [continuous playback](court-capture.md#continuous-playback) and the existing [playable rally](../README.md#rally-against-the-cpu-on-mac). Use the [shot preparation tests](shot-preparation.md#playtest-with-the-hud-off) to judge whether the new movement supports these gameplay goals.

1. **Choose the shot directly.** A flat, B topspin, X slice, Y lob. Move start and guides elsewhere.
2. **Rework the hit.** Contact happens where the ball is when the swing arrives, so the player can take it early or let it drop. Poor timing gives a poor shot, not an air swing. Holding a shot button keeps moving the player to the right spacing, including round a ball at the body. Let them back up to the fence.
3. **Make the ball a real object.** Draw it in the scene, turn it with its spin, cast a shadow, hit the net and fence, and keep it moving after the point. Offer a stronger shadow as an option.
4. **Give each shot its own shape and risk.** Heavier topspin that kicks, flat that stays low, slice that skids. Errors come from timing, spacing and power.
5. **Make power and timing readable.** Show the load in the legs. A timed, balanced forehand should look and feel far better than a stretched one.
6. **Vary the CPU.** It hits flat for most shots, which hides the differences between strokes.

Serves, net play and full matches come after the rally is fun.

## Later

The order below is a proposal. The test of tactical variety is whether a player can pull the CPU wide with a controlled topspin angle, then hit a flat winner down the line. Trying to hammer the first ball should be a different bet.

1. **Show the difference without the HUD.** From behind, look for a deeper leg load, a grounded push through contact and a convincing landing. A balanced full drive can lift the player briefly. A rushed return should stay compact. Check knee and calf twitches, traction and foot slip on reversals. Try a split step at opponent contact and subtle weight shifts while waiting.
2. **Play a complete singles match.** Bring over approaches, volleys and overheads from the web reference. Add first and second serves, faults, returns, sets and tiebreaks. Test passing shots and defensive lobs against the CPU.
3. **Improve presentation.** Revisit court materials, lighting, the ball and sound. Measure sustained frame time and memory on Mac and a physical iPhone before choosing mobile settings.

## Decide before adding more realism

See the [known limits](physics.md#known-limits) of the ball and the hit too.

1. **Competitive may still be out of reach.** The scripted stand-in won 18 of 60 points and couldn't reach 30 of 630 balls. Check the CPU's width and pace before blaming movement.
2. **A packaged app can't start.** The mannequin loads from an editor-only engine plugin. Ship our own skeleton data before packaging.

## Decide before porting

If Unreal's workflow or performance gets in the way, try the same experiment in `unity-prototype/`. Keep Godot available if the priorities change. If the stroke itself is poor, fix the source motion before blaming the engine. Don't start three ports in parallel.

The final engine choice is still open. Unreal already has scored games, CPU tactics and local telemetry. Sets, complete matches, player styles and surface calibration remain open.

Keep generated caches and builds out of Git. Decide how to store large binary sources before committing them. Each prototype should document its toolchain and run independently.
