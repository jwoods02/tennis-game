import {
  base,
  side,
  clamp,
  dt,
  feed,
  launch,
  step,
  target,
  type Ball,
  type Stroke,
} from './court.ts'
import { aim, mark, pose, draw } from './view.ts'

const el = (id: string) => document.getElementById(id)!
const keys = new Set<string>()
let audio: AudioContext
function sound(hz: number, volume: number) {
  if (!audio) return
  const osc = audio.createOscillator(),
    gain = audio.createGain()
  const t = audio.currentTime
  osc.type = 'triangle'
  osc.frequency.setValueAtTime(hz, t)
  osc.frequency.exponentialRampToValueAtTime(hz * 0.35, t + 0.09)
  gain.gain.setValueAtTime(volume, t)
  gain.gain.exponentialRampToValueAtTime(0.001, t + 0.12)
  osc.connect(gain).connect(audio.destination)
  osc.start()
  osc.stop(t + 0.13)
}
let started = false,
  paused = false,
  wide = false,
  inCount = 0,
  total = 0
let x = 0,
  z = 12.25,
  vx = 0,
  vz = 0,
  walk = 0,
  ax = 0,
  az = 0
let ball: Ball | null = null,
  delay = 0.4,
  outgoing = false,
  result = '',
  hitAge = 2
let reach = 1,
  height = 1.25,
  offset = -0.55,
  stroke: Stroke = 'Topspin'
const status = el('status')
function start() {
  if (!started) {
    audio = new AudioContext()
    started = true
    el('start').hidden = true
  }
  paused = false
  status.textContent = result
}
function pause() {
  keys.clear()
  if (started) {
    paused = true
    status.textContent = 'Paused · P to resume'
  }
}
function reset(mode: boolean) {
  wide = mode
  x = vx = vz = ax = az = inCount = total = 0
  z = 12.25
  hitAge = 2
  ball = null
  delay = 0.6
  result = ''
  el('mode').textContent = wide ? '2 · Wide feed' : '1 · Steady feed'
  el('stats').textContent = '0 / 0 in'
  start()
}
document.querySelector('button')!.onclick = start
addEventListener('keydown', (e) => {
  if (e.metaKey || e.ctrlKey || e.altKey) return
  if (e.code === 'Space' || e.code.startsWith('Arrow')) e.preventDefault()
  if (e.repeat) return
  if (e.code === 'KeyP') return paused ? start() : pause()
  if (e.code === 'Digit1' || e.code === 'Digit2')
    return reset(e.code === 'Digit2')
  if (!started && e.code === 'Space') start()
  keys.add(e.code)
})
addEventListener('keyup', (e) => keys.delete(e.code))
addEventListener('blur', pause)
const axis = (a: string, b: string) => Number(keys.has(a)) - Number(keys.has(b))
function finish(message: string, good = false) {
  result = message
  status.textContent = result
  total++
  if (good) inCount++
  el('stats').textContent = `${inCount} / ${total} in`
  delay = 1.05
}
function tick() {
  const dx = axis('KeyD', 'KeyA'),
    dz = axis('KeyS', 'KeyW')
  const speed = 6.4 / Math.max(1, Math.hypot(dx, dz))
  vx += clamp(dx * speed - vx, -32 * dt, 32 * dt)
  vz += clamp(dz * speed - vz, -32 * dt, 32 * dt)
  x = clamp(x + vx * dt, -6, 6)
  z = clamp(z + vz * dt, 8.5, 13.1)
  walk += Math.hypot(vx, vz) * dt * 3
  hitAge += dt
  if (result || !ball) {
    if ((delay -= dt) <= 0) {
      ball = feed((total % 2 ? -1 : 1) * (wide ? 3.35 : 1.04))
      outgoing = false
      result = ''
      status.textContent = ''
      sound(280, 0.13)
    }
  }
  if (!ball) return
  if (!outgoing && !result) {
    ax = clamp(ax + axis('ArrowRight', 'ArrowLeft') * dt * 1.35, -1, 1)
    az = clamp(az + axis('ArrowDown', 'ArrowUp') * dt * 1.4, -1, 1)
    stroke = keys.has('KeyF') ? 'Flat' : keys.has('KeyC') ? 'Slice' : 'Topspin'
    const ready = keys.has('Space') || keys.has('KeyF') || keys.has('KeyC')
    reach = clamp(ball.x - x, -1.53, 1.53)
    offset = clamp(ball.z - z, -0.55, 0.18)
    height = clamp(ball.y, 0.55, 1.65)
    if (
      ready &&
      ball.z >= z - 0.55 &&
      ball.z < z + 0.18 &&
      Math.abs(ball.x - x) < 1.53 &&
      ball.y < 1.85
    ) {
      const shot = target(ball.x, ball.z, ax, az, stroke)
      const stretch = Math.max(0, Math.abs(ball.x - x) - 1.14)
      const late = Math.max(0, offset + 0.4)
      const drift = stretch * 0.95 + late * 0.8
      ball = launch(
        ball,
        shot.x + Math.sign(reach) * drift,
        shot.z + drift,
        stroke,
        shot.speed - stretch * 6,
      )
      hitAge = 0
      outgoing = true
      status.textContent = `${reach > 0 ? 'Forehand' : 'Backhand'} · ${stroke}`
      sound(stroke === 'Slice' ? 470 : 350, 0.52)
    }
  }
  const event = step(ball)
  if (event === 'net') {
    if (!result) finish('Net')
    ball = null
    return
  }
  if (event === 'bounce') {
    sound(180, 0.26)
    if (outgoing && !result) {
      mark.position.set(ball.x, 0.018, ball.z)
      const good = Math.abs(ball.x) <= side + 0.06 && ball.z >= -base - 0.08
      finish(
        good ? `${stroke} · In` : ball.z < -base - 0.08 ? 'Long' : 'Wide',
        good,
      )
    }
  }
  if (!outgoing && !result && ball.z > z + 0.18)
    finish(
      Math.abs(ball.x - x) >= 1.53
        ? 'Out of reach · Move with A / D'
        : 'Hold a shot through contact',
    )
  if (ball.z > 16 || ball.z < -18) ball = null
}
let last = performance.now(),
  acc = 0
function frame(now: number) {
  acc += Math.min((now - last) / 1000, 0.1)
  last = now
  while (acc >= dt) {
    if (started && !paused) tick()
    acc -= dt
  }
  const incoming = ball && !outgoing && !result
  aim.visible = !!incoming
  mark.visible = !!result && outgoing && result !== 'Net'
  const shot = target(x, z, ax, az, stroke)
  aim.position.set(shot.x, 0.017, shot.z)
  const swing =
    hitAge < 0.52
      ? Math.min(hitAge * 5, 1.18)
      : incoming
        ? clamp((ball!.z - z + 0.55) / 3, -0.56, 0)
        : -0.55
  pose(
    x,
    z,
    Math.sin(walk) * Math.min(1, Math.hypot(vx, vz) / 3),
    reach,
    swing,
    height,
    offset,
  )
  draw(ball, x)
  requestAnimationFrame(frame)
}
requestAnimationFrame(frame)
