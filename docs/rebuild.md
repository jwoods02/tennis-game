# Rebuilding on Epic's character stack

19 December 2026 · [Development philosophy](development-philosophy.md) · [Play the forehand](#forehand-playtest)

Every Unreal version so far rebuilt a human from 21 tracked points on a home-made skeleton, then corrected the result in code. None felt like a person playing tennis. [unreal-game](../unreal-game/) starts again on Epic's skeleton, motion data and animation nodes, and keeps the tennis we already trust.

## What went wrong

- **The motion was never animation.** The [court capture](court-capture.md) has positions for 21 points. It has no joint rotations, limb twist, spine, fingers or racket. Every one of those was inferred at runtime.
- **The simulation led and the animation chased.** The player was a point mass braking at about 20 m/s². Professionals manage about 9. No clip can show weight in a stop that no human can make.
- **The racket had to hit the ball physically.** Contact missed when the strings were 1 mm off plane, so every stroke had its spine, arm and pelvis bent to reach the ball.
- **About eight systems wrote the pose each frame.** Each fix for a measured fault added another and damaged something unmeasured.

## Rules

1. **Every pose on screen comes from approved motion.** A pose is one clip, or Epic's own blend between clips. No code of ours rotates a joint.
2. **The runtime may choose, time and place.** It picks a clip, scales its play rate, and moves or turns the root. Epic's warping, root offset and leg IK nodes are allowed as shipped. Anything else needs James's agreement first.
3. **Animation sets the movement envelope.** Speeds, acceleration and stopping distances come from the clips' root motion. Tune the capsule to the clips, never the reverse.
4. **Gameplay decides the shot and physics decides the flight.** Launch comes from timing, position, aim and the incoming ball. The existing ball model still decides bounce, net and in or out. The mesh's strings decide nothing. Clip choice, play rate and root placement make contact look right.
5. **James approves motion, checks measure plumbing.** He approves each clip once in a viewer. Automated checks cover what a number can judge: the contact frame against the ball's arrival, root error, and that the pose shown is the clip's pose.
6. **Use Epic's tools first.** The old build is context, not a model. Before writing anything, check what Unreal 5.9 already does, and build only what it lacks. From the old build, keep the ball flight and whatever else has earned it.
7. **Epic's content stays out of Git.** This repository is public. Their assets live in ignored folders under `unreal-game/Content`, cloned from a local copy of the sample. Their Blueprints stay as shipped. What we need on top goes in our code and config.

## Gates

James passes each one by playing it. Do not start the next until he has.

1. **Movement only.** Epic's sample character on our court from the match camera, with no ball. Run wide, reverse, stop and make small adjustments. It should feel like a person under the stick. Record its [movement numbers](#movement-numbers) beside the references. **Passed on 19 December.** James: "very generic sample movement, not athletic tennis movement but it works! Actually feels human for the first time."
2. **Racket, ball machine and a rough swing.** Epic's locomotion with a racket in the hand, a ball machine feeding, and a swing that sends the ball back. The swing can be poor. The question is whether running to a ball and hitting it feels like a person with weak animation, or feels buggy and unnatural like the old builds. **Passed on 19 December.** James: "It feels human, no buggy animations, just all the animations are trash, like it's not an athletic tennis player, it's a weird robot humanoid swinging a tennis racket wrong, but it's fully believable physics." The [captured pair](#captured-pair) replaces both swings from this test.
3. **One forehand James approves.** A complete stroke with its turn and recovery, hit from a ball machine. **Open.** James found the first [4F4 drill](#forehand-playtest) passable. He wanted a clearer side-on turn, tennis stance, coil and follow-through. Entering the swing from movement felt rushed. Compare the [first Studio take](#editing-the-turn-and-finish) with the [step and recovery study](forehand-study.md).
4. **Move, hit, recover on one wing.** This needs tennis footwork: split step, shuffle, crossover, plant and recovery steps.
5. **Both wings and an opponent.** Bring across scoring, the CPU, assists and practice replay.

## What carries over

From [unreal-prototype](../unreal-prototype/): ball flight and bounce, the shot model, scoring, CPU tactics, assists, retry and replay, the court and the playtest logs. They move across when a gate needs them.

From the [Top Spin 4 notes](topspin/FINDINGS.md):

- A contact event and an exit window on every swing clip. The player is busy until the exit.
- Choose the swing whose racket position at contact best fits the ball, then scale its time so contact lands on the planned frame.
- Movement speeds read from root motion.
- Authored transition clips between movements in place of invented poses.
- A dead zone on the stick with no smoothing.

The custom rig, skin, pose and swing-path code stay behind, with the `.opt` packs as runtime animation.

## Movement numbers

`./launch.command film` replays a fixed stick routine, films it silently and prints starts, stops and reversals from the trace. Use it on every candidate.

| | Top speed | Getting going | Stopping from a run |
| --- | --- | --- | --- |
| Top Spin 4 | 5.75 m/s rush, about 3.45 jog | First metre in 29–46 frames | 22–153 cm over 41–72 frames |
| Professionals on the widest balls | 5.5–5.9 m/s | 9.1–9.8 m/s² | 8.2–9.0 m/s² |
| Epic's sample, as shipped | 7.0 m/s sprint, 5.0 run, 3.5 sideways and 3.0 backwards facing the net | First metre in 30 frames, about 7.9 m/s² | 58 cm over 15 frames from a run, 117 cm over 21 frames from a sprint, about 20 m/s² |
| Engine template mannequin | 5.0 m/s | First metre in 20 frames, about 18 m/s² | 20 cm over 6 frames, about 50 m/s² |

Epic's sample starts like a person. Its capsule still brakes at twice a professional's rate, and the stop clips hide that by letting the body trail the capsule for a few frames. Its sprint is faster than any tennis player. The stick gives full speed at any deflection. Leave all three alone until James has played gate 1.

The template mannequin is only a placeholder for a machine without the sample. Its stop is what a weightless character looks like in numbers.

## Motion sources

Measured on 19 December from the files in `unreal-prototype/Saved`.

| Source | What it holds | Limits |
| --- | --- | --- |
| Epic's Game Animation Sample | 1,879 Animation Sequences under `UEFN_Mannequin` in the local 5.9 sample, including 14 named shuffles. | General movement, including side steps and foot crossings. We found no tennis split, loaded turn, racket carry or stroke in that set. |
| [3DTennisDS](optical-capture.md), Vicon, 100 Hz | Professional players. We hold 202 groundstrokes hit with a ball. Every file carries Vicon's solved orientation for pelvis, thorax, head, clavicles, upper arms, forearms, hands, thighs, shins, feet and toes. 178 have all seven racket markers. | 160 seconds in total. A typical trial is 0.8 s, about half a second before contact and 0.4 s after. No unit turn, approach steps or recovery. No fingers. Attribution terms with no named licence, so ask before a commercial release. |
| [Emmerson court capture](court-capture.md), eight cameras, 200 Hz, CC BY 4.0 | 15 players and 93 trials on a real court. Each has a serve, eight groundstrokes and a sprint, with the footwork between them. | Joint positions only, from markerless tracking. No rotations, racket or fingers. This is the data the old engine failed on. |
| [Top Spin 4](topspin/FINDINGS.md) | 3,184 animation records with move sets, contact and exit events, root motion and transition rules. | 2K's property. Reference for the shot list and timings only. Never import it into the game. |
| Match video | Real footwork at match pace, as in the [footwork reference](footwork-reference.md). | Reference only. Broadcast footage is someone else's copyright. |

The old converter kept 25 points from each 3DTennisDS trial and threw the solved orientations away. Use the orientations for strokes.

The 142 groundstrokes that converter accepted are all drives. The strings rise through contact at 12° to 63° on every one. Contact height runs from 26 to 147 cm and racket speed from 6 to 24 m/s. There are no slices in that set. The [scan](optical-capture.md#rebuild-and-verify) rejected 59 named trials and ignored one extra file. The trials are labelled by wing only, so label height, pace, stance and movement from the measured racket and body, then let James confirm in the viewer.

The same site has about 200 forehands and backhands swung without a ball and about 240 volleys. We have not downloaded them. Nothing we hold has a serve, overhead, slice, drop shot or lob as real mocap.

Gate 3 can use 3DTennisDS. Gate 4 needs tennis movement with a racket in hand that none of these sources holds as finished animation: ready stance, split step, first steps, shuffle, crossover, run, plant, recovery, and strokes that include the steps in and out.

## Captured pair

[Play.command](../unreal-game/Play.command) and [Tennis Studio](../README.md#see-the-animations) read the same two stroke paths from [DefaultGame.ini](../unreal-game/Config/DefaultGame.ini). These are saved Animation Sequences. The raw captures, editable sequences and earlier bakes are local. No import or bake is needed to play with the Game Animation Sample installed.

| Stroke | Trial and bake | Contact | Height | String speed | Source sequence |
| --- | --- | --- | --- | --- | --- |
| [Load & drive](http://127.0.0.1:8724/#animation=Forehand&view=Close) | `A_4F4_v003_Drive` | 0.77 s | 87.4 cm | 14.4 m/s | `LS_4F4_Take005` |
| [Two-handed backhand](http://127.0.0.1:8724/#animation=Backhand&view=Close) | `A_3B5_v002` | 0.80 s | 86.5 cm | 16.4 m/s | `LS_3B5_Take002` |

The used tennis motion capture dataset was obtained from https://tennisdb.cs.pollub.pl at the Lublin University of Technology. See [source and terms](optical-capture.md). Contact estimates the forward shaft crossing. The measured heights and speeds above come from the saved clips.

3B5 is an unmirrored right-handed drive with 94 samples at 100 Hz. Both wrists stay near the handle. The head axes needed the correction described in the capture notes. To reproduce the take with `tp3_bhb.zip` beside the forehand archive, run `import stroke_studio as st`, `st.backhand_take()` and `st.bake()` in the editor Python tool. The new version number depends on the local bakes. Sequencer adds 18 frames to enter the step and 34 to settle. Epic's body rig constrains the left hand 9 cm above the right palm and lifts the wrap clear of the right shoulder. Inspect the grip again after edits to the right arm: the left IK target is keyed at authoring time.

The original mixed feeds passed 22–25 cm above the strings. The first four feeds now come in flatter. The 60 fps mixed-feed recording steps left for the second ball and runs right for the third. In both cameras the backhand returned at F171 with the live ball 7.9 cm from the string centre, the forehand at F424 with a 4.1 cm gap. The right forefoot held from −22 to +8 frames on the backhand, the left from −7 to +8 on the forehand, to the precision of the horizontal pose trace. These are two scripted attempts. Try a later press, a reversal and a longer rally to judge the transition back to movement.

## Footwork comparison

James found the captured pair smooth and human in regular play. [Play.command](../unreal-game/Play.command) keeps that baseline. [Play Footwork.command](../unreal-game/Play%20Footwork.command) adds `-Footwork` for one session. Both run the same strokes, ball machine, controls and Character Movement settings.

1. Wait for a feed without touching the stick. Watch the racket carry and the small hop at release.
2. Move left for the second ball and release before hitting. Check the outside foot and how the player settles after the backhand.
3. Push right to recover and hit the wide forehand. Try reversing early too. Compare with regular play from the same camera.

The four clips in `[Tennis.FootworkStudy]` are authored in [Sequencer and Control Rig](../unreal-game/Scripts/ready_study.py) using the 3B5 grip. The split starts up to 0.17 s before the machine feeds a stationary player. Movement can interrupt it. Each shuffle covers a 0.40 s cycle at the sample's 3.5 m/s sideways pace. The montage rate follows lateral speed. A stroke takes over the same animation slot and blends out into the ready stance. Forward movement, retreats and turned runs still use Epic’s locomotion. This study has no dedicated crossover or running brake.

**Drills → Footwork study** uses the mixed-feed stick routine and records both wings together. The two side-step views can play beside regular gameplay at the same hit decision. The ready and split views show the approach to the second feed. Shared films track the four movement packages and the two game strokes. Editing a study clip leaves the regular game films alone.

## Forehand playtest

Open [Play Forehands.command](../unreal-game/Play%20Forehands.command) or run `./launch.command forehand` from `unreal-game`. The drill loads the highest numbered local `A_4F4_vNNN` at launch or the game forehand on a fresh machine. Run `./launch.command forehand v003_Drive` to select the game version explicitly. Relaunch to try an edit.

1. Start with the stick centred. Tap **Space** or **A on the controller** as the incoming ball crosses the net, before it bounces. The game queues the stroke and times it to the feed.
2. Watch the step, the racket at contact and the blend back into movement. Toggle **V** or **D-pad up** for a closer view. Then try moving a little before pressing swing and steering the return with the stick.
3. The machine repeats the same feed to the forehand side. The captured step takes the player forward, so the drill resets the player when the ball dies. That reset is temporary. A ready stance during movement and a tennis recovery are still missing.

The launcher's `-Forehand=` override selects the clip and `-Backhand=None` disables the other wing. [Play.command](../unreal-game/Play.command) runs the six mixed feeds.

Run `./launch.command film 4F4` for two scripted attempts, first with Space, then with the controller button after changing cameras. Inspect `Saved/Film/4F4.mp4`, the CSV and the log together. The game checks the racket after Unreal updates the pose. The [rule 4](#rules) exception remains in both modes. The test still accepts up to 40 cm of horizontal and 60 cm of vertical error between the strings and planned contact. A return alone tells us little about how good the swing looks.

On 19 December, the corrected local bake `A_4F4_v002` returned both feeds at 60 fps. The strings were 1 cm and 5 cm from planned contact horizontally, level on the first shot and 4 cm low on the second. The player moved about 67 cm forward before the reset. These are measurements of two centred attempts. James still decides whether the motion works in play.

To compare takes on this Mac, run `./launch.command forehand v002 -Close` for that baseline and `./launch.command forehand v003 -Close` for the first Studio edit. Numbers are local to each machine. Start with an early press on both. Then try pressing as the ball bounces. The runtime can speed a late swing up to 1.5× and skip the opening frames. Compare that separately from how the player steps into the ball from a run.

The [4F4 study](forehand-study.md) adds a third playable comparison, the measured contact and footwork, and the proposed route to a ball two metres right. Named studies stay out of the numbered default. Specify the take when filming to keep the comparisons separate. Add `input` for a step into the swing, a held return and a late press. These films log the evaluated pose with `-StrokeTrace` and report both the error against the plan and the distance to the live ball.

## Tennis Studio

The [browser workstation](../README.md#see-the-animations) lives in [tennis-studio](../tennis-studio/). Its localhost server reads a snapshot of saved Unreal assets and calls the [game's recording tools](../unreal-game/Studio/). The [editor panel](#stroke-studio) still authors and bakes the animations. Neither interface is required to play.

- **Discovery.** `./launch.command index` runs [the exporter](../unreal-game/Scripts/tennis_index.py) in Unreal's Python commandlet. The Asset Registry finds `AnimSequence` packages under `/Game/Tennis` and `/Game/Generated/StrokeStudio`. Each changed package supplies its full path, skeleton, duration, `Contact` marker, `Source` credit, `StrokeStudioSequence` tag and any `Tennis…` labels. The exporter caches unchanged packages. Studio bakes also refresh the local index. For other imports or edits, save in Unreal and click **Sync Unreal**. The browser picks up the new snapshot after playback or editing stops.
- **Labels.** Use Unreal package metadata, e.g. `TennisTitle`, `TennisDescription`, `TennisFamily`, `TennisWing`, `TennisStance`, `TennisMovement`, `TennisEntry`, `TennisExit` and `TennisVersion`. Labels from Unreal take priority. Existing untagged assets use folder and name conventions for wing, source and version. A missing source sequence stays unknown. The game still selects strokes and locomotion as before.
- **Grouping.** Library lists each saved animation once under its wing or family. `TennisAction` (or `TennisMovement`), `TennisDirection` and `TennisTrial` group related versions, e.g. **Movement → Side step · Right**. **In game** uses the configured stroke paths and the movement routine. The movement examples show the result of Motion Matching; the library does not index Epic’s full locomotion databases. The numbered drill default comes from the local bakes. Other playable takes appear as drill options. **Drills** groups the same assets by scenario, including missing recordings. Adding a camera or filming a take again leaves those groupings intact.
- **Measurement.** On the game skeleton, root displacement is end minus start. The exporter samples the string centre at the marker and 10 ms either side to estimate speed. Coordinates are centimetres forward, right and up in the clip's frame. Plant keys show the start of fully weighted `contact_l` and `contact_r` curve intervals when authored. These describe the asset. A filmed hit decision and its live ball gap come from the runtime log.
- **Hip velocity.** Studio samples the pelvis with root motion at 60 fps until contact, or through the full clip without a marker. It reports the largest change between consecutive horizontal velocity vectors and the animation frame between them. Inspect that frame in **Isolated**. A sharp turn can also cause a peak. See [the 4F4 comparison](forehand-study.md#matching-the-step-to-a-moving-capture).
- **Scenarios.** [scenarios.py](../unreal-game/Studio/scenarios.py) defines controller holds, launch flags, cameras and excerpts. Mixed feeds test both game strokes. A separate routine tests movement with feeds off. Forehands with a `Contact` marker can play the repeated drill, including centred, moving and late presses. The native launch uses the same feed and camera with manual controls. Isolated side, front and overhead views use Unreal's single-node animation playback with a fixed camera and no ball. They show the whole clip without montage timing. The gameplay views use the normal character and ball simulation.
- **Recording checks.** [capture.py](../unreal-game/Studio/capture.py) checks the loaded packages and records their content hashes, the launch options, scenario, base commit and game fingerprint. Studio flags the affected runs for refresh when a package or test input changes. A mixed-feed run uses both stroke packages. A package edit can be metadata alone. A different film timestamp, changed view descriptions with identical launch options or missing fingerprints get separate notices. Syncing the index never starts a recording.
- **Game changes.** Click a recording date to see any differences in `Source/Rally`, config, project, launcher and court content. Studio saves one list of file hashes per build in `Saved/TennisStudio/builds.json`. A difference is advisory: review a representative run to see if it affected the motion. Changes to Unreal itself or the local Epic sample are outside this check.
- **Recording history.** Regeneration leaves earlier movies on disk so saved feedback keeps its original frames. There is one local recorder; a conflicting request fails without queuing. Check `Saved/TennisStudio/launch.log`, `index.log` and each film's Unreal log if a capture fails.

Check the catalogue and capture rules without launching Unreal: `python3 -B -m unittest discover -s tennis-studio` and `node --test tennis-studio/library.test.mjs` from the repository root.

## Stroke Studio

Run `./launch.command studio` from `unreal-game`. In an open Rally editor use **Window → Stroke Studio**. The first import needs the Game Animation Sample, Epic's template mannequin, NumPy and SciPy in Unreal Python and the [3DTennisDS](optical-capture.md) archive at `unreal-prototype/Saved/Optical/raw/tp4_fhb.zip`. No generation or model login is needed.

The used tennis motion capture dataset was obtained from https://tennisdb.cs.pollub.pl at the Lublin University of Technology.

The panel opens the latest take, falling back to **Original 4F4**. The capture has 85 samples at 100 Hz. **Contact** jumps to frame 49, the nearest sample to the estimated strike. Use **Play ¼×** and the four views to judge the swing. **Toggle rig** shows Epic's body controls. Select a control in Animation Mode, scrub, change its pose, key it in Sequencer and save the sequence. Move the Contact mark if you change the timing.

All assets below stay local under `/Game/Generated/StrokeStudio/Forehand`.

| Asset | Purpose |
| --- | --- |
| `A_4F4_Source` | The original import on the UEFN mannequin. It uses the trial's segment frames, root travel and racket markers. The hand grip is posed because there are no finger tracks. |
| `LS_4F4` | The editable Control Rig sequence. Reopening it preserves saved edits. The preview actor carries the game racket. |
| `LS_4F4_Take001` and later | An editable copy with extra Control Rig keys before and after the capture. Each new take starts from `LS_4F4`. |
| `A_4F4_v001` and later | **Bake new animation** writes a new numbered clip with root motion and the Contact marker. It leaves the game forehand alone. |

The mannequin has different proportions from the player. Check the wrist, feet and contact point by eye. The sample's leg solver follows separate foot targets during gameplay. The first export left those targets in the standing pose and lost the step in play. Baking now uses Epic's Copy Bones modifier to match each target to its animated foot. Check the result in the [drill](#forehand-playtest) before promoting a clip.

See [how much of Studio can use Unreal directly](development-philosophy.md#stroke-studio) before expanding the editor.

### Editing the turn and finish

4F4 starts mid-step. The front foot is already up and the shoulder line has turned about 116° from the baseline. The original racket-tip marker is about 187 cm above the court. On the mannequin the tip is about 178 cm high at the same shaft angle. The high takeback is in the recording.

In the original 0.84 s clip, Unreal spends 0.20 s blending in. The 0.30 s blend out can start just 0.05 s after contact. Studio adds time for the player to turn into the captured pose and settle after the follow-through. These keyframes were authored for 4F4 on Epic's body rig. They are estimates outside the recording.

1. Set **Turn** and **Finish** in frames (10 ms each) and **Stance** in centimetres of side-to-side ankle separation at the start. The defaults add 28 frames, start 62 cm apart and add 22 frames at the end.
2. Click **Create editable take**. It saves a new copy. Compare **Original 4F4** and **Latest take** at **Start**, **Coil**, **Plant**, **Contact** and **Finish**. Use **Overhead** to see the foot line and shoulder turn. Adjust individual keys on the copy in Sequencer.
3. Save the sequence, click **Bake new animation** and relaunch the drill. The default edit runs from frame −28 through 106. The contact key stays at frame 49, which puts the baked marker at 0.77 s of 1.34 s. Each animation records its source sequence in the `StrokeStudioSequence` metadata tag.

The first edit returned the centred feed at 1× in the close camera. The sampled feet, hips, racket and root matched the original bake through all 85 captured frames. The step from ordinary locomotion into a tennis stance and the recovery after the shot still need dedicated movement clips.

## Generating what is missing

The first game swings used Kimodo. James found the results underwhelming. For the next missing movement, consider keying from match footage in Control Rig alongside the generation option below. The choice is open. Either route produces an offline asset to try in play.

Unreal 5.9 already contains the tools. Two experimental engine plugins, AnimGenOffline and Kimodo, do the work inside the editor:

- **[Kimodo](https://research.nvidia.com/labs/sil/projects/kimodo/)** is NVIDIA's motion model, trained on 700 hours of optical mocap. It produces up to 10 seconds of motion at 30 fps per prompt.
- **AnimGenOffline** puts a character in a level sequence and generates its animation from a text prompt, full-body target poses at chosen frames, hand, foot and hip targets, and paths. It retargets the result onto the character's own skeleton and exports an ordinary animation asset.
- **It is built for agents.** Every function is a tool on the editor's MCP server, and each plugin ships a guide under `Engine/Plugins/Experimental/Animation`. Read `AnimGenOfflinePythonGuide.md` and `KimodoPythonGuide.md` before using them.

`./launch.command editor` switches both plugins on for that session. The first launch installs their Python packages into `Intermediate/PipInstall`. Kimodo's text encoder is built on Meta's Llama 3, which Hugging Face gates. Accept the licence for `meta-llama/Meta-Llama-3-8B-Instruct`, create a read token and enter it in Editor Preferences, Plugins, Kimodo. Scripts cannot set it. The first generation downloads about 18 GB. This Mac has no CUDA GPU, so Kimodo's model placement is set to `Cpu`.

Options for the remaining gaps

| Gap | Route |
| --- | --- |
| A first swing for gate 2 | A text prompt on Epic's mannequin. Done, see [what the prompts gave](#what-the-prompts-gave). |
| Complete strokes | Start with [4F4 in play](#forehand-playtest). Use its captured poses as targets if we need to generate the missing preparation or recovery. |
| Tennis footwork | Prompts with paths and strafes for split steps, shuffles and crossovers. The Emmerson capture gives real foot and hip positions to use as targets. |
| Serve, overhead, slice | Prompts first. NVIDIA's [GEM-X](https://github.com/NVlabs/GEM-X) turns video we film ourselves into motion on Kimodo's skeleton if prompts fail. |
| Racket and player models | A modelled asset from Fab or Meshy. The racket in the build is a placeholder. |

### Driving it

`./launch.command editor` opens the project with both plugins on, no sound and Unreal's MCP server on port 18759. Generation runs through that server.

- **Python.** Toolset `editor_toolset.toolsets.python_scripting.PythonScriptingTools`, tool `execute_python`, argument `{"script": {"content": "...", "language": "Python"}}`. `unreal` is already imported and `await` works at the top level. Put other imports at the top level. The last expression is the return value.
- **The model.** Toolset `Kimodo.KimodoScriptingSubsystem` has `GetSettings`, `SetSettings`, `GetModelStatus`, `LoadModel` and `UnloadModel`.
- **Long calls.** A call that runs much over a minute risks the client's timeout. Load the model in its own call before the first generation.
- **Settings on this Mac.** `ModelPlacement` is `Cpu`, `TextEncoderPrecision` is `Nf4` and `IdleUnloadMinutes` is 90. They are per-user editor preferences, like the Hugging Face token, so another machine starts from Epic's defaults, which expect a CUDA GPU.
- **Memory.** The worker held about 19 GB after loading on this 24 GB machine, most of it compressed or swapped. Unload the model when a session ends. If a 4-bit load fails the plugin falls back to full precision, which needs 32 GB on the CPU, so stop the worker after any failed load.
- **Time.** A four-second take with a new prompt takes 24 to 28 s, and four takes took 53 s. A prompt used before skips the text encoder.

The original swing exporter, Kimodo sequences and generated takes have been retired. The films below document the gate 2 experiment. The racket still hangs off `weapon_r`, where the fingers point along −X, the palm faces +Y and the thumb side is +Z. `Racket::Strings` in `Racket.cpp` is the centre of the strings in that frame.

### What the prompts gave

Four seconds each, default quality, seed 777. Speeds are the hand's peak unless they say strings.

| Prompt | Result |
| --- | --- |
| "A person hits a tennis forehand." | A jab. 3.4 m/s, and the hand travels about 25 cm. |
| "A person swings a tennis racket in a forehand stroke." | Slower still, 2.1 m/s. |
| "A tennis player hits a powerful forehand, swinging the right arm from low behind the body to high across the body." | A turn, a swing and a finish over the shoulder. 5.1 m/s, the hand covers about 90 cm each way and the hips turn through about 80°. Take 0 of four was the gate 2 forehand. |
| A backhand "swinging the right arm from low beside the left hip forward and up to high on the right side" | 3.5 m/s, with both hands moving together. |
| "A tennis player hits a one-handed backhand, turning the shoulders to the left and swinging the right arm from the left hip out across the body to the right." | A small arm swing with still feet, strings at 3.1 m/s. Take 3 of four was the gate 2 backhand. |

What that taught us:

- **Describe the body, not the shot.** The sport's name alone gives a gesture. Saying where the arm starts and ends gives a stroke.
- **Takes vary widely, so look at every one.** Of the four forehands, take 0 reads as a forehand, take 1 is slow and late, take 2 looks like a serve and take 3 never swings forward at a hittable height. Two of the four backhands never did either.
- **Fastest is not best.** The serve-like take had the fastest strings, 15.8 m/s, and the script chose it.
- **The model knows nothing about the racket.** Epic's guide says props are not modelled. Kimodo's skeleton has 31 bones and no fingers, so the hand stays open.
- **Text cannot place anything.** Heights, distances, speeds and "in front of the body" are not followed. Targets do that.
- **One action per prompt.** Epic's guide asks for segments of three seconds or more, so do not key prompts for the phases of one stroke.

Untried so far: targets of any kind, paths, the `High` quality preset, `CfgTextWeight` above its default 2.0, seeds other than 777, shorter sections, and prompts for footwork.

### What is wrong with the motion

James, after playing gate 2: "not an athletic tennis player, it's a weird robot humanoid swinging a tennis racket wrong". Measured against the real strokes:

- **The swings are slow.** The forehand's strings meet the ball at about 5 m/s. The 3DTennisDS drives run from 6 to 24 m/s.
- **Contact is in the wrong place.** The forehand meets the ball level with the body, 71 cm to the right and 124 cm up. The backhand's is 128 cm up. Real contact is in front of the body and mostly lower.
- **The body does not drive the swing.** The feet stay still, and the backhand is an arm alone.
- **Most of each clip is unused.** The runtime plays from 0.8 s before contact to 0.7 s after it. The clips are four seconds long with contact at 1.03 s and 2.23 s.
- **The hand is open and the racket is a placeholder.** Its angle in the hand is an estimate.
- **Epic's jogging arms carry the racket through the torso and past the face.** That was seen before the racket's angle changed and has not been re-checked.
- **There is no tennis movement.** No ready stance, split step, shuffle or crossover. The locomotion is Epic's general set.

These observations describe the original Kimodo clips. Judge the [captured forehand](#forehand-playtest) separately.

### Earlier Kimodo options

These were suggestions after gate 2. Try the [captured forehand](#forehand-playtest) first.

1. **Judge takes as video, beside real strokes.** The loop so far could not see motion. A quick way to render every take from the side and from behind, without the game, would make each look cheap.
2. **Place contact with targets.** Capture the generated pose at the contact frame as right-hand and hips keys, move the hand to a real contact point and generate again. Epic's recipe `pose_refine_generated` does this. Epic's guide measures hand and foot keys within about 4.5 cm and full-body keys exactly.
3. **Feed real poses in as full-body keys.** A few frames from one 3DTennisDS drive: racket back, contact and finish. `aim_target_pose_bones` points each limb along a direction, so a pose can be copied from joint positions with no rotation importer, and the Emmerson capture could feed footwork the same way. The hand's own rotation sets the racket face and needs Vicon's solved orientation. Untested. Fewer keys are better, and a channel takes at most 20.
4. **Pull the other levers.** `High` quality for finals, a higher `CfgTextWeight`, more seeds and a shorter section.
5. **Try the clip faster.** Rule 2 allows a play rate. Whether a swing at 1.5 times its speed looks athletic or looks sped up is for James to judge.
6. **Give each clip its own timing.** Lead-in and follow-through are fixed numbers in `Stroke.cpp`. The Top Spin 4 notes ask for a contact event and an exit window on every clip.
7. **A real racket and a grip.** A modelled racket from Fab, and a finger pose around the handle. A finger pose blended onto the hand needs James's agreement under rule 2.
8. **Then gate 4.** Ready stance, split step and footwork with the racket carried, from prompts with paths. Epic's guide says a strafe comes from a path with a `Direction`, not from the prompt.

If prompts and targets cannot produce a stroke, NVIDIA's [GEM-X](https://github.com/NVlabs/GEM-X) turns video we film ourselves into motion on Kimodo's skeleton. It has not been installed here.

Kimodo's 30 fps is coarse for a racket head at 20 m/s. NVIDIA's own [tennis-from-broadcast project](https://github.com/nv-tlabs/vid2player3d/) could not release its trained models because of the footage rights, so do not build shipped motion from broadcast video.

## Run it

You need Unreal Engine 5.9 and Epic's [Game Animation Sample](https://www.fab.com/listings/880e319a-a59e-4ed2-b268-b32dac7fa016). Add the sample to your Fab library, then create a 5.9 project from it in the Epic Games Launcher. The first launch clones its content from `~/Documents/Unreal Projects/GameAnimationSample`. Set `GAME_ANIMATION_SAMPLE` if the project is somewhere else. Without it you get the engine's template mannequin.

From `unreal-game`:

| Command | What it does |
| --- | --- |
| `./launch.command` | Play the six mixed feeds. |
| `./launch.command play -Footwork` | Play the same feeds with the [footwork comparison](#footwork-comparison). |
| `./launch.command forehand [take]` | Play the latest numbered 4F4 bake or a specific version on a repeated feed. |
| `./launch.command film 4F4 [take] [input]` | Film the [forehand playtest](#forehand-playtest) from both cameras, or the moving and late attempts close up. |
| `./launch.command studio` | Open the Stroke Studio panel in Unreal. |
| `./launch.command index` | Refresh the browser's library from the saved Unreal tennis animations. |
| `./launch.command film [name]` | Film the stick routine to `Saved/Film/name.mp4` with no sound, and print the movement numbers. Add `-Close` for the close camera. |
| `./launch.command editor` | Open the project with Unreal MCP on port 18759. |

The character and its controls are Epic's. Up on the stick is always towards the net.

| | Pad | Keyboard |
| --- | --- | --- |
| Move | Left stick | WASD |
| Sprint, while held | Left shoulder | Left Shift |
| Walk, on and off | Right shoulder | Left Ctrl |
| Face the net or turn freely | Click the right stick | F |
| Change camera | D-pad up | V |
| Swing | A | Space |

The player starts facing the net and sidesteps. Sprint only works towards the net in that mode, so turn freely before sprinting wide. Epic's other actions still work, including ragdoll on R or X. The swing takes the jump button.

A ball machine feeds six balls in a fixed order, the next one 0.8 s after the last is dead. The first four are flat feeds at 22 and 21.25 m/s for the waist-high [captured pair](#captured-pair). The short and deep variations keep their original topspin. Press swing while a ball is coming. When its lead-in fits the ball's arrival, the game times the clip's `Contact` marker to the nearest frame at the current frame rate. Late swings can play faster. Epic's motion warping slides the root up to 60 cm. If the strings get within 40 cm horizontally and 60 cm vertically of the plan the ball goes back, aimed left or right by the stick. A missing clip or marker disables that wing.

`-Pawn=/Game/Path/To/Blueprint` plays a different character, such as `/Game/Blueprints/SandboxCharacter_Mover`, and `-Pawn=StandIn` forces the placeholder. `-Trace` records a session you play yourself to `Saved/Film/trace.csv`. `-Stick=seconds:forward:right:Key,...` replaces the film's routine. `-Forehand=` and `-Backhand=` try another animation as the swing, and `-NoFeed` stops the ball machine.
