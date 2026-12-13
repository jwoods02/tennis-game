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

## Compare the split step, forehand and recovery

Open `unreal-prototype/Saved/Footwork/index.html` after generating the study. Watch at normal speed from behind, then at quarter speed from court level. Click a take to enlarge it. The arrow keys step through the 60 Hz replay. Compare the first push, the outside knee before impact, and the first step back while the racket finishes.

The study covers frames 285–464 of the fixed Club rally. The near player runs right for a flat forehand, then recovers left. The far player hits at 313 and the near player makes contact between 383 and 384. The player and ball simulation runs normally for every take. Only the near athlete's pose changes.

| Take | Source | What to look for |
| --- | --- | --- |
| A | Existing rally pose, including local upper-body tracks when present | How long the player stands still around the far hit |
| B | [Procedural footwork](../unreal-prototype/Scripts/footwork.py) fitted to the recorded run | Stance targets, toe pivots, compression and a left-foot plant during braking |
| C | [Blender controls](../unreal-prototype/Scripts/forehand_blender.py) for the feet, pelvis, torso, arms and racket, with Unreal's joint and grip solve | Lateral push and gather, left-hand release, string angle, racket lag and return to ready |

B uses the timing of the two hits and peak speeds in both directions. C uses keyed curves with world-space foot anchors and upper-body offsets relative to the moving player. Both use the game's racket path at impact. They share a higher visual pelvis rise limit and carry leg-reach corrections through the spine. Neither supplies root motion to gameplay. The changes are tested together, so this comparison cannot attribute a preference to one joint or parameter.

### Follow the left arm in C

Start at 320 with the left hand near the racket throat. It releases during the turn, reaches across by 369, then the elbow leads the hand back as the hitting arm comes through. At 390 the free arm folds towards the ribs. The hand waits clear of the racket during the wrap and returns to the throat by 428.

A hand position alone leaves the elbow free to swivel. The original C used a fixed elbow guide behind the shoulder. The revised track animates both guides, the left palm direction, the racket frame and head angles. Unreal solves the left elbow using the forearm plus the open palm as one link, then places the wrist along that line. The racket hand keeps its forehand grip through the finish. These controls fade in and out within the study.

### Follow the shoes and racket in C

The left foot holds through frame 328 as the right foot opens. The left foot then gathers under the body for a second push at 344–345. Both shoes stay on their own side during this run. Check pelvis height as well as ankle position. Holding a plant too long at this speed forces the rig to lower the pelvis to keep a leg connected.

Watch the right foot land at 395 while the racket is still wrapping. The right knee bends and the hips keep moving towards centre as the shoulders unwind. From the low point at 400 to the left landing at 414, the hips travel 47 cm sideways and rise at most 7 cm. The split step has 19 cm of vertical travel. The checker accounts for heel roll when estimating the five frames with both feet off the court (409–413).

The shaft direction controls where the tip points. The hitting face normal controls how the string bed rolls around the shaft. In C, the strings tilt towards the court at 375. At 378 the centre of the strings trails the hand by about 29 cm along the net direction. It passes the hand and rises through the hit. At 388 the hitting side still tilts down by about 7°. The underlying replay is a flat forehand.

C uses a separate grip control for the rotation around the handle and the angle across the palm. Unreal curls each finger individually, with the index finger further up the handle. The checker transforms the shaft and face into hand space and checks that both stay fixed relative to the hand through the stroke. The grip angles are mannequin settings. The contact frames, string tilt and step spacing in this test belong to this one shot. A slice, a two-handed backhand or a stretched arrival needs its own targets.

### Rebuild on Mac

Use the same local capture tracks for all takes. The original review used all four [technique tracks](../README.md#test-motion-from-video). Run from `unreal-prototype` with Unreal 5.9, Blender 5.3, Python 3.10+ and FFmpeg with libx264. Allow about 1.5 GB for local frames. Each capture refreshes its own output folder.

```sh
./launch.command footwork A rally
./launch.command footwork A court
python3 -B Scripts/footwork.py
/Applications/Blender.app/Contents/MacOS/Blender --background --factory-startup --python-exit-code 1 --python Scripts/forehand_blender.py
for take in B C; do
  ./launch.command footwork "$take" rally
  ./launch.command footwork "$take" court
done
python3 -B Scripts/check_footwork.py --render
```

For a close-up, run `./launch.command footwork C grip` and then `python3 -B Scripts/check_footwork.py --grip --render`. This checks the third camera against the same point and writes `Saved/Footwork/grip.mp4`. The camera tracks a point on the handle. Use the court cameras to judge the full swing path.

The Blender script saves 13 animated control objects and 11 timing markers in `Saved/Footwork/Forehand.blend`. Edit the keys in the script to regenerate C. The mannequin is evaluated in Unreal. The study uses the [native pose path](../unreal-prototype/Source/Baseline/FootworkStudy.cpp) and requires no Motion Matching database.

Run the checker without `--render` for the numerical checks alone. It compares all six event logs byte for byte, player and ball samples every frame, and the racket centre and orientation on frames 382–385. It checks the hand against the grip and verifies the leg motion on the evaluated skeleton. In these takes the original `RallyLeg` progress field still describes the simulation. The checker uses the evaluated ankle position to test the left plant on frames 418–425.

C also records shoulder, elbow, wrist and palm positions plus wrist orientation. The checker flags abrupt turns, wrist bends, elbow jumps and hand overlap. It checks the reach, fold and ready position. These are review thresholds for this shot. The angle from the forearm to the wrist-to-palm line peaked at 40° on the hitting side with the fitted grip, down from 111° in the original C. This measure can reveal a bad hand pose but cannot establish anatomical accuracy or finger contact.

Between frames 375 and 390 the pelvis rose about 12 cm in A, 24 cm in B and 20 cm in revised C, down from 30 cm in the first C. Those are measurements of this mannequin. Judge whether the extra lift suits the ball. Both alternatives rely on advance knowledge of this one replay. A live test needs several arrival speeds and a way to redirect on new input before deciding how to select motion during play.

## Browser reference

[view.ts](../web-prototype/view.ts) poses two procedural players with fixed-length limbs, stance changes and separate racket paths for groundstrokes, volleys and overheads. The game determines contact. The pose tries to meet it. Sliding feet, changes of direction and awkward reaches are still visible.

## First production-quality experiment

1. Create one original athletic character, a racket and a sunlit hard court. Try engine-native character tools and AI-assisted asset generation first. Use Blender scripts for scale, mesh cleanup, grip alignment and repeatable export where needed.
2. Generate a forehand or capture one from footage we have permission to use. Mark the plant, contact and recovery frames. Keep the source, generation settings, tool version and usage rights with the asset.
3. Fit the stroke to low, waist-high and shoulder-high returns. Choose the nearest pose, align the contact frame to the simulated hit, then make small wrist and arm corrections. Don't move the ball to rescue the clip.
4. Review from the gameplay camera and in slow motion. Check foot slide, impossible joint motion, string-to-ball distance and whether James can read the preparation.

Buy motion only if a specific gap remains and the licence allows the intended workflow. We haven't verified how Player Motion made its clips. Don't treat a catalogue listing as proof that a method works for us.

See [engine research](engine-research.md) for capture tools, asset references and proposed measurements.
