# Physics

The web simulation uses metres and seconds. The net is at `z = 0`, the human is on positive z, and y is height. A singles sideline is 4.115 m from centre and the baseline is 11.885 m from the net.

## Ball flight

[court.ts](../web-prototype/court.ts) advances at 120 fixed steps per simulated second. `launch` solves for a vertical velocity that lands the ball at a target given its horizontal pace. `step` applies gravity, linear drag and a vertical spin force that varies with horizontal speed. On impact, slip between the spinning ball and the court changes forward speed and spin. Topspin loses less forward speed than a flat ball.

`intercept` steps a copy of the same ball to predict contact. Use that prediction for timing and animation rather than a second approximation. The model is tuned for play. It doesn't simulate a racket collision, a full three-axis spin vector or different court surfaces.

## Contact and movement

[rally.ts](../web-prototype/rally.ts) uses ball height, vertical velocity and incoming pace to judge the strike zone. A rapidly rising ball at knee height should produce a higher, slower, more central reply. Moving back to let the same ball rise can restore the attack. Depth alone isn't a penalty.

Movement has separate acceleration, braking and reversal rates. `setupDepth` samples reachable contact positions while loading. It preserves a playable volley rather than always seeking a bounce. [net.ts](../web-prototype/net.ts) handles the different flight needed to clear the tape from close range.

## Comparing engines

Pin a reference commit and reuse the same inputs. Compare contact time, net clearance, bounce position, post-bounce speed and the point outcome. Include low digs, sitters, passes and overheads. The [simulation tests](../web-prototype/test.mjs) are the starting cases. Record intentional tuning changes separately from differences caused by the port.
