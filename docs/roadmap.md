# Roadmap

Keep [the web prototype](../web-prototype/) playable while we compare engines. The choice depends on whether we can produce convincing tennis and still iterate quickly with AI assistance.

## Next: make the baseline rally fun

The [playable Unreal rally](../README.md#rally-against-the-cpu-on-mac) has four direct shot buttons, early preparation on the run, three movement settings and an opponent that changes pace and spin. Use the [shot preparation tests](shot-preparation.md#playtest-with-the-hud-off) to check how much the player can read without the guides.

1. Compare a tapped crosscourt topspin with a held drive and a flat follow-up. Measure which misses come from a jammed swing, a late release or aiming too close to the line.
2. Check the size of the ball against both rackets, especially on fast returns, and the height of the shadow on lobs.
3. Compare the separate slice recordings against labelled slices when available. Add more forehand cuts at different heights.
4. Test changes to timing, footwork and CPU recovery against the same feeds on Balanced movement.

Serves, net play and full matches come after the rally is fun.

## Later

The order below is a proposal. The test of tactical variety is whether a player can pull the CPU wide with a controlled topspin angle, then hit a flat winner down the line. Trying to hammer the first ball should be a different bet.

1. **Show the difference without the HUD.** From behind, look for a deeper leg load, a grounded push through contact and a convincing landing. A balanced full drive can lift the player briefly. A rushed return should stay compact. Check knee and calf twitches, traction and foot slip on reversals. Keep the active recovery. Revisit an opponent-timed split with footage of a real return.
2. **Play a complete singles match.** Bring over approaches, volleys and overheads from the web reference. Add first and second serves, faults, returns, sets and tiebreaks. Test passing shots and defensive lobs against the CPU.
3. **Improve presentation.** Revisit court materials, lighting, the ball and sound. Measure sustained frame time and memory on Mac and a physical iPhone before choosing mobile settings.

## Decide before adding more realism

See the [known limits](physics.md#known-limits) of the ball and the hit too.

1. **Keep checking Competitive.** At [baseline rally v2](playtesting.md#baseline-rally-v2) the scripted player won 24 of 60 points on Balanced movement, with one out-of-reach miss in 426 shots. Compare the same movement and assist settings before changing CPU placement.
2. **Test a packaged build.** The recorded rally no longer loads the editor-only mannequin. Verify the skin and motion pack on a clean machine before distribution.

## Decide before porting

If Unreal's workflow or performance gets in the way, try the same experiment in `unity-prototype/`. Keep Godot available if the priorities change. If the stroke itself is poor, fix the source motion before blaming the engine. Don't start three ports in parallel.

The final engine choice is still open. Unreal already has scored games, CPU tactics and local telemetry. Sets, complete matches, player styles and surface calibration remain open.

Keep generated caches and builds out of Git. Decide how to store large binary sources before committing them. Each prototype should document its toolchain and run independently.
