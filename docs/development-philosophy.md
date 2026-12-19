# Development philosophy

Build the [tennis game we want to play](vision.md). Spend our time on how a player reads the ball, moves into position, commits to a shot and recovers. Let Unreal handle as much of the underlying machinery as it can.

## How we choose what to build

1. **Start with the tennis problem.** Name the difference James should be able to see or feel on court. Pick one repeatable situation that will expose it.
2. **Try Unreal first.** Check the installed engine, Epic's samples and the tools we already have. Prefer configuring an existing system. Consider a maintained third-party tool if it fills a real gap.
3. **Keep custom code small.** Write the tennis-specific part or the connection between tools. If we replace an engine feature, record the limitation we observed and the test that justifies the extra maintenance.
4. **Prove it in the game.** Try one candidate with the actual controls, ball, camera and animation transitions. Keep the existing baseline easy to replay. Measurements catch integration errors. James decides how it feels and when a [gate](rebuild.md#gates) passes.
5. **Scale after the result earns it.** Automate a repeated task once we know which part of the workflow costs time. A successful import alone doesn't justify converting a whole library.

## Where the work belongs

| Area | Use from Unreal | Our tennis decisions |
| --- | --- | --- |
| Character | Epic skeleton, Character Movement, Animation Blueprints, Motion Matching, montages and Motion Warping | Which steps fit the approaching ball, when to plant, how to time a stroke and when to recover |
| Animation | Native Animation Sequences, Control Rig, Sequencer and Pose Search | Select and adapt captures, mark contact, check grip and feet, group approved movement by tennis situation |
| Physics | Engine collision, physical materials and Chaos where they fit | Spin, bounce, shot intent and forecasting a contact point in time to move |
| Presentation | Renderer, cameras, lighting, tools and asset formats | Court readability, ball visibility and the cues that tell a player when to swing |

The current [ball simulation](../unreal-game/Source/Rally/Ball.cpp) also predicts future flight for stroke selection. Compare Chaos and the existing model under identical feeds before changing ownership. Check bounce position, speed, spin and prediction against actual flight, including after the bounce. Keep one authority for the live ball and its forecast.

## Stroke Studio

Start with a thin interface over Unreal. Keep one authoritative pose, timeline and rig. An edit should survive reopening the Unreal sequence and baking a native clip. The game should run independently of the authoring UI.

The first decision is whether a [real captured forehand works in play](rebuild.md#forehand-playtest). Watch the transition into the shot, contact, follow-through and return to control. Distinguish missing source motion from poor timing or blending before building another editor feature.

### What a custom interface can control

- **Today.** The [Studio panel](../unreal-game/Source/StrokeStudio/StrokeStudio.cpp) calls [Unreal Python](../unreal-game/Scripts/stroke_studio.py) for playback, contact, camera presets and baking. Sequencer stores the editable performance. Control Rig poses the mannequin. Baking saves those poses as a numbered Unreal Animation Sequence on the same skeleton the game uses. Motion Matching selects locomotion. A timed montage plays the strike.
- **Next, if the editor gets in the way.** Try an immersive [Unreal viewport](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Editor/LevelEditor/SLevelViewport) with our controls overlaid in Slate, Unreal's UI toolkit. Keep native rig handles and the timeline available on demand. [Control Rig's editor library](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Plugins/ControlRigEditor/UControlRigSequencerEditorLibrar-) can key controls and export the animation. A tennis-specific control can operate directly on that same sequence.
- **If a browser helps one task.** Expose just that operation through [Remote Control](https://dev.epicgames.com/documentation/en-us/unreal-engine/remote-control-for-unreal-engine) on localhost. Try Epic's web interface before writing our own. If the browser needs the live view, [Pixel Streaming in Editor](https://dev.epicgames.com/documentation/en-us/unreal-engine/pixel-streaming-in-editor) can stream the viewport. Editor streaming is experimental. We checked API and plugin availability on this Mac. We haven't tested browser editing or streaming.

Test any new interface with one small edit. Change a key, undo, redo, save, reopen and bake. Play the new take on the same feed. Keep the change if that cycle gets easier and the intended edit survives into the game. Move more controls out of the editor only as we need them.
