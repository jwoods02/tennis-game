# Rebuilding on Epic's character stack

19 December 2026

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
6. **Epic's content stays out of Git.** This repository is public. Their assets live in ignored folders under `unreal-game/Content`, cloned from a local copy of the sample. Their Blueprints stay as shipped. What we need on top goes in our code and config.

## Gates

James passes each one by playing it. Do not start the next until he has.

1. **Movement only.** Epic's sample character on our court from the match camera, with no ball. Run wide, reverse, stop and make small adjustments. It should feel like a person under the stick. Record its [movement numbers](#movement-numbers) beside the references. **Passed on 19 December.** James: "very generic sample movement, not athletic tennis movement but it works! Actually feels human for the first time."
2. **One forehand from a ball machine.** Real mocap on Epic's skeleton, every clip approved first. The player stands and hits.
3. **Move, hit, recover on one wing.** This needs tennis footwork: split step, shuffle, crossover, plant and recovery steps.
4. **Both wings and an opponent.** Bring across scoring, the CPU, assists and practice replay.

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
| Epic's Game Animation Sample | 500+ mocap clips on Epic's skeleton with the graph that plays them. | General movement. No racket, split step, shuffle, crossover or stroke. |
| [3DTennisDS](optical-capture.md), Vicon, 100 Hz | Professional players. We hold 202 groundstrokes hit with a ball. Every file carries Vicon's solved orientation for pelvis, thorax, head, clavicles, upper arms, forearms, hands, thighs, shins, feet and toes. 178 have all seven racket markers. | 160 seconds in total. A typical trial is 0.8 s, about half a second before contact and 0.4 s after. No unit turn, approach steps or recovery. No fingers. Attribution terms with no named licence, so ask before a commercial release. |
| [Emmerson court capture](court-capture.md), eight cameras, 200 Hz, CC BY 4.0 | 15 players and 93 trials on a real court. Each has a serve, eight groundstrokes and a sprint, with the footwork between them. | Joint positions only, from markerless tracking. No rotations, racket or fingers. This is the data the old engine failed on. |
| [Top Spin 4](topspin/FINDINGS.md) | 3,184 animation records with move sets, contact and exit events, root motion and transition rules. | 2K's property. Reference for the shot list and timings only. Never import it into the game. |
| Match video | Real footwork at match pace, as in the [footwork reference](footwork-reference.md). | Reference only. Broadcast footage is someone else's copyright. |

The old converter kept 25 points from each 3DTennisDS trial and threw the solved orientations away. Use the orientations for strokes.

The 142 groundstrokes that converter accepted are all drives. The strings rise through contact at 12° to 63° on every one. Contact height runs from 26 to 147 cm and racket speed from 6 to 24 m/s. There are no slices. The 60 rejected trials are unexamined. The trials are labelled by wing only, so label height, pace, stance and movement from the measured racket and body, then let James confirm in the viewer.

The same site has about 200 forehands and backhands swung without a ball and about 240 volleys. We have not downloaded them. Nothing we hold has a serve, overhead, slice, drop shot or lob as real mocap.

Gate 2 can use 3DTennisDS. Gate 3 needs tennis movement with a racket in hand that none of these sources holds as finished animation: ready stance, split step, first steps, shuffle, crossover, run, plant, recovery, and strokes that include the steps in and out.

## Generating what is missing

James's direction on 19 December: Unreal now gives us a body that moves like a person, so generate the motion we lack before paying for a capture. Build direct tools of our own in place of middleware. Every generated clip is an offline asset that James approves like any other. Nothing generates poses at runtime.

| Tool | What it does | Where it fits |
| --- | --- | --- |
| [Kimodo](https://research.nvidia.com/labs/sil/projects/kimodo/), NVIDIA, v1.2 from October 2026 | A diffusion model trained on 700 hours of optical mocap. It takes text plus full-body keyframes, hand and foot targets, root waypoints and paths. It returns joint rotations and foot contacts for up to 10 s at 30 fps, as BVH. The licence allows commercial use and claims no ownership of outputs. It needs an NVIDIA GPU. | Extend each real 3DTennisDS swing with a generated turn and steps before it and a recovery after. Turn the Emmerson joint positions into clean motion by using them as keyframes. Generate split steps, shuffles and crossovers in every direction from text and waypoints. |
| [GEM-X](https://github.com/NVlabs/GEM-X), NVIDIA | Body motion and hand pose from ordinary video, on Kimodo's skeleton. | Shots nobody has captured, from video we film ourselves: serve, overhead, slice. |
| A Vicon importer of our own | Reads the solved segments and racket markers straight from C3D and writes Unreal animation on Epic's skeleton. | Every 3DTennisDS stroke. Build this first. |
| Meshy | Text or image to a rigged character, with text to motion. | Player models and kit. Its motion has no control over contact point or timing. |

None of this is tested on tennis yet. Kimodo's 30 fps is too coarse for a racket head at 20 m/s, so keep the measured 100 Hz data through contact. NVIDIA's own [tennis-from-broadcast project](https://github.com/nv-tlabs/vid2player3d/) could not release its trained models because of the footage rights, so do not build shipped motion from broadcast video.

## Run it

You need Unreal Engine 5.9 and Epic's [Game Animation Sample](https://www.fab.com/listings/880e319a-a59e-4ed2-b268-b32dac7fa016). Add the sample to your Fab library, then create a 5.9 project from it in the Epic Games Launcher. The first launch clones its content from `~/Documents/Unreal Projects/GameAnimationSample`. Set `GAME_ANIMATION_SAMPLE` if the project is somewhere else. Without it you get the engine's template mannequin.

From `unreal-game`:

| Command | What it does |
| --- | --- |
| `./launch.command` | Play on the court. |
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

The player starts facing the net and sidesteps. Sprint only works towards the net in that mode, so turn freely before sprinting wide. Epic's other actions still work, including jump on Space or A and ragdoll on R or X.

`-Pawn=/Game/Path/To/Blueprint` plays a different character, such as `/Game/Blueprints/SandboxCharacter_Mover`, and `-Pawn=StandIn` forces the placeholder. `-Trace` records a session you play yourself to `Saved/Film/trace.csv`. `-Stick=seconds:forward:right:Key,...` replaces the film's routine.
