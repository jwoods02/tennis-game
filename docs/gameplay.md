# Gameplay

## Unreal practice

See [the Mac controls](../README.md#practise-on-mac). Try the same backhand against flat, topspin and slice feeds before changing the court. Then try a wide ball. Compare holding A while standing still with starting a run and holding A on the way. The latter should let you prepare without stopping. Try reversing direction after contact: the first step should slow the run before you can push back.

Use Y to check how the predicted bounce, contact and foot position differ. The direction of the incoming ball relative to the player determines the wing. B chooses the return spin separately from the machine's incoming spin.

In Unreal, launch with `-Rally -MixFeeds` to vary the opening ball's placement, speed and spin, and use `-RallySeed=380119` to repeat the opening. Add `-CourtPace` to let the CPU and demo player time their runs and recoveries to the incoming ball while you retain full stick control in manual play. Wide balls can still force a sprint, and both players reset to the middle between points.

## Web controls

| Input | Action |
| --- | --- |
| WASD or arrows | Move freely. While holding Space, choose direction and depth instead. Up aims deep. |
| Space | Start play. During an incoming shot, hold to prepare and release to swing. |
| 1 / 2 | Reset to steady or wide ball-machine feeds. |
| 3 | Reset to singles rallies against the CPU. |
| 4 | Reset to net practice with alternating volleys and overheads. |
| Esc or P | Pause or resume. Losing focus also pauses. |

The green band shows when to release. The orange bar shows charge. The ring shows intent, not a guaranteed landing spot. Unchanged aim keys have a 240 ms grace period after contact before they move the player. Changing direction takes effect immediately.

## Building a point

Each rally starts with a neutral feed. Score one point for a winner or an opponent error. There are no serves, games or sets yet.

- **Move, then prepare.** Loading slows the player. Assisted steps help with spacing, but can't rescue a ball on the other side of the court.
- **Separate timing from power.** A short backswing can produce a clean controlled shot. Charging adds pace and narrows the best release window.
- **Earn the winner.** A slow ball sitting up, enough space, a steady direction and good timing unlock a power drive. Holding a direction longer should add conviction, not push the target onto the line.
- **Follow the ball in.** Before the bounce, low contacts produce defensive volleys, comfortable contacts allow a punch and high balls invite an overhead. Leave an unreachable lob early and retreat. The CPU can pass, lob or float a reply under pressure.

Groundstrokes are topspin only. The CPU shares flight and groundstroke calculations, but chooses its own preparation and placement. The player has additional aiming and footwork assistance. The CPU defends the baseline rather than playing a full net game.

The [input and scoring loop](../web-prototype/main.ts), [rally logic](../web-prototype/rally.ts) and [net play](../web-prototype/net.ts) are the current reference.
