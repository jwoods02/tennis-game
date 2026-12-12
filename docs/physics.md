# Physics

## Unreal groundstroke drill

[Ball.cpp](../unreal-prototype/Source/Baseline/Ball.cpp) uses centimetres, seconds and radians. Positive X points down the court from the human, Y points right and Z points up. The ball advances at 240 Hz. Drag depends on air-relative speed squared. The spin vector sets the direction of lift and decays during flight. At the bounce, friction opposes slip at the bottom of the ball, changing both speed and spin. The surface separately controls vertical rebound and player traction.

The ball mass, radius and drag are based on typical tennis balls and [Cross and Lindsey's free-flight measurements](https://twu.tennis-warehouse.com/learning_center/aerodynamics2.php). The lift curve, decay, string response, surface presets and air settings are tuning choices, not measurements of particular courts or equipment. The drill doesn't model ball wear, temperature, humidity, rain or time of day.

[Practice.cpp](../unreal-prototype/Source/Baseline/Practice.cpp) runs a copy of the same ball once per feed. It samples post-bounce positions for height, time, depth and travel required. Pressing A commits to a contact. The machine can soften or change the depth of an infeasible feed. A valid contact height does not guarantee the player can reach it. A player who starts too far away must move first.

The return is assisted. Timing, balance, movement, contact height and incoming velocity affect the shot. The game estimates racket speed and solves for a launch angle toward the requested target in still air. It then applies incoming slip, residual spin and wind. It doesn't simulate a string bed or use a mesh collision to decide contact.

### Ball visibility

[BallDisplay.cpp](../unreal-prototype/Source/Baseline/BallDisplay.cpp) draws a shaded ball at the projected centre of the simulated ball. Its screen diameter stays fixed at a given window size so the far end of the court remains readable. The seam is a visual cue, not a spin indicator. A soft shadow beneath the ball spreads and fades with height. Neither image changes the 3.35 cm radius used for bounces, line calls or contact.

## Unreal rallies

The receiver advances the ball. [Rally.cpp](../unreal-prototype/Source/Baseline/Rally.cpp) rotates position, velocity, spin and wind by half a turn for the other player. Both players plan a contact after one bounce. The planner considers both wings, the player's momentum and the distance they can cover before impact. Only the CPU chases and recovers automatically. For the human player, the solver compares the final step with normal braking and limits the extra movement to 56 cm.

Rallies use a wider reach and timing window than the drill. The game blends incoming pace and racket speed with a target speed for the chosen stroke. For a low pickup, it tests the first part of the flight and can reduce speed to clear the net. This is shot assistance, not a change to gravity or the bounce. The CPU uses flat shots, topspin and slice. It doesn't lob in baseline rallies.

### Performance checks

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
