import { Vector3 as V } from 'three'

export const base = 11.885,
  side = 4.115,
  radius = 0.0335,
  step = 1 / 240
export const windup = 0.165,
  reach = 0.96,
  inFront = 0.52
export const rad = Math.PI / 180
export const clamp = (x: number, lo: number, hi: number) => Math.min(hi, Math.max(lo, x))
const unit = (x: number) => clamp(x, 0, 1)
const inertia = 0.63,
  mass = 0.0577,
  air = (1.2 * Math.PI * radius ** 2) / (2 * mass)
export const netHeight = (x: number) => 0.914 + 0.156 * (x / 6.4) ** 2

export type Feed = { speed: number; spin: number; depth: number; width: number }
export const feeds: Record<string, Feed> = {
  'Rally ball': { speed: 85, spin: 1250, depth: 8, width: 0.8 },
  'Heavy topspin': { speed: 100, spin: 3200, depth: 8.6, width: 0.8 },
  'Low slice': { speed: 83, spin: -950, depth: 8.8, width: 0.8 },
  'Fast drive': { speed: 111, spin: 800, depth: 9.3, width: 0.8 },
  'Wide forehand': { speed: 88, spin: 1550, depth: 7.6, width: 3.1 },
  'Short ball': { speed: 76, spin: 1800, depth: 5.3, width: 0.7 },
}
export type Stroke = 'Drive' | 'Topspin' | 'Slice'
export type Ball = { p: V; v: V; spin: V }
export type Body = { p: V; v: V }
export const bodyAt = (x = 0, z = 12.45): Body => ({ p: new V(x, 0, z), v: new V() })

function acceleration(v: V, spin: V) {
  const lift = new V().crossVectors(spin, v)
  const factor = Math.min(0.64 * radius, (0.34 * v.lengthSq()) / Math.max(1, lift.length()))
  const a = lift.multiplyScalar(air * factor).addScaledVector(v, -air * 0.507 * v.length())
  a.y -= 9.81
  return a
}

export function fly({ p, v, spin }: Ball, dt = step): Ball {
  const mid = v.clone().addScaledVector(acceleration(v, spin), dt / 2)
  return {
    p: p.clone().addScaledVector(mid, dt),
    v: v.clone().addScaledVector(acceleration(mid, spin), dt),
    spin: spin.clone().multiplyScalar(1 - dt * 0.07),
  }
}

function impulse(
  ball: Ball,
  normal: V,
  surface: V,
  dv: number,
  grip: number,
  tangent: number,
): Ball {
  const arm = normal.clone().multiplyScalar(-radius)
  const slip = new V().crossVectors(ball.spin, arm).add(ball.v).sub(surface).projectOnPlane(normal)
  const shear = slip.multiplyScalar(-tangent).clampLength(0, dv * grip)
  return {
    p: ball.p.clone(),
    v: ball.v.clone().addScaledVector(normal, dv).add(shear),
    spin: ball.spin.clone().addScaledVector(arm.cross(shear), 1 / (inertia * radius ** 2)),
  }
}

export function bounce(ball: Ball) {
  const restitution = clamp(0.76 + 0.009 * (ball.v.y + 6), 0.54, 0.86)
  return impulse(
    ball,
    new V(0, 1, 0),
    new V(),
    -(1 + restitution) * ball.v.y,
    0.58,
    inertia / (1 + inertia),
  )
}

function crossing(a: Ball, b: Ball, axis: 'y' | 'z', value: number) {
  return (value - a.p[axis]) / (b.p[axis] - a.p[axis])
}

export function trace(start: Ball) {
  const frames = [start]
  const contacts: V[] = []
  let clearance = Infinity,
    netTime = Infinity,
    bounceTime = Infinity
  let ball = start
  for (let i = 0; i < 1000; i++) {
    let next = fly(ball)
    if (ball.p.z * next.p.z <= 0 && netTime === Infinity) {
      const part = crossing(ball, next, 'z', 0)
      netTime = (i + part) * step
      const at = fly(ball, part * step)
      clearance = at.p.y - radius - netHeight(at.p.x)
      if (clearance < 0) {
        frames.push(at)
        break
      }
    }
    if (next.p.y <= radius && next.v.y < 0) {
      const part = crossing(ball, next, 'y', radius)
      const at = fly(ball, part * step)
      at.p.y = radius
      contacts.push(at.p)
      if (contacts.length === 1) bounceTime = (i + part) * step
      if (contacts.length === 2) {
        frames.push(at)
        break
      }
      next = fly(bounce(at), (1 - part) * step)
    }
    frames.push(next)
    ball = next
  }
  return { frames, contacts, netTime, bounceTime, clearance, duration: (frames.length - 1) * step }
}

export type Path = ReturnType<typeof trace>
export function sample(path: Path, time: number): Ball {
  const k = clamp(time / step, 0, path.frames.length - 1)
  const a = path.frames[Math.floor(k)],
    b = path.frames[Math.ceil(k)]
  const t = k % 1
  return {
    p: a.p.clone().lerp(b.p, t),
    v: a.v.clone().lerp(b.v, t),
    spin: a.spin.clone().lerp(b.spin, t),
  }
}

export const muzzle = new V(0, 1.35, -11.5)

export function feedPath(feed: Feed) {
  const heading = new V(feed.width, 0, feed.depth - muzzle.z)
  const distance = heading.length()
  heading.normalize()
  const spin = new V(0, 1, 0).cross(heading).multiplyScalar((feed.spin * Math.PI) / 30)
  function launch(pitch: number) {
    const v = heading.clone().multiplyScalar(Math.cos(pitch))
    v.y = Math.sin(pitch)
    return { p: muzzle.clone(), v: v.multiplyScalar(feed.speed / 3.6), spin }
  }
  let lo = -0.18,
    hi = 0.58
  for (let i = 0; i < 19; i++) {
    const pitch = (hi + lo) / 2
    let ball = launch(pitch)
    for (let j = 0; j < 170; j++) {
      const left = distance - ball.p.clone().sub(muzzle).dot(heading)
      if (left < 0.00001 || ball.p.y < radius) break
      ball = fly(ball, Math.min(1 / 90, left / ball.v.dot(heading)))
    }
    if (ball.p.y < radius) lo = pitch
    else hi = pitch
  }
  return trace(launch(hi))
}

export function move(body: Body, input: V, dt: number) {
  const delta = input.clone().clampLength(0, 1).multiplyScalar(6.15).sub(body.v)
  const brake = delta.dot(body.v) < 0
  body.v.add(delta.clampLength(0, (brake ? 14 : 12) * dt))
  body.p.addScaledVector(body.v, dt)
  body.p.x = clamp(body.p.x, -5.5, 5.5)
  body.p.z = clamp(body.p.z, 5.8, 16)
}

export function plan(path: Path, body: Body, now: number) {
  const plant = { p: body.p.clone(), v: body.v.clone() }
  const still = new V()
  const start = Math.floor(now / step)
  let index = path.frames.length - 1
  for (let i = start; i < path.frames.length; i++) {
    if (i > start) move(plant, still, step)
    if (path.frames[i].p.z >= plant.p.z - inFront) {
      index = i
      break
    }
  }
  const t = index * step
  const ball = path.frames[index]
  const time = Math.max(0, t + (plant.p.z - inFront - ball.p.z) / Math.max(1, ball.v.z))
  const at = sample(path, time)
  return {
    time,
    body: plant,
    at,
    cue: time - windup,
    idealX: at.p.x - reach,
    playable: time > path.bounceTime && time < path.duration && at.p.y >= 0.21 && at.p.y < 1.88,
  }
}

export type Plan = ReturnType<typeof plan>
export type Attempt = { stroke: Stroke; aim: number; prep: number; error: number }

export const strokes = {
  Drive: { speed: 21.4, brush: 5, angle: 1, maxLoad: 0.57 },
  Topspin: { speed: 17.9, brush: 11.5, angle: 2, maxLoad: 0.48 },
  Slice: { speed: 13.9, brush: -4.2, angle: 3.6, maxLoad: 0.28 },
}

export function collide(ball: Ball, velocity: V, normal: V, offset: number) {
  const effectiveMass = 0.165 / (1 + offset * offset * 72)
  const closing = velocity.clone().sub(ball.v).dot(normal)
  const dv = (Math.max(0, closing) * 1.83) / (1 + mass / effectiveMass)
  return impulse(ball, normal, velocity, dv, 0.56, 0.49)
}

function racket(yaw: number, tilt: number, speed: number, lift: number) {
  const forward = new V(Math.sin(yaw), 0, -Math.cos(yaw))
  const normal = forward.clone().multiplyScalar(Math.cos(tilt))
  normal.y = Math.sin(tilt)
  const velocity = forward.multiplyScalar(speed)
  velocity.y = lift
  return { normal, velocity }
}

function faceFor(ball: Ball, yaw: number, speed: number, lift: number) {
  let lo = -0.32,
    hi = 0.47
  for (let i = 0; i < 14; i++) {
    const angle = (lo + hi) / 2
    const { velocity, normal } = racket(yaw, angle, speed, lift)
    let probe = collide(ball, velocity, normal, 0)
    let tape = -Infinity
    for (let j = 0; j < 150 && probe.p.z > -9 && probe.p.y > radius; j++) {
      const remaining = (probe.p.z + 9) / Math.max(0.1, -probe.v.z)
      if (remaining < 0.00001) break
      const next = fly(probe, Math.min(1 / 75, remaining))
      if (probe.p.z >= 0 && next.p.z < 0)
        tape = probe.p.y + crossing(probe, next, 'z', 0) * (next.p.y - probe.p.y)
      probe = next
    }
    if (probe.p.y < radius || tape < 1.08) lo = angle
    else hi = angle
  }
  return (lo + hi) / 2
}

export function strike(path: Path, setup: Plan, request: Attempt) {
  const { stroke, aim, prep, error } = request
  const spec = strokes[stroke]
  const spacing = setup.at.p.x - setup.body.p.x - reach
  const stretch = Math.sign(spacing) * Math.max(0, Math.abs(spacing) - 0.09)
  const height = setup.at.p.y
  const awkward = unit(Math.abs(height - 1.04) - 0.17)
  const running = unit(setup.body.v.length() / 5)
  const load = unit(prep / spec.maxLoad)
  const freedom = unit(1 - 0.7 * Math.abs(stretch) - 0.31 * awkward - 0.28 * running)
  const transfer = 0.54 + 0.46 * load
  const speed = spec.speed * transfer
  const brush = spec.brush * (0.58 + 0.42 * load)
  const yaw = Math.atan2(aim - setup.at.p.x, setup.at.p.z + 9)
  const tilt = faceFor(setup.at, yaw, speed, brush)
  const adjustment = 0.68 + 0.32 * load
  const plannedTilt =
    load === 1
      ? tilt
      : tilt * adjustment + faceFor(setup.at, yaw, spec.speed, spec.brush) * (1 - adjustment)
  const phase = clamp(error / 0.125, -1.65, 1.65)
  // Compress controller timing into a smaller swing phase shift before solving the meeting time.
  const phaseTime = clamp(error, -0.205, 0.15) * 0.14
  const time = setup.time + (phaseTime * speed) / (speed + setup.at.v.z)
  const ball = sample(path, time)
  const offset = Math.hypot(stretch * 0.22, phase * 0.049 + awkward * 0.026)
  const delivered = speed * (0.45 + 0.55 * freedom) * (1 - 0.09 * phase ** 2)
  const vertical = brush * (0.6 + 0.4 * freedom)
  const twist = phase * (0.066 + 0.037 * load) + stretch * 0.12 + setup.body.v.x * 0.008
  const open = (phase * (1.35 + spec.angle * 0.25) + stretch * 2.6 + running * 0.9) * rad
  const { normal, velocity } = racket(yaw + twist, plannedTilt + open, delivered, vertical)
  velocity.addScaledVector(setup.body.v, 0.29)
  const miss =
    !setup.playable || time <= path.bounceTime || time >= path.duration
      ? 'Move to the bounce'
      : Math.abs(spacing) > 0.66
        ? spacing > 0
          ? 'Move right'
          : 'Move left'
        : error > 0.15 || error < -0.205
          ? error > 0
            ? 'Release earlier'
            : 'Release later'
          : offset > 0.126
            ? 'Off the frame'
            : ''
  const out = miss ? null : trace(collide(ball, velocity, normal, offset))
  const first = out?.contacts[0]
  const result = !out
    ? 'Miss'
    : out.bounceTime < out.netTime
      ? 'Short'
      : out.clearance < 0
        ? 'Net'
        : !first || first.z < -base
          ? 'Long'
          : Math.abs(first.x) > side
            ? 'Wide'
            : 'In'
  const feedback =
    miss ||
    (Math.abs(spacing) > 0.24
      ? spacing > 0
        ? 'Stretched'
        : 'Crowded'
      : Math.abs(error) > 0.06
        ? error > 0
          ? 'Late release'
          : 'Early release'
        : running > 0.32
          ? 'On the run'
          : load < 0.5
            ? 'Short swing'
            : height < 0.62
              ? 'Low contact'
              : height > 1.46
                ? 'High contact'
                : 'Clean contact')
  return {
    time,
    ball,
    out,
    result,
    feedback,
    load,
    spacing,
    offset,
    velocity,
    normal,
    request,
    setup,
  }
}

export type Shot = ReturnType<typeof strike>
