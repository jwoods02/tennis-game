export const base = 11.885,
  side = 4.115,
  dt = 1 / 120
export const clamp = (v: number, min: number, max: number) =>
  Math.min(max, Math.max(min, v))
export type Point = { x: number; y: number; z: number }
export type Stroke = 'Topspin' | 'Flat' | 'Slice'
export const strokes = {
  Topspin: { speed: 23, gravity: 15, skid: 0.86 },
  Flat: { speed: 27, gravity: 11, skid: 0.79 },
  Slice: { speed: 19, gravity: 8, skid: 0.66 },
}
export function launch(
  p: Point,
  x: number,
  z: number,
  stroke: Stroke,
  speed = strokes[stroke].speed,
) {
  const t = Math.hypot(x - p.x, z - p.z) / speed
  const { gravity, skid } = strokes[stroke]
  return {
    ...p,
    vx: (x - p.x) / t,
    vz: (z - p.z) / t,
    vy: (gravity * t) / 2 - (p.y - 0.034) / t,
    gravity,
    skid,
    bounces: 0,
  }
}
export type Ball = ReturnType<typeof launch>
export function step(b: Ball) {
  const before = b.z
  b.x += b.vx * dt
  b.z += b.vz * dt
  b.y += (b.vy - (b.gravity * dt) / 2) * dt
  b.vy -= b.gravity * dt
  if (
    before * b.z <= 0 &&
    before !== 0 &&
    Math.abs(b.x) < 5.04 &&
    b.y < 0.948 + 0.156 * (b.x / 5) ** 2
  )
    return 'net'
  if (b.y <= 0.034 && b.vy < 0) {
    b.y = 0.034
    b.vy *= -(b.skid < 0.7 ? 0.53 : 0.74)
    b.vx *= b.skid
    b.vz *= b.skid
    b.gravity = 9.81
    b.bounces++
    return 'bounce'
  }
}
export function feed(x: number) {
  return launch({ x: 0, y: 1.2, z: -11 }, x * 0.84, 6.6, 'Flat', 15)
}
export function target(
  x: number,
  z: number,
  aimX: number,
  aimZ: number,
  stroke: Stroke,
) {
  // A flat drive from inside the court needs less pace to clear the tape.
  const depth = 9 - aimZ * 2.45
  const width = aimX * 3.78
  return {
    x: width,
    z: -depth,
    speed: Math.min(
      strokes[stroke].speed,
      Math.hypot(width - x, depth + z) / (stroke === 'Flat' ? 0.81 : 0.94),
    ),
  }
}
