# Physics

## Unreal rally

### Design decisions

The [playtested baseline](playtesting.md#baseline-rally-v2) separates the shot the player wants, the swing they can deliver and the ball that leaves the strings. The player chooses a stroke and direction. The simulation supplies the racket motion needed to attempt it. This keeps four buttons playable while leaving room to improve through footwork, preparation and timing.

| Question | Where to look first | What to preserve |
| --- | --- | --- |
| Could the player reach it? | [Movement](../unreal-prototype/Source/Baseline/Movement.cpp) and [contact planning](../unreal-prototype/Source/Baseline/Practice.cpp) | Project momentum and braking on both wings. Timing the release well cannot put the feet in position. |
| Why did the swing come out that way? | [Swing planning and impact](../unreal-prototype/Source/Baseline/RacketPhysics.cpp) | Estimate a clean swing first. Re-solving for the same landing point after reducing swing speed gave weak drives artificial loft. |
| Why did a block go down the middle? | Swing preparation and aiming in `Practice.cpp` | A compact swing has less control over direction. The neutral aim is a gameplay choice. The collision still decides pace and spin, and a poor strike can go long or hit the net. |
| What should difficulty change? | [Assists](../unreal-prototype/Source/Baseline/ShotAssists.cpp) and [CPU decisions](../unreal-prototype/Source/Baseline/Rally.cpp) | Adjust help with preparation, timing and execution. Both players share the same racket, air and court response. |
| Did it look wrong or fly wrong? | Compare the practice review with [recorded motion](../unreal-prototype/Source/Baseline/RecordedRally.cpp) | The pose follows the simulated impact. Check the racket alignment separately from the ball trajectory. |

Use a reported shot to construct a repeatable test. Change the cause that also explains nearby contacts. Keep net clearance, service-line depth and placement percentages as measurements. Never steer a ball after impact to meet them.

### Flight and contact planning

[Ball.cpp](../unreal-prototype/Source/Baseline/Ball.cpp) uses centimetres, seconds and radians. Positive X points down the court from the human, Y points right and Z points up. The ball advances at 240 Hz. Drag depends on air-relative speed squared. The spin vector sets the direction of lift and decays during flight. At the bounce, friction opposes slip at the bottom of the ball, changing both speed and spin. The pause menu can change the court's friction, bounce and traction, and add wind or altitude.

The ball mass, radius and drag are based on typical tennis balls and [Cross and Lindsey's free-flight measurements](https://twu.tennis-warehouse.com/learning_center/aerodynamics2.php). The lift curve, decay, string response, surface presets and air settings are tuning choices, not measurements of particular courts or equipment.

[Practice.cpp](../unreal-prototype/Source/Baseline/Practice.cpp) projects the incoming ball with the flight integrator. Both wings compete on travel, momentum, available time and height. With a forehand preference, pressing a shot compares both projected stances again using the current footwork and reach limits. The press locks the wing. If the predicted plant still misses, the approach can follow the same bounce up to 117 ms later. Players can retreat to 17.75 m from the net. Release timing is measured against a cue 155 ms before contact. Letting go more than 240 ms ahead of that cue misses. With Hold to rally enabled, keeping the button down requests a compact swing on the last tick. Turning it off requires a release. A player still holding at the planned tick can release while the next ball position is within reach. Contact advances with the ball, and the timing penalty still uses the original cue.

### Racket impact

At release, the planner forecasts the remaining steps to the plant. It estimates the speed and brush of a clean swing at that height and preparation level. The flight solver estimates a trajectory in still air. [RacketPhysics.cpp](../unreal-prototype/Source/Baseline/RacketPhysics.cpp) inverts a centred impact to estimate the racket face and velocity that would produce it. The player may deliver less speed, less brush or a different face angle because of mistiming, movement or poor spacing. A loss of swing speed does not trigger a new trajectory calculation to compensate with extra loft.

The planner compares incoming horizontal speed at contact with the speed of a short swing from the player's stance. As the ball gets faster relative to that swing, a short flat or topspin stroke blends into a compact block. Preparation gives the player more room to drive, and a stretch limits how much of that preparation they can use. Blocks need less space to swing. Timing, balance and spacing determine how much the player can redirect the ball away from the normal rally aim. A wide topspin tap with good control can still produce a short angle.

Both players use the same impact calculation. The ball must meet the elliptical string bed while closing on the racket face. The racket model uses a mass of 0.30 kg, a balance point 18 cm below the string centre and moments of inertia of 120 and 15 kg cm² about the transverse and shaft axes. These are prototype assumptions. For distances `a` along the shaft and `b` across it from the balance point, the inverse mass seen by the ball along the face normal is `1/m + a²/I_transverse + b²/I_shaft`. A strike towards the tip causes more recoil than a strike towards the throat. A strike across the strings twists the racket.

Tangential slip includes the ball's spin. The part of the tangential impulse perpendicular to the lever arm can rotate the racket in the string plane. Grip limits the total tangential impulse. The two impulses determine outgoing velocity and spin. Flight and bounce use only the resulting ball state and court conditions. The recorded pose blends into the simulated racket centre, face and velocity over the final 75 ms when possible.

The model approximates a stroke as a planned meeting on one 240 Hz tick. It does not integrate a free-swinging rigid racket or deform individual strings. A miss outside the strings counts as a missed stroke. The estimated response coefficients and controller mappings need playtesting.

[ShotAssists.cpp](../unreal-prototype/Source/Baseline/ShotAssists.cpp) defines the presets and slider limits. Release correction absorbs a fraction of raw timing error up to 80 ms. The physics constants and the racket dimensions stay fixed. Reach controls how much of a physically bounded stretch the player attempts. Aim margin moves intended wide and deep targets inwards. Holding requests less acceleration and a more central target than a full manual release.

### Choosing the contact

The simulation locates the top of the first bounce from the change in vertical velocity. While the player moves, the planner compares candidate positions with the depth the player is heading for, including braking distance. On high bounces, a sustained retreat can line up a falling ball before the player gets there. Pressing a stroke fixes the intended contact. Later stick movements aim the shot.

The timing cue uses a separate clock. For 50% release correction, within 85 ms of the peak, the green margin is 78 ms on either side. Farther from the peak the margin changes smoothly, reaching 62 ms on the rise and 95 ms on the drop. Other correction settings scale those widths between 65% and 135%. A rising strike redirects more incoming speed and demands a more precise face. A falling ball contributes less pace. Low or shoulder-high contact, poor spacing and movement still affect the result.

Lobs use a lower arc and less topspin than the first rally build. A neutral lob targets 9.02 m past the net. The trajectory and the available space behind the baseline determine which phases are reachable.

### Known limits

- Movement and shot preparation still target a single groundstroke after one bounce. No volleys or overheads yet.
- Net and fence impacts use damped rebounds. There is no deforming net or simulation of the ball rolling over the cord. The boundary planes extend above the visible fences.
- The score updates once the outcome is known. The ball keeps moving during the pause, with a short delay after a fence impact and a timeout for slow balls.

### Scale and visibility

The [ITF rules](https://www.itftennis.com/media/7221/2026-rules-of-tennis-english.pdf) specify a 23.77 m court, 8.23 m wide for singles and 10.97 m for doubles. The California court includes both sets of lines. The net is 91.4 cm high at centre and 107 cm at the posts. A standard Type 2 ball is 6.54–6.86 cm across. The game uses 6.70 cm.

[BallDisplay.cpp](../unreal-prototype/Source/Baseline/BallDisplay.cpp) draws a shaded ball with a recessed seam. It stays regulation size within 16.5 m of the camera and enlarges gradually to 1.54 times its diameter at 36.5 m for visibility. Rotation follows the simulated axis at a slower display rate. On fast balls, a gold trail indicates topspin and blue indicates backspin. The shadow spreads and fades with height.

The adult racket uses [Babolat's published 27-inch specifications](https://babolat.com/gb/pure-drive-gen11-unstrung/100-101552.html) as a size reference: 68.5 cm long, 645 cm² inside the frame, 16 mains and 19 crosses. The head is an ellipse. [Athlete.h](../unreal-prototype/Source/Baseline/Athlete.h) derives the distance from palm to string centre from the grip, frame and head dimensions, so the animation and rendered racket share the same contact point.

### Two players

The receiver advances the ball. [Rally.cpp](../unreal-prototype/Source/Baseline/Rally.cpp) rotates position, velocity, spin and wind by half a turn for the other player. The CPU chooses a target based on the sender’s position and momentum, the incoming ball and the distance it must run. Recovery assistance applies only with a neutral stick.

### Movement

[Movement.cpp](../unreal-prototype/Source/Baseline/Movement.cpp) moves the body. The feet follow that motion. [MovementCheck.cpp](../unreal-prototype/Source/Baseline/MovementCheck.cpp) measures these runs on the standard court.

| | Sharp | Balanced | Human |
| --- | --- | --- | --- |
| Push from rest, cm/s² | 2,180 | 1,670 | 1,250 |
| Top speed, cm/s | 640 | 615 | 590 |
| Seconds to 98% of top speed | 0.48 | 0.69 | 1.19 |
| Travel in 0.5 s, cm | 193 | 152 | 117 |
| Travel in 1 s, cm | 513 | 449 | 361 |
| Stop from sprint, cm | 90 | 122 | 192 |
| Full reversal, seconds | 0.76 | 1.10 | 1.84 |

Play Rally starts on Balanced. Change movement in the pause menu. [Athletics](../unreal-prototype/Source/Baseline/Ball.cpp) also checks whether the opening feed is reachable. Movement presets share the same shot pace model and CPU placement policy.

A standing load allows up to 125 cm of adjustment. Start moving towards the setup before or as you press to continue a longer approach while aiming. With time to spare the player brakes to set up 250 ms early. A late chase can carry through contact. Stick control resumes after a 240 ms plant, with the push rising from 70% to full over another 250 ms.

### Ball stress checks

[StressCheck.cpp](../unreal-prototype/Source/Baseline/StressCheck.cpp) launches 360 balls from 50 to 137 km/h with spin from 3,800 rpm of backspin to 5,700 rpm of topspin. Energy never rises in flight or at a bounce, friction never reverses the slip at the contact point, and the bounce point moves by less than 0.1 cm when the tick lands at a different moment. The target solver integrates in steps of 1/60 s while flight uses 1/240 s, so a slow, heavily spun ball can land up to 7.5 cm from its target.

At 94 km/h, a slice arrives at 10.7° and keeps 80% of its horizontal pace. A flat ball arrives at 15.8° and keeps 71%. Topspin of 2,400 rpm arrives at 20.9°, keeps 78% and rises to 105 cm after the bounce against 66 cm for the flat ball. Lift stops growing once the ball's surface speed reaches about half its air speed, so extra spin beyond that changes the bounce, not the flight.

The same file hits 2,160 returns across all four strokes, three charge levels, five timings, four aims and nine feeds. It checks that well-timed shots usually land in and that flat shots can miss or hit the net. It plays 60 points with a scripted player at each CPU level for each movement setting. See [check_baseline.txt](../unreal-prototype/Scripts/check_baseline.txt) for the current results.

### Performance checks

At `58ec610` the 1080p rally held a 16.67 ms median frame interval on an Apple M6 at 60 frames a second. Uncapped, the same editor build ran at a 6.9 ms median and 8.9 ms at the 95th percentile. These are single runs of the editor build, not a packaged app or a long session. Add `-RealTime` to `recorded film` to time rendered frames. The `Rally pacing` line in `Saved/Recorded/run.log` has the result, though saving each frame slows it down.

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
