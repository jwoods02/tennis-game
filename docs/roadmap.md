# Roadmap

Keep [the web prototype](../web-prototype/) playable while we compare engines. The choice depends on whether we can produce convincing tennis and still iterate quickly with AI assistance.

## Now: judge the native groundstroke drill

Unreal 5.9 builds and runs on the development Mac. The California court has one procedural player and a configurable ball machine. The [native simulation](physics.md#unreal-groundstroke-drill) intentionally differs from the browser reference.

1. Playtest short adjustments, wide runs, late plants and recovery on both wings. Check whether loading during a run still leaves enough control to aim.
2. Compare returns against flat, topspin and slice feeds. Tune one condition at a time. Keep the existing timing window as the reference.
3. Test a rigged athlete against recorded movement before investing in more animation. Keep gameplay responsible for position and contact.
4. Measure sustained frame time and memory on Mac and a physical iPhone before choosing mobile rendering settings. The current build targets Mac, not iOS.

## Decide before porting

If Unreal's workflow or performance gets in the way, try the same experiment in `unity-prototype/`. Keep Godot available if the priorities change. If the stroke itself is poor, fix the source motion before blaming the engine. Don't start three ports in parallel.

Choose an engine only after James prefers the playable result. Then bring over movement, shot selection, CPU tactics, net play and local telemetry. Serving, returns, full scoring, player styles and surfaces follow once the core rally survives the move.

Keep generated caches and builds out of Git. Decide how to store large binary sources before committing them. Each prototype should document its toolchain and run independently.
