# Animation and original assets

Start with the [Animation North Star](animation-north-star.md) for the direction of the new engine and [shot preparation and controls](shot-preparation.md) for the proposed gameplay loop. The [animation plan](animation-plan.md) tracks the playable rally. This page records the movement references and the original animation for comparison.

The player needs to see a stroke coming. A short block and a full wind-up should look different before the opponent hits. Foot plants, racket contact and the sound of impact should agree with the simulation.

## Video references

Use only **4:20–7:00** and **9:30–about 16:00** of `Semi-Pro Gameplay - Similar Camera Angle.mp4` for match movement. Skip the vlog sections. Around 12:21, watch the wide reach and how the player turns back into court. Use `High Level Play Example.mp4` for match footwork and the two technique videos for grip, shoulder turn and racket path.

### Reading the practice strokes

In `Alcaraz Slow Mo Technique.mp4`, use **0:55–1:27** for a moderate practice effort. Treat 4–6 out of 10 as an artistic reference. The game’s charge value measures how long the input was held. The two scales have no direct conversion.

[Video Understanding](https://help.openai.com/en/articles/20001708-analyze-uploaded-videos-with-video-understanding) sampled the selected clip and the two Unreal angles. Stepping the 60 fps files locally made the order of the grip change, drop and elbow opening clearer. To check for replays, compare each slow frame to the closest normal-speed image by mean absolute brightness difference over the central court at 96×54. Fitting a line to the matching frame numbers over 1:01.20–1:07.00 and 1:12–1:21 gives slowdowns of about 4.73× and 4.53×. These are two strokes, each shown twice. The cut times are about 1:01.18 and 1:11.53.

Times below are on the original video clock. The impact estimates are visual landmarks. Motion blur and the rear camera obscure the exact moment the ball touches the strings. Finger positions, exact grip bevel, joint torque and pressure under each shoe cannot be recovered reliably here.

Across all 32 seconds there are five distinct contacts. The forehands around **0:57.23** and **1:25.82** stay more grounded than the replayed forehand. **0:56.50** and **1:25.18** show the left hand steadying the racket throat before release. The backhand around **1:23.42** shows a lower pickup while moving left. Compare these alternate landings before adding more lift to a standard drive.

| Practice moment | What to watch | Original open-stance Unreal comparison |
| --- | --- | --- |
| 0:58.30–0:59.20 | Split, push to the right, two hands turning the racket together. The left hand comes away as the right carries the grip up. | Start from a shared ready grip. Turn the hand around the handle early, then keep its fit through the hit. |
| 0:59.58–0:59.70 · replay 1:03.19–1:03.55 | The left arm reaches across. The right elbow still has room to open. | The free arm now stays higher, then folds clear of the racket. Its timing is more regular than in the video. |
| 1:03.79–1:04.27 | The grip travels forward while the head trails and dips. The left elbow folds back and stays up. | At 5 game frames before contact the string centre trails the hitting hand by about 30 cm along the court. The shaft and face are controlled separately. |
| **0:59.90 · replay 1:04.40** to 1:05.70 | The hitting arm is long, then carries forward before wrapping. The feet draw in underneath the body. | At 1.55 s in the Unreal pair the right elbow is about 142°. It opens a little more over the next two frames. The feet stay farther apart. |
| 1:09.40–1:09.80 · replay around 1:14–1:16 | The left hand moves onto the upper handle. There is a short reach away from the chest during the turn, then the upper elbow softens. | The game keeps a more compact coil. Both palms share one handle, with the left above the right. |
| 1:09.93–1:10.07 · replay 1:16.30–1:16.90 | The racket head stays above the hands until late. The front leg steps into the shot as the head drops. | The revised preparation keeps the head up longer. The game still plants wider and more square to the net. |
| **1:10.13 · replay 1:17.27** to 1:19 | Both arms lengthen into the ball. The hands stay together over the right shoulder. The trailing heel rises and the back leg comes through. | At 4.45 s in the Unreal pair the elbows are about 150° right and 148° left. The mannequin pushes off both legs more evenly. This is the most useful next stance comparison. |

Subtract 55 seconds from the original video clock to seek inside the 32-second cut. Sync the practice and Unreal videos at contact and compare the lead-in and exit independently. The rear cameras, distances travelled and feeds differ. Check the court angle before interpreting a short-looking arm in projection.

### Slice and recovery references

For backhand slice, compare `Federer Technique.mp4` around **1:04.29** with `Djokovic Technique.mp4` around **0:40.23** and **1:15.45**. Start a third of a second early. The free hand stays near the throat while the head is up. The hitting arm lengthens as the head drops. For the next quarter second the arms separate and the chest stays more side-on than in a drive. The racket carries forward and out as the free arm goes back. Actual string angle and shoe pressure are hard to read from these views.

The forehand slice uses a shorter finish across the body. Treat it as a design choice informed by [forehand slice instruction](https://www.youtube.com/watch?v=6Gs2MrpWdRw). Use `High Level Play Example.mp4` at **4:18–4:19.4** to study the wide forehand's momentum, counterbalance and extra braking step. The spin is unclear on that return.

## Unreal rally

[Practice.cpp](../unreal-prototype/Source/Baseline/Practice.cpp) and [Movement.cpp](../unreal-prototype/Source/Baseline/Movement.cpp) own the shot, the player's position, timing and contact. The pose reads both players after each 240 Hz step. It cannot move the simulated player or ball.

Play Rally uses [recorded motion for both players](animation-plan.md#recorded-rally). The game loads `Rally.opt` and `Athlete.skin` once. Each player has independent step selection, swing timing, recovery and grip. The far mesh turns 180° to place the opponent on the other side of the net.

### Classic animation

Run `./launch.command classic` to compare against the original animation.

1. [DriveMotion.cpp](../unreal-prototype/Source/Baseline/DriveMotion.cpp) coordinates preparation, body turn, pressure and recovery. Swing curves use 60 Hz frame units with zero at contact.
2. [CourtSteps.cpp](../unreal-prototype/Source/Baseline/CourtSteps.cpp) plans each foot and shapes the step with [728 captured foot trajectories](court-capture.md).
3. [OpticalMotion.cpp](../unreal-prototype/Source/Baseline/OpticalMotion.cpp) fits one of [20 captured groundstrokes](optical-capture.md) to the planned contact. Slice has its own authored path in [SliceMotion.cpp](../unreal-prototype/Source/Baseline/SliceMotion.cpp).
4. [Rig.cpp](../unreal-prototype/Source/Baseline/Rig.cpp) solves the shoulders, elbows, wrists, fingers and legs on the bones of Unreal's mannequin, which stays hidden. [Skin.cpp](../unreal-prototype/Source/Baseline/Skin.cpp) draws the Blender-built [player](../unreal-prototype/Content/Player/Athlete.skin) from those bones.

For a short manual preparation, the player can start coiling before the button press. The remaining swing catches up gradually so the racket arrives on the scheduled tick. This leaves charge and release scoring under player control. A crowded two-handed backhand gives the elbows more room before the racket locks onto the contact path.

Classic mode stops with a message if the mannequin, `Groundstrokes.opt`, `CourtSteps.opt` or `Athlete.skin` is missing. The mannequin comes from an editor-only engine plugin, so this comparison mode needs the editor.

`./launch.command drills` and `rallycheck` fail if a planted toe slides, a foot sinks, a grip opens, the strings miss the ball or a joint jumps too far between frames. See [testing](playtesting.md#test-a-change).

### Timing the reach

During the racket drop the hitting elbow stays bent. It opens into the ball, carries forward briefly and folds for the finish. Each gripping arm has its own target angle. The rig uses the upper arm and forearm lengths to convert that angle into a shoulder-to-wrist distance. It allows a small shoulder adjustment along the reach and guides the elbow around the arm's axis. The hands still have to meet the same handle. On the middle forehand the hitting elbow reaches about 148° at contact. The stretched, jammed and defensive examples reach about 155°, 128° and 137° respectively.

### Contact under pressure

Once the player takes aim, the stick controls the target. The animation runs the remaining approach on a copy of the player's movement state. It uses sideways error relative to setup, velocity towards the ball, retreat speed and court depth to estimate how crowded, stretched or defensive the contact will be. The read happens once within the last 450 ms. The game still decides whether the ball is reachable.

| Arrival | What to watch | Forward travel at +15, forehand / backhand | Return towards centre from +17 to +31 |
| --- | --- | ---: | ---: |
| Stretched | The outside shoe catches the run. The hips carry another 45 cm sideways in the first 200 ms. The trailing leg gathers before the push back. A faster run can take another braking step. | +15 / +14 cm | 61 / 61 cm |
| Jammed | The player makes room with the hips, folds the racket across the chest and releases the outside shoe earlier. | +7.5 / +7.5 cm | 46 / 46 cm |
| Defensive | A lower brace absorbs the retreat. The racket lifts in front and the rear foot bears the load longer before the player can come back in. | −30 / −29 cm | 35 / 35 cm |

The figures come from six scripted topspin feeds at `58ec610`. In live play the same arrival estimate also affects other strokes. A slice steps onto the front foot only when the player has time and is within 65 cm of the projected plant at −17.

For a grounded open drive, the inside foot stays put until the outside foot lands. One shoe stays down for the first 11 samples after impact. Airborne running steps and the split step are still possible. This is a visual model of support and momentum. It has no foot force simulation.

### How much animation for V1?

Budget by distinct movement problems. Two drive families can cover many heights and charges. On middle balls, the string centre moves as follows over the six-frame contact window.

| Wing | Flat | Topspin | Loop | Slice |
| --- | ---: | ---: | ---: | ---: |
| Forehand | +27 cm | +58 cm | +66 cm | −42 cm |
| Backhand | +19 cm | +50 cm | +59 cm | −42 cm |

Flat carries around 5 cm farther forward at the pelvis and finishes lower. The backhand slice separates the hands by about 148 cm at +17, up from 80 cm. The next useful test is to combine less common spins with pressure arrivals and vary the time available for the next split step. Add a new variant when the landing foot, balance or finish changes visibly. Serves, volleys and overheads need their own families. If enough real movement clips become available, try Motion Matching for the approach and exit, keeping the shot and contact constraint independent. A search can only select steps present in its library.

### Grip and wrist

For the right-handed forehand drive, aim halfway between Eastern and semi-Western. [Tennis Australia](https://www.tennis.com.au/wp-content/uploads/2014/11/Technical-and-Tactical-fundamentals-guidelines_low-res.pdf) describes that range. A [review of forehand mechanics](https://pmc.ncbi.nlm.nih.gov/articles/PMC3761830/) distinguishes the grip from the wrist extension that remains at impact. Let the racket trail the hand before contact without spinning the handle inside the hand.

On the [two-handed backhand](https://www.tennis.com/news/articles/six-steps-to-the-perfect-two-handed-backhand), the right hand sits low and the left takes an Eastern forehand grip above it. The [top hand drives through the ball](https://www.usta.com/en/home/improve/tips-and-instruction/national/improve-your-game--the-driving-force-in-your-two-handed-b.html). Let the left shoulder follow that reach instead of pulling the palm off the racket.

## Browser reference

[view.ts](../web-prototype/view.ts) poses two procedural players with fixed-length limbs, stance changes and separate racket paths for groundstrokes, volleys and overheads. The game determines contact. The pose tries to meet it. Sliding feet, changes of direction and awkward reaches are still visible.

## First production-quality experiment

1. Create one original athletic character, a racket and a sunlit hard court. Try engine-native character tools and AI-assisted asset generation first. Use Blender scripts for scale, mesh cleanup, grip alignment and repeatable export where needed.
2. Generate a forehand or capture one from footage we have permission to use. Mark the plant, contact and recovery frames. Keep the source, generation settings, tool version and usage rights with the asset.
3. Fit the stroke to low, waist-high and shoulder-high returns. Choose the nearest pose, align the contact frame to the simulated hit, then make small wrist and arm corrections. Don't move the ball to rescue the clip.
4. Review from the gameplay camera and in slow motion. Check foot slide, impossible joint motion, string-to-ball distance and whether James can read the preparation.

Buy motion only if a specific gap remains and the licence allows the intended workflow. We haven't verified how Player Motion made its clips. Don't treat a catalogue listing as proof that a method works for us.

See [engine research](engine-research.md) for capture tools, asset references and proposed measurements.
