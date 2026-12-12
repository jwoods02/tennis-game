import * as T from 'three'
import { mergeGeometries } from 'three/addons/utils/BufferGeometryUtils.js'
import { base, side, type Ball } from './court.ts'

export const scene = new T.Scene()
scene.background = new T.Color(0xbde6f2)
scene.fog = new T.FogExp2(0xd2ebe4, 0.013)
const renderer = new T.WebGLRenderer({ antialias: true })
renderer.shadowMap.enabled = true
renderer.shadowMap.type = T.PCFShadowMap
document.body.append(renderer.domElement)
const camera = new T.PerspectiveCamera(40, 1, 0.1, 140)
function resize() {
  camera.aspect = innerWidth / innerHeight
  camera.fov = Math.max(
    40,
    (2 * Math.atan(0.55 / camera.aspect) * 180) / Math.PI,
  )
  camera.updateProjectionMatrix()
  renderer.setPixelRatio(Math.min(devicePixelRatio, 1.75))
  renderer.setSize(innerWidth, innerHeight)
}
resize()
addEventListener('resize', resize)
scene.add(new T.HemisphereLight(0xfffaff, 0xb0cedf, 1.75))
const sun = new T.DirectionalLight(0xfff1cd, 2.25)
sun.position.set(-14, 21, -9)
sun.castShadow = true
Object.assign(sun.shadow.camera, {
  left: -20,
  right: 20,
  top: 21,
  bottom: -21,
  far: 65,
})
sun.shadow.mapSize.set(2048, 2048)
sun.shadow.normalBias = 0.018
scene.add(sun)
const world = new T.Group()
const cube = new T.BoxGeometry(),
  sphere = new T.SphereGeometry(1, 20, 14)
const paint = new Map<number, T.MeshStandardMaterial>()
function part(
  parent: T.Object3D,
  geo: T.BufferGeometry,
  color: number,
  x: number,
  y: number,
  z: number,
  w: number,
  h: number,
  d: number,
) {
  if (!paint.has(color)) paint.set(color, new T.MeshStandardMaterial({ color }))
  const m = new T.Mesh(geo, paint.get(color))
  m.scale.set(w, h, d)
  m.position.set(x, y, z)
  m.castShadow = m.receiveShadow = true
  parent.add(m)
  return m
}
const white = 0xfffbea,
  navy = 0x132f39,
  green = 0x155049
const box = (
  ...args: [number, number, number, number, number, number, number]
) => part(world, cube, ...args)
box(0x419484, 0, -0.066, 0, 32, 0.12, 44)
box(0x2878ad, 0, -0.026, 0, 10.97, 0.05, 2 * base)
function line(x: number, z: number, w: number, d: number) {
  box(white, x, 0.002, z, w, 0.004, d).castShadow = false
}
for (const s of [-1, 1]) {
  line(0, s * base, 11, 0.09)
  line(0, s * (base - 0.15), 0.05, 0.3)
  line(s * side, 0, 0.055, 2 * base)
  line(s * 5.485, 0, 0.055, 2 * base)
  line(0, s * 6.4, 2 * side, 0.055)
  box(navy, 5.03 * s, 0.55, 0, 0.09, 1.1, 0.09)
  box(green, 0, 1.65, 19 * s, 25, 3.3, 0.15)
  box(green, 12 * s, 1.65, 0, 0.15, 3.3, 38)
  for (let i = -12; i <= 12; i += 3) box(navy, i, 1.8, 19 * s, 0.1, 3.6, 0.2)
  for (let i = -18; i <= 18; i += 3) box(navy, 12 * s, 1.8, i, 0.2, 3.6, 0.1)
  for (let i = 0; i < 5; i++)
    box(
      0xcb8750,
      8 * s,
      0.46 + i * 0.12,
      -2,
      0.48 - (i ? 0.39 : 0),
      0.09,
      3,
    ).position.x += i ? 0.22 * s : 0
  for (const z of [-3, -1]) box(navy, 8 * s, 0.22, z, 0.42, 0.44, 0.08)
}
line(0, 0, 0.05, 12.8)
for (let i = -125; i <= 125; i++) {
  const x = i * 0.04,
    h = 0.914 + 0.156 * (x / 5) ** 2
  box(navy, x, h / 2, 0, 0.004, h, 0.004).castShadow = false
  box(white, x, h, 0, 0.041, 0.05, 0.025)
}
for (let i = 1; i <= 23; i++)
  box(navy, 0, 0.039 * i, 0, 10, 0.005, 0.005).castShadow = false
box(white, 0, 0.46, 0, 0.045, 0.92, 0.03)
const machine = new T.Group()
scene.add(machine)
part(machine, cube, navy, 0, 0.56, -11, 0.52, 1.12, 0.62)
part(machine, cube, white, 0, 1.16, -11, 0.64, 0.4, 0.65)
part(machine, cube, navy, 0, 1.2, -10.66, 0.21, 0.21, 0.04)
let seed = 117
function rand() {
  seed = (seed * 16807) % 2147483647
  return seed / 2147483647
}
const crown = new T.DodecahedronGeometry(1, 1).setIndex(null)
box(0x448146, 0, -0.6, -25, 110, 1, 92)
for (let i = 0; i < 155; i++) {
  const x = rand() * 70 - 35,
    z = -22 - rand() * 16,
    y = 2 + rand() * 6
  box(0x725038, x, y / 2, z, 0.4, y, 0.4)
  part(
    world,
    crown,
    [0x236349, 0x528047, 0x85a552, 0x397359][i % 4],
    x,
    y,
    z,
    1 + rand() * 2,
    2 + rand() * 2,
    2,
  )
}
world.updateMatrixWorld()
for (const material of paint.values()) {
  const meshes = world.children.filter(
    (o) => (o as T.Mesh).material === material,
  ) as T.Mesh[]
  const geometries = meshes.map((m) => {
    const g = m.geometry.index ? m.geometry.toNonIndexed() : m.geometry.clone()
    return g.applyMatrix4(m.matrixWorld)
  })
  const mesh = new T.Mesh(mergeGeometries(geometries), material)
  mesh.castShadow = meshes.some((m) => m.castShadow)
  mesh.receiveShadow = true
  scene.add(mesh)
}
function character(shirt: number) {
  const player = new T.Group()
  scene.add(player)
  const skin = 0xb97451
  function oval(
    c: number,
    x: number,
    y: number,
    z: number,
    w: number,
    h: number,
    d: number,
  ) {
    return part(player, sphere, c, x, y, z, w, h, d)
  }
  const torso = oval(shirt, 0, 1.19, 0, 0.255, 0.39, 0.165)
  const shorts = oval(navy, 0, 0.89, 0, 0.235, 0.19, 0.16)
  const headParts = [
    oval(skin, 0, 1.62, -0.09, 0.132, 0.164, 0.137),
    oval(white, 0, 1.72, -0.09, 0.15, 0.098, 0.16),
    oval(white, 0, 1.705, -0.245, 0.132, 0.019, 0.12),
  ]
  function limb(color: number, r: number) {
    const mesh = part(
      player,
      new T.CylinderGeometry(r, r * 0.86, 1, 12),
      color,
      0,
      0,
      0,
      1,
      1,
      1,
    )
    return (a: T.Vector3, b: T.Vector3) => {
      mesh.position.lerpVectors(a, b, 0.5)
      mesh.scale.y = a.distanceTo(b) + 0.045
      mesh.quaternion.setFromUnitVectors(
        new T.Vector3(0, 1, 0),
        b.clone().sub(a).normalize(),
      )
    }
  }
  const V = T.Vector3
  const up = new V(0, 1, 0)
  // Two equal bones meet on a circle halfway between the end points.
  function joint(a: T.Vector3, b: T.Vector3, bend: T.Vector3, length: number) {
    const axis = b.clone().sub(a)
    const radius = Math.sqrt(Math.max(0, length ** 2 - axis.lengthSq() / 4))
    axis.normalize()
    bend.addScaledVector(axis, -bend.dot(axis)).setLength(radius)
    return a.clone().lerp(b, 0.5).add(bend)
  }
  const limbs = [-1, 1].map((s) => ({
    s,
    hip: limb(navy, 0.115),
    thigh: limb(skin, 0.082),
    shin: limb(skin, 0.061),
    shoe: oval(white, 0, 0, 0, 0.092, 0.081, 0.165),
    sleeve: limb(shirt, 0.085),
    arm: limb(skin, 0.057),
    fore: limb(skin, 0.046),
    hand: oval(skin, 0, 0, 0, 0.058, 0.058, 0.058),
  }))
  const grip = limb(navy, 0.023)
  const hoop = part(
    player,
    new T.TorusGeometry(0.152, 0.014, 8, 36),
    0xd5fb5d,
    0,
    0,
    0,
    1,
    1.28,
    1,
  )
  const strings = new T.Mesh(
    new T.CircleGeometry(0.15, 32),
    new T.MeshBasicMaterial({
      color: white,
      opacity: 0.38,
      transparent: true,
      side: T.DoubleSide,
    }),
  )
  hoop.add(strings)
  function pose(
    x: number,
    z: number,
    stride: number,
    reach: number,
    swing: number,
    height: number,
    offset: number,
    prep: number,
    stance: number,
    setup: number,
    recovery: number,
    adjustment: number,
    stroke: 'ground' | 'volley' | 'overhead' = 'ground',
  ) {
    player.position.set(x, 0, z)
    const side = reach < 0 ? -1 : 1
    const forward = Math.min(1, swing)
    const finish = Math.max(0, swing - 1)
    const active = swing >= 1 ? recovery : prep
    const punch = stroke === 'volley'
    const overhead = stroke === 'overhead'
    const coil = setup * (1 - forward) * (punch ? 0.22 : 1)
    const turn =
      -side * (coil * 1.12 + forward * active * (0.26 - 1.19 * finish))
    const hipTurn = -side * stance * 0.78
    const lean =
      side * Math.max(0, Math.abs(reach) - 0.95) * active * 0.69 * (1 - finish)
    const dip =
      (overhead ? -0.06 : punch && height < 1 ? 0.16 : 0.075) * active +
      0.035 * Math.abs(stride)
    const chest = new V(lean, 1.375 - dip, -0.09)
    torso.position.set(lean * 0.6, 1.17 - dip, -0.045)
    torso.rotation.set(-0.18, turn, -Math.atan2(lean, 0.49), 'ZXY')
    shorts.position.y = 0.87 - dip
    shorts.rotation.y = hipTurn
    for (const [i, part] of headParts.entries()) {
      part.position.x = lean
      part.position.y = [1.62, 1.72, 1.705][i] - dip
    }
    const shoulder = (s: number) =>
      new V(0.19 * s, 0, 0).applyAxisAngle(up, turn).add(chest)
    const right = shoulder(1)
    const ready = new V(0.12, 1.39, -0.61)
    const back = punch
      ? new V(side * 0.67, Math.max(1, height), -0.32)
      : overhead
        ? new V(0.46, 2, 0.42)
        : new V(side * (0.69 + 0.21 * setup), 1.42, 0.56 * setup)
    const contact = new V(reach, height, offset)
    const end = punch
      ? new V(side * 0.34, height + 0.1, -0.86)
      : new V(-side * 0.59, overhead ? 1.04 : 1.85, -0.28)
    const head = back.lerp(contact, forward).lerp(end, finish)
    head.z -= (punch ? 0.06 : 0.4) * Math.sin(Math.PI * swing)
    head.y -=
      (punch ? 0.03 : overhead ? -0.22 : 0.28) * Math.sin(Math.PI * forward)
    head.lerp(ready, 1 - active)
    const direction = new V(overhead ? 0.15 : side, overhead ? 1 : 0.22, -0.28)
      .lerp(new V(-side, 0.94, 0.1), finish)
      .lerp(new V(-0.16, 1, -0.32), 1 - active)
      .normalize()
    const wrist = head.clone().addScaledVector(direction, -0.49)
    wrist.sub(right).clampLength(0.21, 0.67).add(right)
    direction.copy(head).sub(wrist).normalize()
    head.copy(wrist).addScaledVector(direction, 0.49)
    hoop.position.copy(head)
    hoop.quaternion.setFromUnitVectors(up, direction)
    grip(
      wrist.clone().addScaledVector(direction, -0.06),
      wrist.clone().addScaledVector(direction, 0.33),
    )
    for (const {
      s,
      hip,
      thigh,
      shin,
      shoe,
      sleeve,
      arm,
      fore,
      hand,
    } of limbs) {
      const ankle = new V(
        s * (0.3 + 0.1 * active - 0.15 * stance) + adjustment * 0.09,
        0.09 + Math.max(0, s * stride * 0.17, s * adjustment * 0.1),
        0.03 + s * (stride * 0.26 + side * stance * 0.32),
      )
      shoe.position.copy(ankle)
      shoe.rotation.y = hipTurn - 0.22 * s
      const top = new V(s * 0.117, 0.87 - dip, 0).applyAxisAngle(up, hipTurn)
      const knee = joint(
        top,
        ankle,
        new V(0.26 * s, 0, -1).applyAxisAngle(up, hipTurn),
        0.43,
      )
      const mid = top.clone().lerp(knee, 0.58)
      hip(top, mid)
      thigh(mid, knee)
      shin(knee, ankle)
      const root = shoulder(s)
      const palm = wrist.clone()
      if (s < 0) {
        palm.addScaledVector(direction, 0.105)
        if (side > 0 || overhead)
          palm.lerp(
            new V(-0.38, overhead ? 1.76 - 0.62 * forward : 1.26, -0.54),
            active,
          )
        palm.sub(root).clampLength(0.18, 0.68).add(root)
      }
      hand.position.copy(palm)
      const elbow = joint(root, palm, new V(s * 0.62, -1, 0.35), 0.34)
      const cuff = root.clone().lerp(elbow, 0.49)
      sleeve(root, cuff)
      arm(cuff, elbow)
      fore(elbow, palm)
    }
  }
  return { player, pose }
}
export const { pose } = character(0xef522d)
const rival = character(0xffe363)
rival.player.rotation.y = Math.PI
export const opponentPose = rival.pose
export function rallyView(enabled: boolean) {
  rival.player.visible = enabled
  machine.visible = !enabled
}
const ball = new T.Mesh(
  new T.SphereGeometry(0.079, 20, 16),
  new T.MeshBasicMaterial({ color: 0xedff27 }),
)
scene.add(ball)
function ring(r: number, w: number, color: number) {
  const m = new T.Mesh(
    new T.RingGeometry(r - w, r, 64),
    new T.MeshBasicMaterial({ color, transparent: true, opacity: 0.9 }),
  )
  m.rotation.x = -Math.PI / 2
  scene.add(m)
  return m
}
export const aim = ring(0.58, 0.09, 0xe1ff68),
  mark = ring(0.22, 0.22, 0xfffcce)
const shadow = ring(0.14, 0.14, 0x032132)
shadow.material.opacity = 0.8
const trail = Array.from({ length: 6 }, (_, i) => {
  const m = new T.Mesh(
    ball.geometry,
    new T.MeshBasicMaterial({
      color: 0xf1ff71,
      transparent: true,
      opacity: 0.3 - i * 0.048,
      depthWrite: false,
    }),
  )
  m.scale.setScalar(0.91 - i * 0.11)
  scene.add(m)
  return m
})
export function draw(p: Ball | null, x: number) {
  camera.position.set(x * 0.38, 8, 22)
  camera.lookAt(x * 0.19, 0, 4.4)
  ball.visible = shadow.visible = !!p
  trail.forEach((m, i) => {
    m.visible = !!p
    if (!p) return
    const ago = (i + 1) * 0.004
    m.position.set(
      p.x - p.vx * ago,
      Math.max(0.04, p.y - p.vy * ago),
      p.z - p.vz * ago,
    )
  })
  if (p) {
    ball.position.copy(p)
    shadow.position.set(p.x, 0.02, p.z)
  }
  renderer.render(scene, camera)
}
