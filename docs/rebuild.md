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

1. **Movement only.** Epic's sample character on our court from the match camera, with no ball. Run wide, reverse, stop and make small adjustments. It should feel like a person under the stick. Record its [movement numbers](#movement-numbers) beside the references.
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

## Motion we still need

Epic's sample covers general movement. It has no tennis footwork and no strokes. Decide the source at gates 2 and 3.

- The [Vicon groundstrokes](optical-capture.md) have a full marker set and a measured racket. Solve them onto Epic's skeleton offline. Check the licence before shipping.
- The tennis packs on Fab are small. Judge them in a viewer before buying more.
- A capture day with a good player against a shot list gives full coverage.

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
