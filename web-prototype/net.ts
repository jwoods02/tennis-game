import { clamp, intercept, launch, type Ball } from './court.ts'

export const netLimit = 1.45
export function netFeed(index: number) {
  const side = index % 2 ? -1 : 1
  const speed = [22, 18, 25, 19][index % 4]
  return launch({ x: 0, y: 1.2, z: -11 }, side * 1.25, 9, 'Flat', speed)
}

export function volleyTarget(ax: number, az: number) {
  return { x: 3.38 * ax, z: -8.1 + az * 2.65 }
}

export function volley(
  ball: Ball,
  playerX: number,
  ax: number,
  az: number,
  charge: number,
  timing: number,
) {
  const gap = ball.x - playerX
  const overhead = ball.y > 1.85
  const reach = clamp((Math.abs(gap) - 1) / 0.53, 0, 1)
  const low = clamp((1.17 - ball.y) / 0.85, 0, 1)
  const error = clamp((Math.abs(timing) - 0.055) / 0.105, 0, 1)
  const pressure = clamp(low + reach * 0.7 + error * 0.68, 0, 1)
  const defensive = pressure > 0.43
  const feedback = overhead
    ? 'Overhead'
    : defensive
      ? 'Defensive volley'
      : 'Punch volley'
  const target = volleyTarget(ax, az)
  const width =
    target.x * (1 - 0.45 * pressure) +
    Math.sign(timing * gap) * error ** 2 * 1.5
  const depth = target.z + pressure * 1.1
  const distance = Math.hypot(width - ball.x, depth - ball.z)
  const drive = overhead ? 28 + charge * 10 : 18 + charge * 7
  let pace = drive * (1 - pressure * 0.36)
  // Open the racket face below net height, trading pace for clearance.
  const lift = () =>
    launch(ball, width, depth, overhead ? 'Flat' : 'Slice', pace)
  let reply = lift()
  while (pace > distance / 1.16 && !Number.isFinite(intercept(reply, 0).time)) {
    pace *= 0.93
    reply = lift()
  }
  return {
    ball: reply,
    pace,
    feedback,
    contact: {
      height: ball.y,
      verticalSpeed: ball.vy,
      incomingKmh: Math.hypot(ball.vx, ball.vz) * 3.6,
      difficulty: pressure,
      width,
      depth,
      attack: overhead ? 1 - pressure : 0,
    },
  }
}

export function beatApproach(
  ball: Ball,
  side: number,
  choice: number,
  pressure: number,
  placement: number,
) {
  const lob = choice < 0.24 && pressure < 0.55
  const forced = pressure > 0.55
  const feedback = lob ? 'Lob' : forced ? 'Floater' : 'Passing shot'
  const x = side * (lob ? 1.85 : forced ? 1.05 : 3.52) + placement * 0.35
  const z = lob ? 10.75 : forced ? 8.3 : 8.85 + placement
  const distance = Math.hypot(x - ball.x, z - ball.z)
  const pace = distance / (lob ? 1.36 : forced ? 1.02 : 0.8 + pressure * 0.13)
  const reply = launch(ball, x, z, 'Flat', pace)
  return {
    ball: reply,
    feedback,
    contact: { height: ball.y, width: x, depth: z },
  }
}
