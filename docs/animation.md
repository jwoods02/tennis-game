# Animation and original assets

The player needs to see a stroke coming. A short block and a full wind-up should look different before the opponent hits. Foot plants, racket contact and the sound of impact should agree with the simulation.

## Current reference

[view.ts](../web-prototype/view.ts) poses two procedural players with fixed-length limbs, stance changes and separate racket paths for groundstrokes, volleys and overheads. The game determines contact. The pose tries to meet it. Sliding feet, changes of direction and awkward reaches are still visible.

## First production-quality experiment

1. Create one original athletic character, a racket and a sunlit hard court. Try engine-native character tools and AI-assisted asset generation first. Use Blender scripts for scale, mesh cleanup, grip alignment and repeatable export where needed.
2. Generate a forehand or capture one from footage we have permission to use. Mark the plant, contact and recovery frames. Keep the source, generation settings, tool version and usage rights with the asset.
3. Fit the stroke to low, waist-high and shoulder-high returns. Choose the nearest pose, align the contact frame to the simulated hit, then make small wrist and arm corrections. Don't move the ball to rescue the clip.
4. Review from the gameplay camera and in slow motion. Check foot slide, impossible joint motion, string-to-ball distance and whether James can read the preparation.

Buy motion only if a specific gap remains and the licence allows the intended workflow. We haven't verified how Player Motion made its clips. Don't treat a catalogue listing as proof that a method works for us.

See [engine research](engine-research.md) for capture tools, asset references and proposed measurements.
