# Animation and original assets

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

Both players use a hybrid system in Unreal C++. [DriveMotion.cpp](../unreal-prototype/Source/Baseline/DriveMotion.cpp) coordinates preparation and recovery. [OpticalMotion.cpp](../unreal-prototype/Source/Baseline/OpticalMotion.cpp) fits one of [20 captured groundstrokes](optical-capture.md) to the planned contact. Slice has its own authored path. [CourtSteps.cpp](../unreal-prototype/Source/Baseline/CourtSteps.cpp) uses [728 captured foot trajectories](court-capture.md) to shape steps between planned foot placements.

For a short manual preparation, the player can start coiling before the button press. The remaining swing catches up gradually so the racket arrives on the scheduled tick. This leaves charge and release scoring under player control. A crowded two-handed backhand gives the elbows more room before the racket locks onto the contact path.

Use the [stroke review](stroke-viewer.md) to compare captured and procedural motion. The older 47-clip library uses `-BaselineMotion -LegacySkin`. Its measurements below describe that earlier version.

### Procedural baseline and shared controls

1. [Practice.cpp](../unreal-prototype/Source/Baseline/Practice.cpp) and [Footwork.cpp](../unreal-prototype/Source/Baseline/Footwork.cpp) still own shot selection, player position, timing and contact. The pose reads both players after each 240 Hz simulation step. It cannot move the simulated player or ball.
2. Each player has an independent turn, load, split and pair of shoes. The pose approaches a shared ready position when the predicted side changes. The swing curves use 60 Hz frame units with zero at contact. A held preparation can approach the hit on late releases. A mistimed swing with no contact can finish at its own pace.
3. Height changes the crouch, reach, racket drop and upward path continuously. Speed, charge, balance and shot type adjust the transfer and finish. The backhand’s top hand holds the same handle through the wrap. Slice releases that hand. The racket centre is fitted to the simulated ball at impact.
4. [Rig.cpp](../unreal-prototype/Source/Baseline/Rig.cpp) solves the shoulders, elbows, wrists, fingers and legs. [AthleteAnimInstance.cpp](../unreal-prototype/Source/Baseline/AthleteAnimInstance.cpp) evaluates each local bone snapshot on the Unreal mannequin. The current player uses the Blender-built [skin](../unreal-prototype/Content/Player/Athlete.skin) through [Skin.cpp](../unreal-prototype/Source/Baseline/Skin.cpp). The earlier model uses [Human.cpp](../unreal-prototype/Source/Baseline/Human.cpp). The 68-bone mannequin stays active underneath. H or LB toggles the human models and mannequins during play. Use `-Mannequin` to start on the rig. The earlier optional Vision tracks remain available with `-LegacyPose`.

### Timing the reach

During the racket drop the hitting elbow stays bent. It opens into the ball, carries forward briefly and folds for the finish. Each gripping arm has its own target angle. The rig uses the upper arm and forearm lengths to convert that angle into a shoulder-to-wrist distance. It allows a small shoulder adjustment along the reach and guides the elbow around the arm's axis. The hands still have to meet the same handle. On the middle forehand the hitting elbow reaches about 148° at contact. The stretched, jammed and defensive examples reach about 155°, 128° and 137° respectively.

For the 40 near-player feeds, count the hitting arm on every shot and both arms on two-handed backhands. Over the window from −8 to +6 frames, 33 of the 57 elbows reach their widest angle on the first rendered sample at or after impact. The other 24 peak one frame later. The checker also flags any elbow bending again by more than 2° in a single frame in the last five frames before contact. These are animation checks for this set of feeds, not targets for every tennis player.

### Contact under pressure

Once the player takes aim, the stick controls the target. The animation runs the remaining approach on a copy of the player's movement state. It uses sideways error relative to setup, velocity towards the ball, retreat speed and court depth to estimate how crowded, stretched or defensive the contact will be. The read happens once within the last 450 ms. The game still decides whether the ball is reachable.

| Arrival | What to watch | Forward travel at +15, forehand / backhand | Return towards centre from +17 to +31 |
| --- | --- | ---: | ---: |
| Stretched | The outside shoe catches the run. The hips carry another 45 cm sideways in the first 200 ms. The trailing leg gathers before the push back. A faster run can take another braking step. | +15 / +14 cm | 61 / 61 cm |
| Jammed | The player makes room with the hips, folds the racket across the chest and releases the outside shoe earlier. | +7.5 / +7.5 cm | 46 / 46 cm |
| Defensive | A lower brace absorbs the retreat. The racket lifts in front and the rear foot bears the load longer before the player can come back in. | −30 / −29 cm | 35 / 35 cm |

These six fixtures use topspin at about 76% charge for the stretch and jam and 27% for the defensive return. Each pair uses a different feed, reaction time or approach. Compare each shot to **Before** for the same input. The three-way **Pressure** view shows different situations aligned at contact. In live play the same arrival estimate also affects other strokes. A slice steps onto the front foot only when the player has time and is within 65 cm of the projected plant at −17. The far player hits a running forehand slice at **2.52 s** and a stretched backhand slice at **11.93 s** in the continuous rally.

For a grounded open drive, the inside foot now stays put until the outside foot lands. Across the first 11 samples from impact, the previous near player had both shoes clear of the court for 9–10 frames on five of the seven rally shots. The revised near player kept at least one shoe down through all seven. The check uses ankle height corrected for heel roll with 2 mm tolerance. Airborne running steps and the split step are still possible. This is a visual model of support and momentum. It has no foot force simulation.

### Motion library

Open `Saved/Library/index.html` in a WebGL 2 browser. It loads locally and lets you orbit the **near** player. The three MP4 links show both players in the Unreal game camera. The library contains **47 examples** of the live system.

| Group | Count | Variation |
| --- | ---: | --- |
| Drives | 24 | Topspin, flat, slice and loop on each wing, each at low, middle and high contact |
| Wide balls | 6 | Topspin on both wings at all three heights, closer to the singles lines |
| Power | 4 | Middle topspin at about 37% and 100% charge on each wing |
| Pressure | 6 | Stretched, jammed and defensive contacts on each wing |
| Rally | 7 | Every near-player hit from the same 13-shot point, including a late rescue |

Drag to orbit, scroll to zoom and Shift-drag to pan. Disable **Follow** to keep the ground fixed. Space plays or pauses, left and right move a frame, up and down change shots, and C jumps to contact. S stars a take in this browser. Select **Saved** and **Loop list** to play a shortlist. **Heights** aligns low, middle and high balls at contact for all 30 drives and wide shots. The highlighted take owns the timeline. A label marks when one of the other takes reaches its first or last frame. The phase buttons are landmarks at fixed offsets around impact. Append `#rally-11/compare` to the viewer URL to start on the second step-through, or `#drive-4/heights` for all three topspin backhands.

**Elbows** shows the inside angle of the left and right elbows. A straight arm reads 180°. Press C and step back five frames, then watch whether each hitting arm keeps opening through contact. The viewer interpolates joint positions to the exact hit time, so its angles can differ slightly from the first rendered sample in the tables.

**Before** pairs all 47 clips with the motion from `2a01be5`. The six new feeds also replay through that version. **Spin** shows flat, topspin and slice at the same height on either wing. Try `#drive-4/spin` for a middle backhand, `#drive-16/previous` for its slice comparison or `#drive-35/pressure` for the three backhand arrivals. Use `-PreviousMotion` on the playable rally to compare the old motion directly.

The 18 **Stance** pairs keep skin, stroke curves and input identical. The left view forces the open stance. The right view uses the normal selector. The wide examples deliberately show two open stances so any unintended change is visible. First watch the live rally at full speed. Then check the stance from the side with **Follow** off.

| Shot | Time | Contact | Current stance | Forward travel, open → current | Recovery rise, open → current |
| --- | ---: | ---: | --- | ---: | ---: |
| 7 | 8.58 s | 80 cm | Open, late and wide | 24 → 24 cm | 4.9 → 4.9 cm |
| 9 | 10.81 s | 54 cm | Step through | 24 → 30 cm | 5.6 → 3.8 cm |
| 11 | 13.51 s | 70 cm | Step through | 21 → 27 cm | 5.6 → 3.8 cm |
| 13 | 16.09 s | 101 cm | Open, wide | 23 → 23 cm | 4.6 → 4.6 cm |

Forward travel measures the pelvis from contact to +15 rendered frames. Rise measures its climb from +17 to the peak by +31. These describe how weight transfer looks. They do not measure force under the shoes. Shot 13 follows a step-through. Its hips and arms match the open control exactly over the comparison window. A small difference in the previous step can carry over into knee and ankle positions, which the checker limits to less than 3 cm.

For a right-handed two-hander, look for the right foot landing before impact, the left heel releasing and the left leg swinging forward while the right supports the body. The feet then separate towards recovery. The selector looks for a held or committed backhand 350–450 ms before contact. It needs a player within 16 cm of setup, moving under 145 cm/s, with contact less than 310 cm from the centre line. These are tuning values. Slice stays one-handed. `-OpenStance` disables the extra step for both players.

Rebuild from the repository root on Mac with Unreal 5.9, Python 3.10+, FFmpeg with libx264, Node and pnpm. The command refreshes the shared screenshot sequence in `Saved/Frames` and the review files in `Saved/Library`.

```sh
pnpm --dir web-prototype install --frozen-lockfile
./unreal-prototype/Scripts/review_library.command
open unreal-prototype/Saved/Library/index.html
```

For a quick pose check, run `./launch.command library` then `python3 -B Scripts/check_drives.py Saved/Library/catalog.log` from `unreal-prototype`. Use `python3 -B Scripts/build_library.py` to validate and repackage existing captures and films. Keep their matching playtest files. Run `node Scripts/check_library.mjs` with Chrome installed to exercise every clip, the comparison modes, frame stepping, saved selections and all three movie links. The build compares the gameplay logs for all three runs. It checks grip, joint motion, foot plants, shot types, recovery and heights for both current stance modes. It also checks that open shots keep their poses and that the expected backhands actually change.

[DriveReview.cpp](../unreal-prototype/Source/Baseline/DriveReview.cpp) runs each controlled input for 174 frames. The exporter saves the near player's mesh profile once and the transforms of its parts, hip and ball every frame. The HTML viewer recreates this geometry with Three.js and its own court lighting. It interpolates the sequence to centre a 60 Hz sample on the simulation hit and uses the logged ball position at that instant, where the ball reverses direction. The films retain Unreal's original frame timing.

### Compare six groundstrokes

Open `Saved/Drives/index.html` from `unreal-prototype`. Compare heights first, select one height to see the entire approach, then switch between court level and behind. Space plays or pauses. Arrow keys step through 60 Hz frames. All six near-player feeds use topspin and about 76% charge. Height labels refer to ball centre in centimetres. The different incoming trajectories also change arrival time and depth.

| Drive | Contact height | Pelvis at load | String rise | Right elbow | Left elbow | Return towards centre |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Forehand low | 62 | 62 | 63 | 150° | free | 50 |
| Forehand middle | 104 | 70 | 58 | 148° | free | 49 |
| Forehand high | 134 | 75 | 35 | 147° | free | 40 |
| Backhand low | 61 | 65 | 60 | 150° | 148° | 48 |
| Backhand middle | 105 | 74 | 50 | 148° | 145° | 47 |
| Backhand high | 130 | 77 | 36 | 147° | 144° | 38 |

Distances are centimetres. Frame zero is the first rendered sample at or after contact. Load is pelvis height at −9, string rise is the vertical displacement from −3 to +3, and recovery is lateral pelvis travel from +17 to +31. The forehands travel about 22 cm forward by +15 and rise 3.7–3.9 cm in recovery. The step-through backhands travel 27–29 cm and rise 2.4 cm. Elbow angles are shoulder–elbow–wrist with 180° straight. At −19 the middle backhand measures 71° right and 85° left. The angles describe the mannequin.

On middle topspin drives the hitting face normal points down about 37°, 2° and 15° on the forehand at −5, contact and +8. The corresponding backhand angles are 25° down, nearly vertical strings at contact and 7° down. The two ankles are about 78 cm apart on the middle forehand and 65 cm on the middle backhand at contact.

In the 18-second continuous replay, watch **6.39–8.58 s**. The near player goes from a wide flat forehand through recovery to a backhand released 130 ms late. The game records a rescued hit. Compare it with the lower backhand at **10.81 s** and the waist-high one at **16.09 s**. The previous, open and adaptive versions produced identical playtest records. The largest interpolated distance from the target string centre was 1.20 cm across the 40 feeds and CPU responses, and 0.59 cm across the 13 rally hits. These checks cover those replays only.

Rebuild from `unreal-prototype` with Unreal 5.9, Python 3.10+ and FFmpeg with libx264. Keep the associated `Saved/Playtests` files. The checker compares their recorded events byte for byte, including sampled player and ball positions. The reruns also check joint jumps, grip placement, support hand, plants, recovery, and the string centre interpolated to the simulation hit between video frames. Flat-foot drift excludes pivots, lifts and resets.

```sh
./launch.command drives court -LegacyPose -AuditOnly
cp Saved/Drives/court/run.log Saved/Drives/baseline.log
./launch.command drives court
./launch.command drives rear
python3 -B Scripts/check_drives.py --render --reference Saved/Drives/baseline.log
./launch.command rallycheck 720p -Continuous -LegacyPose
cp Saved/rallycheck.log Saved/Drives/old-long.log
./launch.command rallycheck 1080p -Continuous -FramesFrom=0 -FramesTo=18.005
python3 -B Scripts/check_drives.py --rally --reference Saved/Drives/old-long.log
```

`--render` also writes `Unreal-court-pair.mp4` and `Unreal-rear-pair.mp4` with both middle shots. `--rally` writes `Rally.mp4`. The standard fixed replay deliberately leaves the seventh ball to test the point reset. `-Continuous` asks the scripted receiver to keep trying. For a quicker check use `./launch.command drives court -AuditOnly` and `python3 -B Scripts/check_drives.py Saved/Drives/court/run.log`. Audit mode refreshes the log only. Keep video files and raw references outside version control.

### How much animation for V1?

Budget by distinct movement problems. Two drive families can cover many heights and charges. The 47 examples include the separate slice path, pressure responses and live rally. On middle balls, the string centre moves as follows over the six-frame contact window.

| Wing | Flat | Topspin | Loop | Slice |
| --- | ---: | ---: | ---: | ---: |
| Forehand | +27 cm | +58 cm | +66 cm | −42 cm |
| Backhand | +19 cm | +50 cm | +59 cm | −42 cm |

Flat carries around 5 cm farther forward at the pelvis and finishes lower. The backhand slice separates the hands by about 148 cm at +17, up from 80 cm. The next useful test is to combine less common spins with pressure arrivals and vary the time available for the next split step. Add a new variant when the landing foot, balance or finish changes visibly. Serves, volleys and overheads need their own families. If enough real movement clips become available, try Motion Matching for the approach and exit, keeping the shot and contact constraint independent. A search can only select steps present in its library.

### Legacy capture audit

Run `./launch.command audit` from `unreal-prototype`, then `python3 Scripts/check_motion.py Saved/Hybrid/audit.log`. The audit checks the solved motion. The launcher also checks the pelvis, feet and hands after Unreal evaluates them. Run `./launch.command rallycheck 1080p` to check both players together.

Run `python3 Scripts/check_motion.py --rally Saved/rallycheck.log` after fixed-step playback to find the largest calf rotation, frame-to-frame change in knee displacement and planted-foot drift. The samples come from the evaluated skeletons, not the input targets. Check the reported frames in motion before deciding which transitions to change.

### Grip and wrist

For the right-handed forehand drive, aim halfway between Eastern and semi-Western. [Tennis Australia](https://www.tennis.com.au/wp-content/uploads/2014/11/Technical-and-Tactical-fundamentals-guidelines_low-res.pdf) describes that range. A [review of forehand mechanics](https://pmc.ncbi.nlm.nih.gov/articles/PMC3761830/) distinguishes the grip from the wrist extension that remains at impact. Let the racket trail the hand before contact without spinning the handle inside the hand.

On the [two-handed backhand](https://www.tennis.com/news/articles/six-steps-to-the-perfect-two-handed-backhand), the right hand sits low and the left takes an Eastern forehand grip above it. The [top hand drives through the ball](https://www.usta.com/en/home/improve/tips-and-instruction/national/improve-your-game--the-driving-force-in-your-two-handed-b.html). Let the left shoulder follow that reach instead of pulling the palm off the racket.

The legacy capture rig estimates the palm normal from the wrist and knuckles. Its forehand target is 22.5° from the string normal, not a 22.5° wrist bend. This is an animation approximation, not a measurement of a player's knuckle placement. The audit checks palm roll and distance to the handle for four frames either side of impact and at impact. Pass a second audit log to `check_motion.py` to compare the legs, hip position and torso turn with an earlier build.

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
