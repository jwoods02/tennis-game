# Physics

## Unreal rally

[Ball.cpp](../unreal-prototype/Source/Baseline/Ball.cpp) uses centimetres, seconds and radians. Positive X points down the court from the human, Y points right and Z points up. The ball advances at 240 Hz. Drag depends on air-relative speed squared. The spin vector sets the direction of lift and decays during flight. At the bounce, friction opposes slip at the bottom of the ball, changing both speed and spin. The pause menu can change the court's friction, bounce and traction, and add wind or altitude.

The ball mass, radius and drag are based on typical tennis balls and [Cross and Lindsey's free-flight measurements](https://twu.tennis-warehouse.com/learning_center/aerodynamics2.php). The lift curve, decay, string response, surface presets and air settings are tuning choices, not measurements of particular courts or equipment.

[Practice.cpp](../unreal-prototype/Source/Baseline/Practice.cpp) runs a copy of the same ball to plan one contact after the bounce. Both wings, the player's momentum and the distance they can cover all count. Holding A commits to that contact. At the planned instant the game checks timing and reach, then solves for a launch angle towards the target. Planned swing speed and lift set the pace and spin. Timing, balance, spacing and contact height reduce them. For a low pickup it can trade pace for net clearance. The strings are fitted to the contact by the animation. A rendered intersection alone cannot trigger a hit.

### Known limits

- The plan picks one instant, often while a high ball is still rising. Contact is never planned more than 1.5 m behind the baseline, so a heavy loop can't be left to drop.
- A release more than 160 ms out misses completely.
- The ball stops at the second bounce, an out call or the net. The fence and net don't stop it.
- A full-power flat shot carries 966 rpm against 2,115 for topspin, so the two are more alike than they should be.
- Every release in the green lands in.

### Scale and visibility

The [ITF rules](https://www.itftennis.com/media/7221/2026-rules-of-tennis-english.pdf) specify a 23.77 m court, 8.23 m wide for singles and 10.97 m for doubles. The California court includes both sets of lines. The net is 91.4 cm high at centre and 107 cm at the posts. A standard Type 2 ball is 6.54–6.86 cm across. The game uses 6.70 cm.

[BallDisplay.cpp](../unreal-prototype/Source/Baseline/BallDisplay.cpp) projects the regulation ball, then adds a visibility adjustment to the image only. At 1080p, a 3 px ball appears about 6 px across and an 8 px ball about 10 px. This preserves perspective without losing the ball at the far baseline. The white seam is a visual cue, not a spin indicator. The shadow uses the scale at court level and spreads and fades with height.

The adult racket uses [Babolat's published 27-inch specifications](https://babolat.com/gb/pure-drive-gen11-unstrung/100-101552.html) as a size reference: 68.5 cm long, 645 cm² inside the frame, 16 mains and 19 crosses. The head is an ellipse. [Athlete.h](../unreal-prototype/Source/Baseline/Athlete.h) derives the distance from palm to string centre from the grip, frame and head dimensions, so the animation and rendered racket share the same contact point.

### Two players

The receiver advances the ball. [Rally.cpp](../unreal-prototype/Source/Baseline/Rally.cpp) rotates position, velocity, spin and wind by half a turn for the other player. Only the CPU chases and recovers automatically. The human's help is limited to 56 cm over the final 380 ms.

### Movement

[Movement.cpp](../unreal-prototype/Source/Baseline/Movement.cpp) moves the body. The feet are [drawn from that motion](animation.md#unreal-rally) and never slow it. [MovementCheck.cpp](../unreal-prototype/Source/Baseline/MovementCheck.cpp) fails if the body's position stops matching its velocity or these figures drift.

| | Sharp | Human |
| --- | --- | --- |
| Push from rest | 2,180 cm/s², falling to 680 at a sprint | 1,250 cm/s², falling to 100 |
| Top speed | 640 cm/s, 98% of it after 0.48 s | 590 cm/s, 98% of it after 1.19 s |
| Ground covered | 193 cm in 0.5 s, 513 cm in 1 s | 117 cm in 0.5 s, 361 cm in 1 s |
| Stop from top speed | 90 cm in 0.29 s | 192 cm in 0.66 s |
| Full reversal | 0.76 s | 1.84 s |

Sharp is the rally as it has played until now. Human is an experiment for the [animation plan](animation-plan.md#step-1-human-movement-mode), chosen in the pause menu or with `-HumanMovement`. Its braking and top speed follow match tracking of professionals, and its first steps follow sprint tests. With time in hand a Human player times the run to arrive at contact still moving at up to 80 cm/s. Every shot leaves the racket 8% slower and the CPU aims 10% narrower, to give the time back. [Athletics](../unreal-prototype/Source/Baseline/Ball.cpp) holds both sets of figures.

`check` holds most of the Sharp figures within about 4% and reports the Human ones. They are gameplay tuning, not measurements of athletes. A 2,180 cm/s² first step is about twice a sprinter's start, by my estimate rather than a cited figure. The rally needs it because the median shot in James's logs left 1.18 s to cover 2.9 m. Change the figures with a playtest, then update the test.

When the player holds A with time in hand, the run slows at one steady rate that ends at the setup point at least 250 ms before contact. Without that time it holds speed and brakes at 2,250 cm/s² as late as it can. The first 250 ms of push after the 240 ms plant rises from 70% to full strength.

The simulation steps 240 times a second. The player, ball and camera are drawn at the time left over after the last whole step, so motion stays even when a frame isn't a whole number of steps. The camera follows 38% of the player's sideways position through a critically damped spring.

### Ball stress checks

[StressCheck.cpp](../unreal-prototype/Source/Baseline/StressCheck.cpp) launches 360 balls from 50 to 137 km/h with spin from 3,800 rpm of backspin to 5,700 rpm of topspin. Energy never rises in flight or at a bounce, friction never reverses the slip at the contact point, and the bounce point moves by less than 0.1 cm when the tick lands at a different moment. The target solver integrates in steps of 1/60 s while flight uses 1/240 s, so a slow, heavily spun ball can land up to 7.5 cm from its target.

At 94 km/h, a slice arrives at 10.7° and keeps 80% of its horizontal pace. A flat ball arrives at 15.8° and keeps 71%. Topspin of 2,400 rpm arrives at 20.9°, keeps 78% and rises to 105 cm after the bounce against 66 cm for the flat ball. Lift stops growing once the ball's surface speed reaches about half its air speed, so extra spin beyond that changes the bounce, not the flight.

The same file hits 2,160 returns across every stroke, charge, aim and feed. Every release inside the green window landed in, including at full width. Across all timings 90–94% landed in. It then plays 60 points by hand at each CPU level with a scripted stand-in, which won 40 on Club and 18 on Competitive. [check_baseline.txt](../unreal-prototype/Scripts/check_baseline.txt) has the full results.

### Performance checks

At `58ec610` the 1080p rally held a 16.67 ms median frame interval on an Apple M6 at 60 frames a second. Uncapped, the same editor build ran at a 6.9 ms median and 8.9 ms at the 95th percentile. These are single runs of the editor build, not a packaged app or a long session. Add `-RealTime` to `rallycheck film` to time rendered frames. The `Rally pacing` line in `Saved/Rally/run.log` has the result, though saving each frame slows it down.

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
