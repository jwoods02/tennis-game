export const base = 11.885,
  side = 4.115,
  dt = 1 / 120
export const clamp = (v: number, min: number, max: number) =>
  Math.min(max, Math.max(min, v))
export type Point = { x: number; y: number; z: number }
export type Stroke = 'Topspin' | 'Flat' | 'Slice'
export const strokes = {
  Topspin: { speed: 27, spin: 235 },
  Flat: { speed: 30, spin: 45 },
  Slice: { speed: 22, spin: -95 },
}
const drag = 0.28,
  gravity = 9.81,
  radius = 0.034
// Integrate linear air resistance and vertical Magnus force (spin in rad/s).
function flight(time: number) {
  const decay = Math.exp(-drag * time)
  const travel = (1 - decay) / drag
  return {
    decay,
    travel,
    drop: (gravity * (time - travel)) / drag,
    curve: (travel - time * decay) / drag,
  }
}
const frame = flight(dt)
export function launch(
  p: Point,
  x: number,
  z: number,
  stroke: Stroke,
  speed = strokes[stroke].speed,
) {
  const travel = Math.hypot(x - p.x, z - p.z) / speed
  const t = -Math.log1p(-drag * travel) / drag
  const { drop, curve } = flight(t)
  const spin = strokes[stroke].spin
  return {
    ...p,
    vx: (x - p.x) / travel,
    vz: (z - p.z) / travel,
    vy: (drop + 0.001 * spin * speed * curve + radius - p.y) / travel,
    spin,
    bounces: 0,
  }
}
export type Ball = ReturnType<typeof launch>
export function step(b: Ball) {
  const before = b.z
  const magnus = 0.001 * b.spin * Math.hypot(b.vx, b.vz)
  b.x += b.vx * frame.travel
  b.z += b.vz * frame.travel
  b.y += b.vy * frame.travel - frame.drop - magnus * frame.curve
  b.vx *= frame.decay
  b.vz *= frame.decay
  b.vy = (b.vy - magnus * dt) * frame.decay - gravity * frame.travel
  if (
    before * b.z <= 0 &&
    before !== 0 &&
    Math.abs(b.x) < 5.04 &&
    b.y < 0.948 + 0.156 * (b.x / 5) ** 2
  )
    return 'net'
  if (b.y <= 0.034 && b.vy < 0) {
    b.y = 0.034
    const speed = Math.hypot(b.vx, b.vz)
    const slip = clamp(1 - (radius * b.spin) / speed, 0, 1.6)
    const friction = 0.23 - 0.065 * clamp((b.spin - 90) / 145, 0, 1)
    const skid = 1 - friction * slip
    b.vy *= -clamp(0.77 + 0.009 * b.vy + 0.00017 * b.spin, 0.55, 0.8)
    b.vx *= skid
    b.vz *= skid
    b.spin += (friction * slip * speed) / radius
    b.bounces++
    return 'bounce'
  }
}
export function feed(x: number) {
  return launch({ x: 0, y: 1.2, z: -11 }, x * 0.84, 6.6, 'Flat', 18.3)
}
export function intercept(ball: Ball, z: number) {
  const b = { ...ball }
  const direction = Math.sign(b.vz)
  for (let i = 0; i < 360; i++) {
    const distance = z - b.z
    if (distance * direction <= 0)
      return { time: i * dt + distance / b.vz, ball: b }
    if (step(b) === 'net' || b.bounces >= 2) break
  }
  return { time: Infinity, ball: b }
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
      Math.hypot(width - x, depth + z) / (stroke === 'Flat' ? 0.72 : 0.82),
    ),
  }
}
