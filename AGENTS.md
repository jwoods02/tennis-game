# Working on Baseline

Read the [development philosophy](docs/development-philosophy.md) before choosing a tool, changing an engine system or starting a new feature. Use Unreal's existing systems first. Spend custom engineering time on tennis motion, decisions and feel.

- The active game lives in [unreal-game](unreal-game/). Check the [rebuild gates and playtest commands](docs/rebuild.md) before changing gameplay. The earlier prototypes are references.
- For animation feedback, check the saved motion, isolated preview and gameplay at the reported frames before editing a take. Try a second clip to isolate shared faults. Fix the earliest failing stage and verify the result across clips.
- Give James a playable comparison before expanding a pipeline or promoting a candidate. Report what ran, what the measurements establish and what still needs his judgement.
- Keep Epic content, raw captures, Studio working assets and review films local. See [capture provenance](docs/optical-capture.md).
