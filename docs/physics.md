# Physics

## Unreal rally

The rally simulates the ball in three dimensions at 240 Hz. [BallDisplay.cpp](../unreal-prototype/Source/Baseline/BallDisplay.cpp) draws it on the HUD. [Rally.cpp](../unreal-prototype/Source/Baseline/Rally.cpp) can end the point on a miss before the ball reaches the fence. The current result state does not provide continuous flight into a physical backstop.

[Practice.cpp](../unreal-prototype/Source/Baseline/Practice.cpp) predicts a post-bounce contact and checks timing and reach. The animation fits the strings to that target. With `-MixFeeds`, the planned swing speed and lift feed into the return calculation. A rendered intersection alone cannot trigger a hit. During a hold the stick aims, momentum carries the run and positioning assistance is capped at 56 cm over the final 380 ms. See the [playtest cases](playtesting.md#next-pass) for remaining limitations.

## Unreal groundstroke drill

[Ball.cpp](../unreal-prototype/Source/Baseline/Ball.cpp) uses centimetres, seconds and radians. Positive X points down the court from the human, Y points right and Z points up. The ball advances at 240 Hz. Drag depends on air-relative speed squared. The spin vector sets the direction of lift and decays during flight. At the bounce, friction opposes slip at the bottom of the ball, changing both speed and spin. The surface separately controls vertical rebound and player traction.

The ball mass, radius and drag are based on typical tennis balls and [Cross and Lindsey's free-flight measurements](https://twu.tennis-warehouse.com/learning_center/aerodynamics2.php). The lift curve, decay, string response, surface presets and air settings are tuning choices, not measurements of particular courts or equipment. The drill doesn't model ball wear, temperature, humidity, rain or time of day.

[Practice.cpp](../unreal-prototype/Source/Baseline/Practice.cpp) runs a copy of the same ball once per feed. It samples post-bounce positions for height, time, depth and travel required. Pressing A commits to a contact. The machine can soften or change the depth of an infeasible feed. A valid contact height does not guarantee the player can reach it. A player who starts too far away must move first.

The return is assisted. Timing, balance, movement, contact height and incoming velocity affect the shot. The game estimates racket speed and solves for a launch angle toward the requested target in still air. It then applies incoming slip, residual spin and wind. It doesn't simulate a string bed or use a mesh collision to decide contact.

### Scale and visibility

The [ITF rules](https://www.itftennis.com/media/7221/2026-rules-of-tennis-english.pdf) specify a 23.77 m court, 8.23 m wide for singles and 10.97 m for doubles. The California court includes both sets of lines. The net is 91.4 cm high at centre and 107 cm at the posts. A standard Type 2 ball is 6.54–6.86 cm across. The game uses 6.70 cm.

[BallDisplay.cpp](../unreal-prototype/Source/Baseline/BallDisplay.cpp) projects the regulation ball, then adds a visibility adjustment to the image only. At 1080p, a 3 px ball appears about 6 px across and an 8 px ball about 10 px. This preserves perspective without losing the ball at the far baseline. The white seam is a visual cue, not a spin indicator. The shadow uses the scale at court level and spreads and fades with height.

The adult racket uses [Babolat's published 27-inch specifications](https://babolat.com/gb/pure-drive-gen11-unstrung/100-101552.html) as a size reference: 68.5 cm long, 645 cm² inside the frame, 16 mains and 19 crosses. The head is an ellipse. [Athlete.h](../unreal-prototype/Source/Baseline/Athlete.h) derives the distance from palm to string centre from the grip, frame and head dimensions, so the animation and rendered racket share the same contact point.

## Unreal rallies

The receiver advances the ball. [Rally.cpp](../unreal-prototype/Source/Baseline/Rally.cpp) rotates position, velocity, spin and wind by half a turn for the other player. Both players plan a contact after one bounce. The planner considers both wings, the player's momentum and the distance they can cover before impact. Only the CPU chases and recovers automatically. For the human player, the solver compares the final step with normal braking and limits the extra movement to 56 cm.

Rallies use a wider reach and timing window than the drill. The game blends incoming pace and racket speed with a target speed for the chosen stroke. For a low pickup, it tests the first part of the flight and can reduce speed to clear the net. This is shot assistance, not a change to gravity or the bounce. The CPU uses flat shots, topspin and slice. It doesn't lob in baseline rallies.

### Movement

[Footwork.cpp](../unreal-prototype/Source/Baseline/Footwork.cpp) moves the body first and draws the feet from that motion. The feet never move or slow the body. A support foot left more than 52 cm behind lifts, so a sprint has a flight phase. [MovementCheck.cpp](../unreal-prototype/Source/Baseline/MovementCheck.cpp) fails if the body's position stops matching its velocity, if a planted foot slides, or if the first step covers different ground depending on which foot leads.

| | Rally | Drill |
| --- | --- | --- |
| Push from rest | 2,180 cm/s², falling to 680 at a sprint | 1,000 cm/s², falling to 653 |
| Top speed | 640 cm/s, 98% of it after 0.48 s | 545 cm/s, 98% of it after 0.65 s |
| Ground covered | 193 cm in 0.5 s, 513 cm in 1 s | 114 cm in 0.5 s, 377 cm in 1 s |
| Stop from top speed | 90 cm in 0.29 s | 162 cm in 0.60 s |
| Full reversal | 0.76 s | Not measured |

`check` holds the rally and drill figures within about 4%. They are gameplay tuning, not measurements of athletes. A 2,180 cm/s² first step is about twice a sprinter's start, by my estimate rather than a cited figure. The rally needs it because the median shot in James's logs left 1.18 s to cover 2.9 m. Change the figures with a playtest, then update the test.

At a sprint the feet land 5.3 times a second and both are off the ground for 22% of the time. The chest leans about 7 cm into a push and sits back under braking, and the hips sink under load. These are drawn from the simulated acceleration. They don't change where the player goes.

When the player holds A with time in hand, the run slows at one steady rate that ends at the setup point at least 250 ms before contact. Without that time it holds speed and brakes at 2,250 cm/s² as late as it can. The first 250 ms of push after the 240 ms plant rises from 70% to full strength.

The simulation steps 240 times a second. The player, ball and camera are drawn at the time left over after the last whole step, so motion stays even when a frame isn't a whole number of steps. The camera follows 38% of the player's sideways position through a critically damped spring.

### Ball stress checks

[StressCheck.cpp](../unreal-prototype/Source/Baseline/StressCheck.cpp) launches 360 balls from 50 to 137 km/h with spin from 3,800 rpm of backspin to 5,700 rpm of topspin. Energy never rises in flight or at a bounce, friction never reverses the slip at the contact point, and the bounce point moves by less than 0.1 cm when the tick lands at a different moment. The target solver integrates in steps of 1/60 s while flight uses 1/240 s, so a slow, heavily spun ball can land up to 7.5 cm from its target.

At 94 km/h, a slice arrives at 10.7° and keeps 80% of its horizontal pace. A flat ball arrives at 15.8° and keeps 71%. Topspin of 2,400 rpm arrives at 20.9°, keeps 78% and rises to 105 cm after the bounce against 66 cm for the flat ball. Lift stops growing once the ball's surface speed reaches about half its air speed, so extra spin beyond that changes the bounce, not the flight.

The same file hits 2,160 returns across every stroke, charge, aim and feed. A release inside the green window landed in every time, including at full width. Only releases 150 ms out with a full-width aim went out. See the [roadmap](roadmap.md#decide-before-adding-more-realism) for what that means for risk.

### Performance checks

`./unreal-prototype/launch.command rallycheck 1080p -RealTime` reported a 16.67 ms median frame interval on an Apple M6 at 60 frames a second, with four simulation steps in 1,032 of 1,043 frames. Uncapped, the same editor build ran the 1080p rally at a 6.9 ms median and 8.9 ms at the 95th percentile. At that rate 1,575 frames ran two simulation steps and 795 ran one, which is why the player and ball are drawn between steps. These are single runs of the editor build, not a packaged app or a long session.

Run a packaged Mac development build with `-BaselineCheck -NoPracticeShots -windowed -ResX=1280 -ResY=720 -stdout -FullStdOutLogOutput`. Check `Practice simulation: passed` and `Baseline check: 2/2 in` before using the `Drill profile` lines. Each scripted frame simulates four ticks. Simulation time includes input-independent game updates and impact effects. Pose time includes CPU mesh submission, not GPU rendering. The frame interval is the engine's delta, not display latency.

For an iPhone test, use a physical device with the mobile renderer, repeat the drill under sustained play and check frame pacing, memory and thermal throttling. The Mac test does not establish a mobile frame rate.

## Web reference

The web simulation uses metres and seconds. The net is at `z = 0`, the human is on positive z, and y is height. A singles sideline is 4.115 m from centre and the baseline is 11.885 m from the net.

### Ball flight

[court.ts](../web-prototype/court.ts) advances at 120 fixed steps per simulated second. `launch` solves for a vertical velocity that lands the ball at a target given its horizontal pace. `step` applies gravity, linear drag and a vertical spin force that varies with horizontal speed. On impact, slip between the spinning ball and the court changes forward speed and spin. Topspin loses less forward speed than a flat ball.

`intercept` steps a copy of the same ball to predict contact. Use that prediction for timing and animation rather than a second approximation. The model is tuned for play. It doesn't simulate a racket collision, a full three-axis spin vector or different court surfaces.

### Contact and movement

[rally.ts](../web-prototype/rally.ts) uses ball height, vertical velocity and incoming pace to judge the strike zone. A rapidly rising ball at knee height should produce a higher, slower, more central reply. Moving back to let the same ball rise can restore the attack. Depth alone isn't a penalty.

Movement has separate acceleration, braking and reversal rates. `setupDepth` samples reachable contact positions while loading. It preserves a playable volley rather than always seeking a bounce. [net.ts](../web-prototype/net.ts) handles the different flight needed to clear the tape from close range.

## Comparing engines

Pin a reference commit and reuse the same inputs. Compare contact time, net clearance, bounce position, post-bounce speed and the point outcome. Include low digs, sitters, passes and overheads. The [simulation tests](../web-prototype/test.mjs) are the starting cases. Record intentional tuning changes separately from differences caused by the port.
