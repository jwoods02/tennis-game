import {
  clamp,
  dt,
  intercept,
  launch,
  step,
  target,
  type Ball,
} from './court.ts'
import { beatApproach, netLimit } from './net.ts'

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
export function contactDifficulty(ball: Ball) {
  const low = clamp((0.83 - ball.y) / 0.58, 0, 1)
  const high = clamp((ball.y - 1.45) / 0.85, 0, 1)
  const rising = clamp((ball.vy - 2.1) / 3.1, 0, 1)
  const pace = clamp((Math.hypot(ball.vx, ball.vz) - 9) / 9, 0, 1)
  return clamp(Math.max(low, high) * 0.74 + rising * (0.28 + 0.35 * pace), 0, 1)
}
export function setupDepth(ball: Ball, x: number, z: number) {
  const current = intercept(ball, z - 0.55)
  if (!current.ball.bounces && current.ball.y < 2.65) return z
  if (current.time < 0.28 || !Number.isFinite(current.time)) return z
  if (!current.ball.bounces) {
    const retreat = Math.min(2.3, (current.time - 0.2) * 3)
    for (let i = 1; i <= 8; i++) {
      const candidate = Math.min(13.1, z + (retreat * i) / 8)
      const hit = intercept(ball, candidate - 0.55)
      if (hit.ball.y <= 2.55) return candidate
    }
    return z
  }
  const limit = Math.min(1.25, (current.time - 0.2) * 2.8)
  let best = z,
    cost = Infinity
  for (let i = -6; i <= 6; i++) {
    const candidate = clamp(z + (limit * i) / 6, netLimit, 13.1)
    const hit = intercept(ball, candidate - 0.55)
    if (!Number.isFinite(hit.time) || hit.ball.bounces !== 1 || hit.time < 0.22)
      continue
    const b = hit.ball
    const outside = Math.max(0, 0.99 - b.y, b.y - 1.4)
    const stretch = Math.max(0, Math.abs(b.x - x) - 1.45)
    const falling = clamp(-b.vy - 0.5, 0, 3)
    const score =
      contactDifficulty(b) +
      outside * 0.85 +
      stretch * 0.42 +
      falling * 0.13 +
      Math.abs(candidate - z) * 0.085
    if (score < cost) {
      cost = score
      best = candidate
    }
  }
  return best
}

export const playerAim = (axis: number) => axis * (3.36 / 3.78)

export function strike(
  ball: Ball,
  playerX: number,
  ax: number,
  az: number,
  charge: number,
  timing: number,
  player?: { aimSeconds: number },
) {
  const facing = Math.sign(ball.vz)
  const gap = ball.x - playerX
  const difficulty = contactDifficulty(ball)
  const shot = target(
    ball.x,
    ball.z * facing,
    player ? playerAim(ax) : ax,
    az,
    'Topspin',
  )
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
  const commitment = player
    ? clamp((player.aimSeconds - 0.12) / 0.25, 0, 1) * Math.abs(ax)
    : 0
  const timingDrift = player ? error * (0.15 + 0.85 * Math.abs(error)) : error
  const drift =
    Math.sign(gap) *
    (timingDrift * (0.95 + 1.55 * charge) + stretch * 0.65 - cramped * 0.5)
  const opportunity =
    clamp((ball.y - 0.9) / 0.35, 0, 1) *
    clamp((1.8 - ball.y) / 0.22, 0, 1) *
    clamp((15 - Math.hypot(ball.vx, ball.vz)) / 4, 0, 1) *
    clamp((3.6 - Math.abs(ball.vy)) / 1.7, 0, 1)
  const attack =
    commitment *
    opportunity *
    clamp((charge - 0.55) / 0.35, 0, 1) *
    clamp(1 - stretch * 2 - cramped * 2 - Math.abs(error) * 4, 0, 1)
  const feedback =
    attack > 0.48
      ? 'Power drive'
      : error !== 0
        ? timing < 0
          ? 'Early'
          : 'Late'
        : stretch > 0.45
          ? 'Stretched'
          : cramped > 0.55
            ? 'Jammed'
            : difficulty > 0.58
              ? 'Defensive'
              : 'Clean'
  const width = (shot.x + drift) * (1 - 0.72 * difficulty * (1 - attack))
  const depth =
    (shot.z + penalty * 3) * (1 - 0.68 * difficulty) - 7.6 * 0.68 * difficulty
  const drive = shot.speed * (0.77 + 0.28 * charge) * (1 - 0.14 * penalty)
  // Bound flight time on low-power digs so a defensive reply isn't a sky lob.
  const distance = Math.hypot(width - ball.x, depth * facing - ball.z)
  const normal = Math.max(
    Math.min(drive, distance / 1.16),
    drive * (1 - 0.3 * difficulty),
  )
  const pace =
    normal + attack * Math.max(0, Math.min(37, distance / 0.61) - normal)
  return {
    feedback,
    pace,
    contact: {
      height: ball.y,
      verticalSpeed: ball.vy,
      incomingKmh: Math.hypot(ball.vx, ball.vz) * 3.6,
      difficulty,
      attack,
      width,
      depth: depth * facing,
    },
    ball: launch(ball, width, depth * facing, 'Topspin', pace),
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
  private choice = 0
  private direction = 0
  private placement = 0
  lastShot: Record<string, unknown> = {}
  get power() {
    const intent = this.choice < 0.4 ? 0.34 : this.choice < 0.84 ? 0.6 : 0.92
    return Math.min(intent, this.load / 0.85)
  }
  get forwardSwing() {
    return this.reaction <= 0 ? clamp(1 - this.remaining / 0.16, 0, 1) : 0
  }

  read(ball: Ball, random = Math.random) {
    const bounce = { ...ball }
    for (let i = 0; i < 360; i++) if (step(bounce)) break
    this.depth = clamp(bounce.z - 3.45, -13.1, -9)
    const hit = intercept(ball, this.depth + 0.55)
    this.remaining = hit.time
    this.reaction = 0.25 + random() * 0.13
    this.load = 0
    this.heading = Math.sign(hit.ball.x - this.x) || 1
    this.destination = clamp(hit.ball.x - this.heading * 0.94, -6, 6)
    this.jitter = random() * 2 - 1
    this.choice = random()
    this.placement = random() * 2 - 1
    this.direction = 0
    this.lastShot = {}
  }

  update(
    ball: Ball,
    chasing: boolean,
    humanX: number,
    humanVx: number,
    humanZ = 12.25,
    humanVz = 0,
  ) {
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
    if (this.remaining <= 0.36 && !this.direction) {
      this.direction =
        Math.sign(-humanX - 0.16 * humanVx + this.placement * 2.2) || 1
    }
    const gap = ball.x - this.x
    this.reach = -this.heading * clamp(Math.abs(gap), 0.6, 1.53)
    this.height = clamp(ball.y, 0.55, 1.65)
    if (ball.z > this.z + 0.55 || !ball.bounces) return
    if (Math.abs(gap) > 1.53 || ball.y > 1.85 || ball.z < this.z - 0.18) {
      this.lastShot = { miss: 'reach', gap }
      return 'miss'
    }
    const pressure = clamp(
      1 - this.load / 0.4 + Math.max(0, Math.abs(gap) - 1),
      0,
      1,
    )
    const width = clamp(
      (this.direction || 1) * (0.36 + 0.5 * this.choice - 0.28 * pressure) +
        this.placement * 0.22,
      -1,
      1,
    )
    const depth = clamp(-0.16 + this.placement * 0.55 + pressure * 0.55, -1, 1)
    const timing = this.jitter * (0.092 + 0.036 * this.power + 0.115 * pressure)
    this.lastShot = {
      gap,
      loadMs: this.load * 1000,
      charge: this.power,
      pressure,
      aim: [width, depth],
      timingMs: timing * 1000,
    }
    if (Math.abs(timing) > 0.16) {
      this.lastShot.miss = 'timing'
      return 'miss'
    }
    const attacking = humanZ + Math.min(0, humanVz) * 0.28 < 8.6
    const shot = attacking
      ? beatApproach(
          ball,
          this.direction || 1,
          this.choice,
          Math.max(pressure, contactDifficulty(ball)),
          this.placement,
        )
      : strike(ball, this.x, width, depth, this.power, timing)
    this.hitAge = 0
    this.lastShot.feedback = shot.feedback
    this.lastShot.contact = shot.contact
    this.recovery = width * 1.1
    this.reach = -gap
    return shot.ball
  }
}
