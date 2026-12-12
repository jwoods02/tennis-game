# Animation and original assets

The player needs to see a stroke coming. A short block and a full wind-up should look different before the opponent hits. Foot plants, racket contact and the sound of impact should agree with the simulation.

## Unreal rally

Use `0a640c8` as the reference for movement and timing. Judge the stroke from behind at rally speed as well as from the side. On a balanced drive, the hips load over the outside foot, then move across before the trailing foot steps through. The shoulders follow. A running player transfers less weight across the stance.

The player holds the racket in the right hand at rest. The left hand joins during a two-handed backhand, then leaves during the follow-through. It stays free on a forehand or slice. On a drive the strings close during the drop, then square up as the arm and racket move through contact together. A full drive finishes over the opposite shoulder. A rushed return finishes shorter and a slice stays lower.

1. [Footwork.cpp](../unreal-prototype/Source/Baseline/Footwork.cpp) moves the player at 240 Hz. Animation never feeds root motion back into the simulation.
2. [Athlete.cpp](../unreal-prototype/Source/Baseline/Athlete.cpp) builds the stance, weight shift, arm targets and racket path. [CapturedPose.cpp](../unreal-prototype/Source/Baseline/CapturedPose.cpp) blends the optional upper-body tracks into those targets. The support hand follows the grip rather than a separately estimated wrist.
3. [Rig.cpp](../unreal-prototype/Source/Baseline/Rig.cpp) checks the mannequin's bone names at load and caches their indices. It solves the limbs and sends each player a separate snapshot of local bone transforms.
4. [AthleteAnimInstance.cpp](../unreal-prototype/Source/Baseline/AthleteAnimInstance.cpp) evaluates that snapshot on a `USkeletalMeshComponent` after the game tick. Unreal can evaluate the pose without reading mutable gameplay state. The animation proxy maps the bones the current level of detail needs back to the mesh.

This is a native animation instance, not a layered Animation Blueprint. Before fitting a different skeleton, map its rest pose and axes, check the fingers and limb lengths, and decide how to drive twist and corrective bones. The editor mannequin and local motion tracks are not shipping assets.

Run `./launch.command audit` from `unreal-prototype`, then `python3 Scripts/check_motion.py Saved/Hybrid/audit.log`. The audit checks the solved motion. The launcher also checks the pelvis, feet and hands after Unreal evaluates them. Run `./launch.command rallycheck 1080p` to check both players together.

Run `python3 Scripts/check_motion.py --rally Saved/rallycheck.log` after fixed-step playback to find the largest calf rotation, frame-to-frame change in knee displacement and planted-foot drift. The samples come from the evaluated skeletons, not the input targets. Check the reported frames in motion before deciding which transitions to change.

### Grip and wrist

For the right-handed forehand drive, aim halfway between Eastern and semi-Western. [Tennis Australia](https://www.tennis.com.au/wp-content/uploads/2014/11/Technical-and-Tactical-fundamentals-guidelines_low-res.pdf) describes that range. A [review of forehand mechanics](https://pmc.ncbi.nlm.nih.gov/articles/PMC3761830/) distinguishes the grip from the wrist extension that remains at impact. Let the racket trail the hand before contact without spinning the handle inside the hand.

On the [two-handed backhand](https://www.tennis.com/news/articles/six-steps-to-the-perfect-two-handed-backhand), the right hand sits low and the left takes an Eastern forehand grip above it. The [top hand drives through the ball](https://www.usta.com/en/home/improve/tips-and-instruction/national/improve-your-game--the-driving-force-in-your-two-handed-b.html). Let the left shoulder follow that reach instead of pulling the palm off the racket.

The rig estimates the palm normal from the wrist and knuckles. Its forehand target is 22.5° from the string normal, not a 22.5° wrist bend. This is an animation approximation, not a measurement of a player's knuckle placement. The audit checks palm roll and distance to the handle for four frames either side of impact and at impact. Pass a second audit log to `check_motion.py` to compare the legs, hip position and torso turn with an earlier build.

## Browser reference

[view.ts](../web-prototype/view.ts) poses two procedural players with fixed-length limbs, stance changes and separate racket paths for groundstrokes, volleys and overheads. The game determines contact. The pose tries to meet it. Sliding feet, changes of direction and awkward reaches are still visible.

## First production-quality experiment

1. Create one original athletic character, a racket and a sunlit hard court. Try engine-native character tools and AI-assisted asset generation first. Use Blender scripts for scale, mesh cleanup, grip alignment and repeatable export where needed.
2. Generate a forehand or capture one from footage we have permission to use. Mark the plant, contact and recovery frames. Keep the source, generation settings, tool version and usage rights with the asset.
3. Fit the stroke to low, waist-high and shoulder-high returns. Choose the nearest pose, align the contact frame to the simulated hit, then make small wrist and arm corrections. Don't move the ball to rescue the clip.
4. Review from the gameplay camera and in slow motion. Check foot slide, impossible joint motion, string-to-ball distance and whether James can read the preparation.

Buy motion only if a specific gap remains and the licence allows the intended workflow. We haven't verified how Player Motion made its clips. Don't treat a catalogue listing as proof that a method works for us.

See [engine research](engine-research.md) for capture tools, asset references and proposed measurements.
