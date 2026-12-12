import {
  clamp,
  dt,
  intercept,
  launch,
  step,
  target,
  type Ball,
} from './court.ts'

export function accelerate(vx: number, vz: number, dx: number, dz: number) {
  const speed = 6.4 / Math.max(1, Math.hypot(dx, dz))
  const changeX = dx * speed - vx,
    changeZ = dz * speed - vz
  const reversing = vx * dx + vz * dz < 0
  const force = reversing ? 17 : dx || dz ? 22 : 30
  const fraction = Math.min(1, (force * dt) / Math.hypot(changeX, changeZ))
  return { vx: vx + changeX * fraction, vz: vz + changeZ * fraction }
}
export const windowSize = (charge: number) => 0.078 - 0.034 * charge
export function strike(
  ball: Ball,
  playerX: number,
  ax: number,
  az: number,
  charge: number,
  timing: number,
) {
  const facing = Math.sign(ball.vz)
  const gap = ball.x - playerX
  const shot = target(ball.x, ball.z * facing, ax, az, 'Topspin')
  const stretch = clamp((Math.abs(gap) - 1.08) / 0.45, 0, 1)
  const cramped = clamp((0.62 - Math.abs(gap)) / 0.62, 0, 1)
  const green = windowSize(charge)
  const error =
    Math.sign(timing) * clamp((Math.abs(timing) - green) / (0.16 - green), 0, 1)
  const penalty = clamp(
    0.45 * stretch + 0.38 * cramped + 0.55 * Math.abs(error),
    0,
    1,
  )
  const drift =
    Math.sign(gap) *
    (error * (0.95 + 1.55 * charge) + stretch * 0.65 - cramped * 0.5)
  const feedback =
    error !== 0
      ? timing < 0
        ? 'Early'
        : 'Late'
      : stretch > 0.45
        ? 'Stretched'
        : cramped > 0.55
          ? 'Jammed'
          : 'Clean'
  const pace = shot.speed * (0.77 + 0.28 * charge) * (1 - 0.14 * penalty)
  return {
    feedback,
    pace,
    ball: launch(
      ball,
      shot.x + drift,
      (shot.z + penalty * 3) * facing,
      'Topspin',
      pace,
    ),
  }
}

export class Opponent {
  x = 0
  z = -12.25
  vx = 0
  vz = 0
  walk = 0
  reach = 1
  height = 1.2
  prep = 0
  hitAge = 2
  private destination = 0
  private depth = -12.25
  private remaining = Infinity
  private reaction = 0
  private load = 0
  private recovery = 0
  private heading = 1
  private jitter = 0

  read(ball: Ball, random = Math.random) {
    const bounce = { ...ball }
    for (let i = 0; i < 360; i++) if (step(bounce)) break
    this.depth = clamp(bounce.z - 3.45, -13.1, -9)
    const hit = intercept(ball, this.depth + 0.55)
    this.remaining = hit.time
    this.reaction = 0.21 + random() * 0.11
    this.load = 0
    this.heading = Math.sign(hit.ball.x - this.x) || 1
    this.destination = clamp(hit.ball.x - this.heading * 0.94, -6, 6)
    this.jitter = random() * 2 - 1
  }

  update(ball: Ball, chasing: boolean, humanX: number, humanVx: number) {
    this.hitAge += dt
    this.reaction -= dt
    this.remaining -= dt
    const pursuing = chasing && this.reaction <= 0
    const dx = (pursuing ? this.destination : this.recovery) - this.x
    const dz = (pursuing ? this.depth : -12.25) - this.z
    const distance = Math.hypot(dx, dz)
    if (pursuing && distance < 0.55 && this.remaining < 0.85) this.load += dt
    const planted = (pursuing && this.load > 0) || this.hitAge < 0.22
    const scale = planted ? 0 : (pursuing ? 1 : 0.68) / Math.max(0.75, distance)
    const velocity = accelerate(this.vx, this.vz, dx * scale, dz * scale)
    this.vx = velocity.vx
    this.vz = velocity.vz
    this.x = clamp(this.x + dt * this.vx, -6, 6)
    this.z = clamp(this.z + dt * this.vz, -13.1, -8.5)
    this.walk += Math.hypot(this.vx, this.vz) * dt * 3
    this.prep = clamp(this.prep + (pursuing ? dt * 3 : -dt * 3), 0, 1)
    if (!pursuing) return
    const gap = ball.x - this.x
    this.reach = -this.heading * clamp(Math.abs(gap), 0.6, 1.53)
    this.height = clamp(ball.y, 0.55, 1.65)
    if (ball.z > this.z + 0.55 || !ball.bounces) return
    if (Math.abs(gap) > 1.53 || ball.y > 1.85 || ball.z < this.z - 0.18)
      return 'miss'
    const pressure = clamp(
      1 - this.load / 0.4 + Math.max(0, Math.abs(gap) - 1),
      0,
      1,
    )
    const direction =
      Math.sign(-humanX - 0.32 * humanVx + this.jitter * 1.4) || 1
    const width =
      direction * (0.69 + 0.24 * Math.abs(this.jitter) - 0.39 * pressure)
    const depth = clamp(-0.38 + this.jitter * 0.44 + pressure * 0.55, -1, 1)
    const timing = this.jitter * (0.065 + 0.113 * pressure)
    if (Math.abs(timing) > 0.16) return 'miss'
    const shot = strike(
      ball,
      this.x,
      width,
      depth,
      clamp(this.load / 0.75, 0, 1),
      timing,
    )
    this.hitAge = 0
    this.recovery = width * 1.1
    this.reach = -gap
    return shot.ball
  }
}
