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
6. **Use Epic's tools first.** The old build is context, not a model. Before writing anything, check what Unreal 5.9 already does, and build only what it lacks. From the old build, keep the ball flight and whatever else has earned it.
7. **Epic's content stays out of Git.** This repository is public. Their assets live in ignored folders under `unreal-game/Content`, cloned from a local copy of the sample. Their Blueprints stay as shipped. What we need on top goes in our code and config.

## Gates

James passes each one by playing it. Do not start the next until he has.

1. **Movement only.** Epic's sample character on our court from the match camera, with no ball. Run wide, reverse, stop and make small adjustments. It should feel like a person under the stick. Record its [movement numbers](#movement-numbers) beside the references. **Passed on 19 December.** James: "very generic sample movement, not athletic tennis movement but it works! Actually feels human for the first time."
2. **Racket, ball machine and a rough swing.** Epic's locomotion with a racket in the hand, a ball machine feeding, and a swing that sends the ball back. The swing can be poor. The question is whether running to a ball and hitting it feels like a person with weak animation, or feels buggy and unnatural like the old builds. **Built on 19 December and waiting for James to play it.** Both swings are first Kimodo takes that he has not approved.
3. **One forehand James approves.** A complete stroke with its turn and recovery, hit from a ball machine.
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
| Epic's Game Animation Sample | 500+ mocap clips on Epic's skeleton with the graph that plays them. | General movement. No racket, split step, shuffle, crossover or stroke. |
| [3DTennisDS](optical-capture.md), Vicon, 100 Hz | Professional players. We hold 202 groundstrokes hit with a ball. Every file carries Vicon's solved orientation for pelvis, thorax, head, clavicles, upper arms, forearms, hands, thighs, shins, feet and toes. 178 have all seven racket markers. | 160 seconds in total. A typical trial is 0.8 s, about half a second before contact and 0.4 s after. No unit turn, approach steps or recovery. No fingers. Attribution terms with no named licence, so ask before a commercial release. |
| [Emmerson court capture](court-capture.md), eight cameras, 200 Hz, CC BY 4.0 | 15 players and 93 trials on a real court. Each has a serve, eight groundstrokes and a sprint, with the footwork between them. | Joint positions only, from markerless tracking. No rotations, racket or fingers. This is the data the old engine failed on. |
| [Top Spin 4](topspin/FINDINGS.md) | 3,184 animation records with move sets, contact and exit events, root motion and transition rules. | 2K's property. Reference for the shot list and timings only. Never import it into the game. |
| Match video | Real footwork at match pace, as in the [footwork reference](footwork-reference.md). | Reference only. Broadcast footage is someone else's copyright. |

The old converter kept 25 points from each 3DTennisDS trial and threw the solved orientations away. Use the orientations for strokes.

The 142 groundstrokes that converter accepted are all drives. The strings rise through contact at 12° to 63° on every one. Contact height runs from 26 to 147 cm and racket speed from 6 to 24 m/s. There are no slices. The 60 rejected trials are unexamined. The trials are labelled by wing only, so label height, pace, stance and movement from the measured racket and body, then let James confirm in the viewer.

The same site has about 200 forehands and backhands swung without a ball and about 240 volleys. We have not downloaded them. Nothing we hold has a serve, overhead, slice, drop shot or lob as real mocap.

Gate 3 can use 3DTennisDS. Gate 4 needs tennis movement with a racket in hand that none of these sources holds as finished animation: ready stance, split step, first steps, shuffle, crossover, run, plant, recovery, and strokes that include the steps in and out.

## Generating what is missing

James's direction on 19 December: Unreal now gives us a body that moves like a person, so generate the motion we lack before paying for a capture. Every generated clip is an offline asset that James approves like any other. Nothing generates poses at runtime.

Unreal 5.9 already contains the tools. Two experimental engine plugins, AnimGenOffline and Kimodo, do the work inside the editor:

- **[Kimodo](https://research.nvidia.com/labs/sil/projects/kimodo/)** is NVIDIA's motion model, trained on 700 hours of optical mocap. It produces up to 10 seconds of motion at 30 fps per prompt.
- **AnimGenOffline** puts a character in a level sequence and generates its animation from a text prompt, full-body target poses at chosen frames, hand, foot and hip targets, and paths. It retargets the result onto the character's own skeleton and exports an ordinary animation asset.
- **It is built for agents.** Every function is a tool on the editor's MCP server, and each plugin ships a guide under `Engine/Plugins/Experimental/Animation`. Read `AnimGenOfflinePythonGuide.md` and `KimodoPythonGuide.md` before using them.

`./launch.command editor` switches both plugins on for that session. The first launch installs their Python packages into `Intermediate/PipInstall`. Kimodo's text encoder is built on Meta's Llama 3, which Hugging Face gates. Accept the licence for `meta-llama/Meta-Llama-3-8B-Instruct`, create a read token and enter it in Editor Preferences, Plugins, Kimodo. Scripts cannot set it. The first generation downloads about 18 GB. This Mac has no CUDA GPU, so Kimodo's model placement is set to `Cpu`.

How each gap gets filled:

| Gap | Route |
| --- | --- |
| A first swing for gate 2 | A text prompt on Epic's mannequin. |
| Complete strokes | A prompt, with real 3DTennisDS poses as targets where the generated swing is wrong. Getting those poses onto a skeleton needs a small converter from Vicon's files, then Epic's IK Retargeter. Build it only if text alone falls short. |
| Tennis footwork | Prompts with paths and strafes for split steps, shuffles and crossovers. The Emmerson capture gives real foot and hip positions to use as targets. |
| Serve, overhead, slice | Prompts first. NVIDIA's [GEM-X](https://github.com/NVlabs/GEM-X) turns video we film ourselves into motion on Kimodo's skeleton if prompts fail. |
| Racket and player models | A modelled asset from Fab or Meshy. The racket in the build is a placeholder. |

### First results, 19 December

`Scripts/stroke.py` makes a swing from a prompt. It generates several takes, exports them on Epic's mannequin, measures where the racket's strings travel in each, saves one as `/Game/Tennis/Strokes/Forehand` or `Backhand` and marks its contact. It suggests the take whose strings move fastest towards the net, which is not always the one that looks like tennis, so film the result and pass `take=` to choose another.

- **It runs on this Mac.** With the model on the CPU, four takes of four seconds took 53 s. The first load needs about 16 GB of memory for a few minutes, and later loads use the 4-bit copy it caches.
- **Describe the body, not the shot.** "A person hits a tennis forehand" gave a 25 cm jab. "A tennis player hits a powerful forehand, swinging the right arm from low behind the body to high across the body" gave a turn, a swing and a finish over the shoulder.
- **The forehand reads as a forehand.** Its hand moves at 5 m/s where a real one reaches about 10, and it meets the ball beside the body at chest height.
- **The backhand is weak.** It is a small arm swing with still feet.
- **Takes vary widely.** One of four forehands looked like a serve.
- **The model does not know about the racket.** The hand stays open, and the racket's angle in the hand is an estimate.
- **Epic's jogging arms carry the racket through the torso and past the face.** Running needs its own racket-carry movement.

The next lever is targets. Real hand, hip and foot positions from 3DTennisDS go in as constraints at chosen frames, so contact lands in front of the body at waist height with a real swing's speed.

Kimodo's 30 fps is coarse for a racket head at 20 m/s. NVIDIA's own [tennis-from-broadcast project](https://github.com/nv-tlabs/vid2player3d/) could not release its trained models because of the footage rights, so do not build shipped motion from broadcast video.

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
| Swing | A | Space |

The player starts facing the net and sidesteps. Sprint only works towards the net in that mode, so turn freely before sprinting wide. Epic's other actions still work, including ragdoll on R or X. The swing takes the jump button.

A ball machine feeds six balls in a fixed order, the next one 0.8 s after the last is dead. Press swing while a ball is coming. The clip starts when its lead-in fits the ball's arrival, plays faster if you pressed late, and Epic's motion warping slides the root up to 60 cm so the strings meet the ball. If they get within 40 cm the ball goes back, aimed left or right by the stick. The swing clips are `/Game/Tennis/Strokes/Forehand` and `Backhand`. Each carries a sync marker named `Contact` on the frame the strings meet the ball. With no clip there is no swing.

`-Pawn=/Game/Path/To/Blueprint` plays a different character, such as `/Game/Blueprints/SandboxCharacter_Mover`, and `-Pawn=StandIn` forces the placeholder. `-Trace` records a session you play yourself to `Saved/Film/trace.csv`. `-Stick=seconds:forward:right:Key,...` replaces the film's routine. `-Forehand=` and `-Backhand=` try another animation as the swing, and `-NoFeed` stops the ball machine.
