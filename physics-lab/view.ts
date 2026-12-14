import * as T from 'three'
import { Vector3 as V } from 'three'
import { createCourt } from './court.ts'
import { athlete } from './athlete.ts'
import { sample, step, type Body, type Plan, type Path, type Shot, type Stroke } from './physics.ts'

type Display = {
  body: Body
  path: Path
  time: number
  setup: Plan
  shot: Shot | null
  ghost: Shot | null
  load: number
  stroke: Stroke
  aim: number
  guides: boolean
  sideView: boolean
  ready: boolean
  done: boolean
}

export function createView(container: HTMLElement, invalidate: () => void) {
  const renderer = new T.WebGLRenderer({ antialias: true })
  const scene = new T.Scene()
  const camera = new T.PerspectiveCamera(45, 1, 0.1, 150)
  renderer.localClippingEnabled = true
  renderer.shadowMap.enabled = true
  renderer.shadowMap.type = T.PCFShadowMap
  const cutaway = createCourt(scene)
  const pose = athlete(scene)
  const canvas = document.createElement('canvas')
  const c = canvas.getContext('2d')!
  container.append(renderer.domElement, canvas)
  let width = 1,
    height = 1
  new ResizeObserver(() => {
    width = container.clientWidth
    height = container.clientHeight
    const scale = Math.min(devicePixelRatio, 1.75)
    renderer.setPixelRatio(scale)
    renderer.setSize(width, height, false)
    canvas.width = width * scale
    canvas.height = height * scale
    c.setTransform(scale, 0, 0, scale, 0, 0)
    camera.aspect = width / height
    invalidate()
  }).observe(container)

  const ground = new T.Plane(new V(0, 1, 0), 0)
  function pick(e: PointerEvent) {
    const ray = new T.Raycaster()
    ray.setFromCamera(
      new T.Vector2((e.offsetX / width) * 2 - 1, 1 - (e.offsetY / height) * 2),
      camera,
    )
    return ray.ray.intersectPlane(ground, new V())
  }
  function project(p: V) {
    const v = p.clone().project(camera)
    return { x: ((v.x + 1) * width) / 2, y: ((1 - v.y) * height) / 2 }
  }
  function scale(p: V) {
    return (
      height /
      (2 *
        Math.tan((camera.fov * Math.PI) / 360) *
        Math.max(1, -p.clone().applyMatrix4(camera.matrixWorldInverse).z))
    )
  }
  function pathLine(path: Path, end: number, color: string, dash: number[], start = 0, weight = 2) {
    c.beginPath()
    const last = Math.min(path.frames.length - 1, Math.round(end / step))
    for (let i = Math.max(0, Math.floor(start / step)); i < last; i += 3) {
      const p = project(path.frames[i].p)
      c.lineTo(p.x, p.y)
    }
    const tail = project(path.frames[last].p)
    c.lineTo(tail.x, tail.y)
    c.strokeStyle = color
    c.lineWidth = weight
    c.setLineDash(dash)
    c.stroke()
    c.setLineDash([])
  }
  function ring(p: V, size: number, color: string, dashed = false) {
    c.beginPath()
    for (let i = 0; i <= 60; i++) {
      const a = (i * Math.PI) / 30
      const point = project(new V(p.x + size * Math.cos(a), 0.016, p.z + size * Math.sin(a)))
      c.lineTo(point.x, point.y)
    }
    c.lineWidth = 2
    c.strokeStyle = color
    if (dashed) c.setLineDash([4, 4])
    c.stroke()
    c.setLineDash([])
    c.fillStyle = color + '24'
    c.fill()
  }
  function ball(p: V) {
    const shadow = project(new V(p.x, 0.02, p.z))
    const r = Math.max(3.8, scale(p) * 0.072)
    c.beginPath()
    c.ellipse(shadow.x, shadow.y, r * 1.22, r * 0.53, 0, 0, Math.PI * 2)
    c.fillStyle = '#10252394'
    c.fill()
    const b = project(p)
    const fill = c.createRadialGradient(b.x - r * 0.4, b.y - r * 0.5, r * 0.03, b.x, b.y, r)
    fill.addColorStop(0, '#fffed4')
    fill.addColorStop(0.6, '#e4ff38')
    fill.addColorStop(1, '#c7ea19')
    c.beginPath()
    c.arc(b.x, b.y, r, 0, Math.PI * 2)
    c.fillStyle = fill
    c.fill()
    c.strokeStyle = '#5b672580'
    c.lineWidth = 1
    c.stroke()
  }
  function draw(d: Display) {
    const { body, time, path, setup, shot, ghost, ready, done } = d
    const out = shot?.out
    const elapsed = shot ? time - shot.time : -1
    const struck = out && elapsed >= 0
    cutaway(d.sideView)
    if (d.sideView) {
      camera.position.set(33, 9, 1.5)
      camera.lookAt(0, 1, 1.5)
      camera.fov = (2 * Math.atan(17.6 / (33 * camera.aspect)) * 180) / Math.PI
    } else {
      const back = Math.max(0, body.p.z - 12.5)
      camera.position.set(body.p.x * 0.49, 6.65, 21.5 + back)
      camera.lookAt(body.p.x * 0.29, 0, 5.2 + back)
      camera.fov = Math.max(44, (2 * Math.atan(0.56 / camera.aspect) * 180) / Math.PI)
    }
    camera.updateProjectionMatrix()
    pose(body, time, d.load, shot, d.stroke)
    renderer.render(scene, camera)
    c.clearRect(0, 0, width, height)
    c.lineCap = 'round'
    if (ghost?.out && ghost !== shot) {
      pathLine(ghost.out, ghost.out.bounceTime, '#ffbf5e', [5, 5])
      if (ghost.out.contacts[0]) ring(ghost.out.contacts[0], 0.21, '#ffbf5e')
    }
    if (d.guides) {
      const marker = new V(setup.idealX, 0, setup.body.p.z)
      if (!struck) {
        pathLine(path, Math.min(path.duration, setup.time), '#f5fffa99', [2, 6], 0, 1.65)
        if (path.contacts[0]) ring(path.contacts[0], 0.28, '#ffffff')
        if (setup.playable) ring(marker, 0.37, '#e1ff8c', true)
        if (ready && setup.playable) ball(setup.at.p)
      }
      const target = new V(d.aim, 0, -9)
      ring(target, 0.58, '#ddff80', true)
      ring(target, 0.1, '#ddff80')
    }
    if (struck) {
      pathLine(out, Math.min(elapsed, out.bounceTime), '#d5ff68', [], 0, 2.4)
      if (elapsed > out.bounceTime) ring(out.contacts[0], 0.28, '#d5ff68')
      const at = done ? Math.min(out.duration, out.bounceTime) : elapsed
      ball(sample(out, at).p)
    } else if (!ready) {
      pathLine(path, time, '#e7ff73b5', [], time - 0.07, 3)
      ball(sample(path, time).p)
    }
  }
  return { draw, canvas, pick }
}
