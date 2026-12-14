import * as T from 'three'
import { Vector3 as V } from 'three'
import { box, oval, solid } from './court.ts'
import { clamp, type Body, type Shot, type Stroke } from './physics.ts'

const white = 0xfffcf1,
  skin = 0xc47f54,
  navy = 0x182740,
  shift = 0xff5031,
  shoe = 0xc5ec43
const up = new V(0, 1, 0)
const smooth = (t: number) => T.MathUtils.smoothstep(t, 0, 1)

export function athlete(scene: T.Scene) {
  const group = new T.Group()
  scene.add(group)
  const hips = new T.Group(),
    torso = new T.Group(),
    head = new T.Group(),
    racket = new T.Group()
  group.add(hips, torso, head, racket)
  oval(hips, navy, 0, 0, 0, 0.19, 0.13, 0.125)
  solid(torso, new T.CylinderGeometry(0.208, 0.158, 0.47, 20), shift, 0, 0.235, 0, 1, 1, 0.65)
  oval(torso, shift, 0, 0.46, 0, 0.251, 0.09, 0.131)
  oval(torso, white, 0, 0.525, 0, 0.093, 0.026, 0.087)
  for (const s of [-1, 1])
    box(torso, 0xe13b20, s * 0.173, 0.21, 0, 0.022, 0.42, 0.12).rotation.z = -s * 0.09
  box(torso, white, 0, 0.445, 0.132, 0.084, 0.012, 0.005)
  oval(head, skin, 0, 0.012, 0, 0.067, 0.142, 0.069)
  oval(head, skin, 0, 0.149, -0.024, 0.106, 0.144, 0.112)
  oval(head, 0x392722, 0, 0.19, 0.019, 0.113, 0.108, 0.105)
  oval(head, white, 0, 0.247, -0.003, 0.123, 0.093, 0.137)
  oval(head, white, 0, 0.222, -0.119, 0.115, 0.012, 0.116)
  oval(head, navy, 0, 0.197, 0.11, 0.05, 0.019, 0.012)
  const grip = new T.CylinderGeometry(0.018, 0.019, 0.21, 12)
  solid(racket, grip, white, 0, -0.407, 0)
  for (const s of [-1, 1]) {
    const shaft = solid(
      racket,
      new T.CylinderGeometry(0.009, 0.012, 0.177, 10),
      navy,
      s * 0.034,
      -0.231,
      0,
    )
    shaft.rotation.z = -s * 0.4
  }
  solid(racket, new T.TorusGeometry(0.152, 0.012, 8, 48), navy, 0, 0, 0, 0.81, 1.11, 1)
  solid(racket, new T.TorusGeometry(0.152, 0.006, 8, 48, Math.PI), shoe, 0, 0, 0.009, 0.81, 1.11, 1)
  const strings: V[] = []
  for (let j = -7; j <= 7; j++) {
    const chord = Math.sqrt(1 - (j / 8) ** 2)
    for (const sign of [-1, 1]) strings.push(new V(j * 0.014, sign * 0.159 * chord, 0))
    for (const sign of [-1, 1]) strings.push(new V(sign * 0.114 * chord, j * 0.0198, 0))
  }
  racket.add(
    new T.LineSegments(
      new T.BufferGeometry().setFromPoints(strings),
      new T.LineBasicMaterial({ color: 0xf5f4e7, transparent: true, opacity: 0.64 }),
    ),
  )
  const limb = (color: number, r1: number, r2: number) => {
    const m = solid(group, new T.CylinderGeometry(r2, r1, 1, 12), color)
    return (a: V, b: V) => {
      m.position.lerpVectors(a, b, 0.5)
      m.scale.y = a.distanceTo(b) + 0.02
      m.quaternion.setFromUnitVectors(up, b.clone().sub(a).normalize())
    }
  }
  function limbs(s: number) {
    const thigh = limb(skin, 0.09, 0.062),
      shorts = limb(navy, 0.11, 0.102),
      calf = limb(skin, 0.067, 0.042)
    const sock = limb(white, 0.047, 0.053),
      sleeve = limb(shift, 0.081, 0.072),
      arm = limb(skin, 0.065, 0.044)
    const lower = limb(skin, 0.053, 0.032),
      band = limb(white, 0.042, 0.04)
    const knee = oval(group, skin, 0, 0, 0, 0.063, 0.066, 0.064),
      elbow = oval(group, skin, 0, 0, 0, 0.045, 0.045, 0.045)
    const shoulder = oval(group, shift, 0, 0, 0, 0.081, 0.078, 0.081),
      hand = oval(group, skin, 0, 0, 0, 0.048, 0.048, 0.055)
    const foot = new T.Group()
    group.add(foot)
    oval(foot, white, 0, 0.006, -0.046, 0.073, 0.077, 0.152)
    oval(foot, navy, 0, -0.028, -0.05, 0.077, 0.043, 0.157)
    box(foot, shoe, 0, 0.007, 0.085, 0.088, 0.039, 0.022)
    return (phase: number, stride: number, turn: number, off: V) => {
      const hip = new V(0.102 * s, 0, 0).applyQuaternion(hips.quaternion).add(hips.position)
      const run = Math.sin(phase) * stride * s
      const ankle = new V(
        s * (0.31 + 0.085 * turn) + run * 0.31,
        0.084 + Math.max(0, Math.cos(phase) * s) * stride * 0.25,
        s * (turn * 0.225 + 0.08) + run * 0.16,
      )
      foot.position.copy(ankle)
      foot.rotation.y = -s * 0.37 - turn * 0.38
      knee.position
        .lerpVectors(hip, ankle, 0.5)
        .add(new V(0.045 * s, 0.012, -0.155 - 0.035 * stride))
      thigh(hip, knee.position)
      shorts(hip, hip.clone().lerp(knee.position, 0.61))
      calf(knee.position, ankle)
      sock(ankle, ankle.clone().lerp(knee.position, 0.38))
      shoulder.position
        .set(s * 0.204, 0.457, 0)
        .applyQuaternion(torso.quaternion)
        .add(torso.position)
      hand.position.copy(
        s > 0 ? new V(0, -0.421, 0).applyQuaternion(racket.quaternion).add(racket.position) : off,
      )
      const axis = hand.position.clone().sub(shoulder.position)
      const bend = new V(0.34 * s, -1, 0.5).projectOnPlane(axis).normalize()
      const slack = Math.sqrt(Math.max(0.001, 0.32 ** 2 - axis.lengthSq() / 4))
      elbow.position.lerpVectors(shoulder.position, hand.position, 0.5).addScaledVector(bend, slack)
      arm(shoulder.position, elbow.position)
      sleeve(shoulder.position, shoulder.position.clone().lerp(elbow.position, 0.55))
      lower(elbow.position, hand.position)
      band(
        hand.position.clone().lerp(elbow.position, 0.2),
        hand.position.clone().lerp(elbow.position, 0.4),
      )
    }
  }
  const legs = [limbs(-1), limbs(1)]
  return (body: Body, time: number, load: number, shot: Shot | null, stroke: Stroke) => {
    group.position.copy(body.p)
    const stride = body.v.length() / 6.15
    const t = shot ? time - shot.time : -1
    const swing = shot ? smooth((t + 0.16) / 0.16) : 0,
      finish = smooth(t / 0.34),
      reset = smooth((t - 0.36) / 0.38)
    const ready = new V(0.49, 1.12, -0.63),
      wind = new V(1.02, stroke === 'Slice' ? 1.52 : 1.16, 0.47)
    const turn = load * (1 - swing) - 0.6 * finish * (1 - reset)
    const contact = shot?.out ? shot.ball.p.clone().sub(body.p) : new V(0.96, 1, -0.52)
    const lean = clamp(contact.x - 0.96, -0.25, 0.42) * swing * (1 - finish)
    const squat = clamp(1 - contact.y, 0, 0.46) * swing * (1 - finish)
    hips.position.set(
      0,
      0.89 - 0.055 * load - 0.36 * squat + 0.033 * stride * Math.cos(time * 20),
      0,
    )
    hips.rotation.y = -turn * 0.45
    torso.position.copy(hips.position).y += 0.025
    torso.rotation.set(-0.18 - 0.62 * squat, -turn * 1.07 + 0.18, -lean * 0.88, 'YXZ')
    head.position.set(0, 0.543, 0).applyQuaternion(torso.quaternion).add(torso.position)
    head.rotation.y = -0.32 * (1 - finish)
    const centre = ready.clone().lerp(wind, load).lerp(contact, swing)
    centre.y += (stroke === 'Slice' ? 0.12 : -0.18) * Math.sin(Math.PI * swing)
    centre.x += 0.12 * Math.sin(Math.PI * swing)
    centre.lerp(new V(-0.55, 1.68, -0.04), finish)
    centre.z -= Math.sin(finish * Math.PI) * 0.58
    centre.lerp(ready, reset)
    const normal = new V(0.55, 0.1, -0.83)
      .lerp(new V(0.18, 0, -1), load)
      .lerp(shot?.normal ?? new V(0, 0, -1), swing)
      .lerp(new V(0.9, 0.16, -0.4), finish)
      .normalize()
    const shaft = new V(0.5, 0.72, -0.3)
      .lerp(new V(0.93, 0.37, 0.08), load)
      .lerp(new V(1, clamp(contact.y - 1, -0.6, 0.44), 0), swing)
      .lerp(new V(-0.4, 0.95, 0.02), finish)
      .lerp(new V(0.5, 0.72, -0.3), reset)
      .projectOnPlane(normal)
      .normalize()
    racket.position.copy(centre)
    racket.quaternion.setFromRotationMatrix(
      new T.Matrix4().makeBasis(shaft.clone().cross(normal), shaft, normal),
    )
    const off = new V(0.05, 1.1, -0.56)
      .lerp(new V(0.43, 1.32, -0.35), load)
      .lerp(new V(-0.46, 1.24, -0.39), swing)
      .lerp(new V(-0.19, 1.39, -0.39), finish)
      .lerp(new V(0.05, 1.1, -0.56), reset)
    for (const update of legs) update(time * 12, stride, turn, off)
  }
}
