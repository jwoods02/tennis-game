# Gameplay

## Unreal rally

See [Mac controls](../README.md#rally-against-the-cpu-on-mac). Follow the white bounce ring. Move towards the coloured setup ring and choose a stroke as soon as the forehand or backhand looks reachable. Hold to build power and aim at the far ring. Release when the timing marker enters green. Try the following patterns.

- Tap B in green with the stick across court. Look for a short bounce inside the service line, then drive A into the space you opened. Holding B longer sends it deeper.
- When the ball crowds you, try X for a low skidding return. Compare this with the pace and risk of loading A in the same space.
- On the run, try Y to buy recovery time. Use the stick to brake and push back after the plant.

The CPU can attack space, hit behind a recovering player, play at the body, change direction or buy time with a lob. A net ball falls on the hitter’s side. Winners and misses play out towards the fence. D-pad up or G adds trajectory guides.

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
