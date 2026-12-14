import * as T from 'three'
import { mergeGeometries } from 'three/addons/utils/BufferGeometryUtils.js'
import { base, muzzle, netHeight, side } from './physics.ts'

const cream = 0xfff9e4,
  charcoal = 0x132a2e,
  metal = 0x719093,
  lemon = 0xe5fc50
const boxShape = new T.BoxGeometry(),
  roundShape = new T.SphereGeometry(1, 16, 12)
export function solid(
  parent: T.Object3D,
  shape: T.BufferGeometry,
  color: number,
  x = 0,
  y = 0,
  z = 0,
  w = 1,
  h = 1,
  d = 1,
) {
  const m = new T.Mesh(shape, new T.MeshStandardMaterial({ color, roughness: 0.83 }))
  m.scale.set(w, h, d)
  m.position.set(x, y, z)
  m.castShadow = m.receiveShadow = true
  parent.add(m)
  return m
}
export function oval(
  parent: T.Object3D,
  color: number,
  x: number,
  y: number,
  z: number,
  w: number,
  h: number,
  d: number,
) {
  return solid(parent, roundShape, color, x, y, z, w, h, d)
}
export function box(
  parent: T.Object3D,
  color: number,
  x: number,
  y: number,
  z: number,
  w: number,
  h: number,
  d: number,
) {
  return solid(parent, boxShape, color, x, y, z, w, h, d)
}

function canvasTexture(w: number, h: number, paint: (c: CanvasRenderingContext2D) => void) {
  const canvas = document.createElement('canvas')
  canvas.width = w
  canvas.height = h
  paint(canvas.getContext('2d')!)
  const map = new T.CanvasTexture(canvas)
  map.colorSpace = T.SRGBColorSpace
  map.anisotropy = 8
  return map
}

function batch(scene: T.Object3D, world: T.Group) {
  const sets = new Map<number, T.BufferGeometry[]>()
  world.updateMatrixWorld()
  world.traverse((m) => {
    if (!(m instanceof T.Mesh)) return
    const key = m.material.color.getHex()
    if (!sets.has(key)) sets.set(key, [])
    const part = m.geometry.index ? m.geometry.toNonIndexed() : m.geometry.clone()
    sets.get(key)!.push(part.applyMatrix4(m.matrixWorld))
    m.material.dispose()
  })
  for (const [color, parts] of sets) solid(scene, mergeGeometries(parts), color)
}

export function createCourt(scene: T.Scene) {
  const props = new T.Group()
  box(scene, 0x316347, 0, -0.35, 0, 180, 0.46, 180)
  let seed = 24
  const rand = () => (seed = (seed * 16807) % 2147483647) / 2147483647
  scene.background = new T.Color(0xcce8f5)
  scene.fog = new T.FogExp2(0xeaf3ee, 0.008)
  scene.add(new T.HemisphereLight(0xfffaff, 0xc8ebff, 1.66))
  const sun = new T.DirectionalLight(0xffedc6, 2.15)
  sun.position.set(-15, 23, -12)
  sun.castShadow = true
  Object.assign(sun.shadow.camera, {
    left: -22,
    right: 22,
    top: 21,
    bottom: -21,
    near: 0.5,
    far: 70,
  })
  sun.shadow.mapSize.set(2048, 2048)
  sun.shadow.normalBias = 0.018
  sun.shadow.bias = -0.00018
  scene.add(sun)
  const paint = canvasTexture(1536, 2048, (c) => {
    c.fillStyle = '#38857e'
    c.fillRect(0, 0, 1536, 2048)
    c.translate(768, 1024)
    c.scale(48, 48)
    c.fillStyle = '#2876bd'
    c.fillRect(-5.485, -base, 10.97, 2 * base)
    c.fillStyle = '#2e80c3'
    c.fillRect(-side, -base, side * 2, base * 2)
    c.fillStyle = '#fffefa'
    for (const sign of [-1, 1]) {
      c.fillRect(5.485 * sign - 0.03, -base, 0.06, base * 2)
      c.fillRect(side * sign - 0.03, -base, 0.06, base * 2)
      c.fillRect(-5.51, base * sign - 0.051, 11.02, 0.102)
      c.fillRect(-0.034, (base - 0.22) * sign, 0.068, 0.2 * sign)
      c.fillRect(-side, 6.4 * sign - 0.028, 2 * side, 0.056)
    }
    c.fillRect(-0.028, -6.4, 0.056, 12.8)
    const image = c.getImageData(0, 0, 1536, 2048)
    for (let i = 0; i < image.data.length; i += 4) {
      const d = (rand() - 0.5) * 15
      for (let j = i; j < i + 3; j++) image.data[j] += d
    }
    c.putImageData(image, 0, 0)
  })
  const court = new T.Mesh(
    new T.PlaneGeometry(32, 2048 / 48),
    new T.MeshStandardMaterial({ map: paint }),
  )
  court.rotation.x = -Math.PI / 2
  court.receiveShadow = true
  scene.add(court)
  const scenery = new T.Group()
  scene.add(scenery)
  const fence = canvasTexture(128, 128, (c) => {
    c.lineWidth = 1.6
    c.strokeStyle = '#142c2e'
    c.beginPath()
    for (let i = -128; i <= 256; i += 16) {
      c.moveTo(i, 0)
      c.lineTo(i + 128, 128)
      c.moveTo(i, 0)
      c.lineTo(i - 128, 128)
    }
    c.stroke()
  })
  fence.wrapS = fence.wrapT = T.RepeatWrapping
  fence.repeat.set(33, 2.4)
  function meshPanel(x: number, z: number, length: number, rot: number) {
    const wire = new T.Mesh(
      new T.PlaneGeometry(length, 1.5),
      new T.MeshBasicMaterial({ map: fence, transparent: true, opacity: 0.56, side: T.DoubleSide }),
    )
    wire.position.set(x, 3.1, z)
    wire.rotation.y = rot
    scenery.add(wire)
  }
  for (const sign of [-1, 1]) {
    box(props, 0x134440, 0, 1.25, 19 * sign, 24, 2.5, 0.15)
    box(props, 0x124339, 12 * sign, 1.25, 0, 0.15, 2.5, 38)
    meshPanel(0, 19 * sign, 24, 0)
    meshPanel(12 * sign, 0, 38, Math.PI / 2)
    for (let i = -12; i <= 12; i += 3) box(props, charcoal, i, 1.96, 19 * sign, 0.085, 3.92, 0.085)
    for (let i = -18; i <= 18; i += 3) box(props, charcoal, 12 * sign, 1.96, i, 0.085, 3.92, 0.085)
    for (const h of [2.5, 3.85]) {
      box(props, charcoal, 0, h, 19 * sign, 24, 0.055, 0.09)
      box(props, charcoal, 12 * sign, h, 0, 0.09, 0.055, 38)
    }
    for (const x of [-7, 7]) {
      box(props, metal, x, 0.23, sign * 1.5, 0.46, 0.46, 0.08)
      box(props, metal, x, 0.23, sign * 0.32, 0.46, 0.46, 0.08)
      box(props, 0xc98c57, x, 0.46, sign * 0.91, 0.57, 0.055, 1.55)
      for (let i = 0; i < 4; i++) {
        box(
          props,
          0xd89a62,
          x + Math.sign(x) * 0.285,
          0.6 + i * 0.11,
          sign * 0.91,
          0.06,
          0.086,
          1.55,
        )
      }
    }
    box(props, charcoal, 6.4 * sign, 0.55, 0, 0.105, 1.1, 0.105)
    box(props, cream, 6.4 * sign, 1.105, 0, 0.108, 0.045, 0.108)
    box(props, charcoal, 9 * sign, 4.25, -17, 0.13, 8.5, 0.13)
    for (let i = -2; i <= 2; i++) {
      box(props, charcoal, sign * 9 + i * 0.45, 8.45, -17, 0.45, 0.58, 0.22)
      box(props, cream, sign * 9 + i * 0.45, 8.45, -16.86, 0.37, 0.45, 0.07)
    }
  }
  const wordmark = canvasTexture(1024, 128, (c) => {
    c.fillStyle = '#e6f2dc'
    c.font = 'italic 900 102px Helvetica Neue, Arial'
    c.textAlign = 'center'
    c.letterSpacing = '12px'
    c.fillText('BASELINE', 512, 103)
  })
  for (const x of [-6, 6]) {
    const sign = new T.Mesh(
      new T.PlaneGeometry(5.8, 0.73),
      new T.MeshBasicMaterial({ map: wordmark, transparent: true, opacity: 0.78 }),
    )
    sign.position.set(x, 1.4, -18.89)
    scene.add(sign)
  }
  const lines: T.Vector3[] = []
  for (let i = -160; i <= 160; i++) {
    const x = i * 0.04
    lines.push(new T.Vector3(x, 0.025, 0), new T.Vector3(x, netHeight(x), 0))
  }
  for (let i = 1; i <= 23; i++) {
    for (let j = -8; j < 8; j++) {
      for (const x of [j * 0.8, (j + 1) * 0.8])
        lines.push(new T.Vector3(x, (netHeight(x) * i) / 23, 0))
    }
  }
  scene.add(
    new T.LineSegments(
      new T.BufferGeometry().setFromPoints(lines),
      new T.LineBasicMaterial({ color: 0x112b38, transparent: true, opacity: 0.61 }),
    ),
  )
  for (let i = -32; i < 32; i++) {
    const x = i * 0.2
    box(props, cream, x + 0.1, netHeight(x + 0.1), 0, 0.202, 0.057, 0.032).rotation.z = Math.atan(
      (netHeight(x + 0.2) - netHeight(x)) / 0.2,
    )
  }
  box(props, cream, 0, 0.46, 0, 0.048, 0.92, 0.048)
  const machine = new T.Group()
  props.add(machine)
  machine.position.set(0, 0, muzzle.z - 0.36)
  box(machine, charcoal, 0, 0.5, 0, 0.54, 0.84, 0.54)
  for (const x of [-0.27, 0.27]) {
    solid(machine, new T.CylinderGeometry(0.15, 0.15, 0.08, 24), charcoal, x, 0.15, 0).rotation.z =
      Math.PI / 2
    box(machine, lemon, x, 0.71, 0, 0.02, 0.08, 0.51)
  }
  box(machine, cream, 0, 1.16, 0, 0.72, 0.74, 0.67)
  box(machine, charcoal, 0, 1.35, 0.344, 0.36, 0.27, 0.022)
  box(machine, lemon, 0, 1.09, 0.344, 0.33, 0.045, 0.022)
  box(machine, charcoal, 0, 1.64, 0, 0.84, 0.24, 0.81)
  for (let i = 0; i < 28; i++)
    oval(
      machine,
      lemon,
      rand() * 0.68 - 0.34,
      1.77 + rand() * 0.06,
      rand() * 0.67 - 0.34,
      0.06,
      0.06,
      0.06,
    )
  const crown = new T.IcosahedronGeometry(1, 1)
  for (let i = 0; i < 125; i++) {
    const x = rand() * 82 - 41,
      z = -20 - rand() * 28
    const treeHeight = 4 + rand() * 10
    const color = [0x22594b, 0x36745a, 0x62915a, 0x336449, 0x527d47][i % 5]
    solid(props, crown, color, x, treeHeight / 2, z, 1 + rand() * 2, treeHeight * 0.52, 2)
    for (let j = 0; j < 4; j++)
      solid(
        props,
        crown,
        color,
        x + rand() * 2 - 1,
        treeHeight * (0.5 + rand() * 0.37),
        z + 1,
        1.2,
        1 + rand() * 2,
        1.7,
      )
  }
  for (const s of [-1, 1])
    for (let i = 0; i < 30; i++) {
      const z = rand() * 44 - 22,
        h = 4 + rand() * 6
      box(props, 0x6e5747, 14 * s, h / 2, z, 0.45, h, 0.45)
      solid(props, crown, i % 2 ? 0x547c3b : 0x2e6941, 14 * s, h, z, 2.2, 3, 3)
    }
  batch(scenery, props)
  const cutaway = [new T.Plane(new T.Vector3(-1, 0, 0), 10.8)]
  return (side: boolean) => {
    scenery.traverse((m) => {
      if (m instanceof T.Mesh) m.material.clippingPlanes = side ? cutaway : null
    })
  }
}
