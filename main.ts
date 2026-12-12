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
  load = 0,
  timing = 0,
  balance = 0,
  feedback = ''
let phase: 'run' | 'load' | 'swing' = 'run'
const meter = el('meter')
function untilContact(b: Ball) {
  const remaining = z - 0.55 - b.z
  if (b.bounces) return remaining / b.vz
  return (6.6 - b.z) / b.vz + (z - 0.55 - 6.6) / (b.vz * b.skid)
}
function ready() {
  phase = 'run'
  ax = az = load = 0
}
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
  if (phase === 'load') ready()
  if (started) {
    paused = true
    status.textContent = 'Paused · P to resume'
  }
}
function reset(mode: boolean) {
  ready()
  outgoing = false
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
  if (!started && e.code === 'Space') return start()
  if (paused) return
  if (e.code === 'Space' && ball && !outgoing && !result && phase === 'run') {
    phase = 'load'
    balance = Math.hypot(vx, vz) / 6.4
  }
  keys.add(e.code)
})
addEventListener('keyup', (e) => {
  keys.delete(e.code)
  if (e.code !== 'Space' || phase !== 'load' || !ball || paused) return
  phase = 'swing'
  timing = 0.14 - untilContact(ball)
  if (timing < -0.16 || timing > 0.16) {
    hitAge = 0
    finish(timing < 0 ? 'Too early · Miss' : 'Too late · Miss')
  }
})
addEventListener('blur', pause)
const axis = (a: string, b: string) => Number(keys.has(a)) - Number(keys.has(b))
function finish(message: string, good = false) {
  ready()
  result = message
  status.textContent = result
  total++
  if (good) inCount++
  el('stats').textContent = `${inCount} / ${total} in`
  delay = 1.05
}
function tick() {
  const dx = clamp(
      axis('KeyD', 'KeyA') + axis('ArrowRight', 'ArrowLeft'),
      -1,
      1,
    ),
    dz = clamp(axis('KeyS', 'KeyW') + axis('ArrowDown', 'ArrowUp'), -1, 1)
  const speed = phase === 'run' ? 6.4 / Math.max(1, Math.hypot(dx, dz)) : 0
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
    if (phase === 'load') {
      load += dt
      ax += clamp(dx - ax, -dt * 5, dt * 5)
      az += clamp(dz - az, -dt * 5, dt * 5)
    }
    const gap = ball.x - x
    reach = clamp(gap, -1.53, 1.53)
    offset = clamp(ball.z - z, -0.55, 0.18)
    height = clamp(ball.y, 0.55, 1.65)
    if (phase === 'swing' && untilContact(ball) <= 0) {
      hitAge = 0
      if (Math.abs(gap) > 1.53 || ball.y > 1.85) {
        finish('Out of reach · Move before loading')
        return
      }
      const shot = target(ball.x, ball.z, ax, az, 'Topspin')
      const stretch = clamp((Math.abs(gap) - 1.08) / 0.45, 0, 1)
      const cramped = clamp((0.62 - Math.abs(gap)) / 0.62, 0, 1)
      const rush = clamp(1 - load / (0.36 + 0.23 * balance), 0, 1)
      const error = timing / 0.16
      const penalty = clamp(
        0.58 * rush + 0.45 * stretch + 0.32 * cramped + 0.65 * error ** 2,
        0,
        1,
      )
      const drift =
        Math.sign(gap) * (error * 1.45 + stretch * 0.55 - cramped * 0.45)
      feedback =
        Math.abs(timing) > 0.06
          ? timing < 0
            ? 'Early'
            : 'Late'
          : stretch > 0.45
            ? 'Stretched'
            : cramped > 0.55
              ? 'Jammed'
              : rush > 0.28
                ? 'Rushed'
                : 'Clean'
      ball = launch(
        ball,
        shot.x + drift,
        shot.z + penalty * 3,
        'Topspin',
        shot.speed * (1 - 0.38 * penalty),
      )
      ready()
      outgoing = true
      status.textContent = `${reach > 0 ? 'Forehand' : 'Backhand'} · ${feedback}`
      sound(350 - penalty * 120, 0.52 - penalty * 0.24)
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
        `${feedback} · ${good ? 'In' : ball.z < -base - 0.08 ? 'Long' : 'Wide'}`,
        good,
      )
    }
  }
  if (!outgoing && !result && ball.z > z + 0.18)
    finish(
      Math.abs(ball.x - x) >= 1.53
        ? 'Out of reach · Move with A / D'
        : phase === 'load'
          ? 'Too late · Release Space'
          : 'Hold Space, then release to swing',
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
  aim.visible = !!incoming && phase !== 'run'
  meter.hidden = !incoming || phase !== 'load' || paused
  if (incoming && !meter.hidden) {
    const progress = clamp((0.6 - untilContact(ball!)) / 0.64, 0, 1)
    el('needle').style.left = `${progress * 100}%`
  }
  mark.visible = !!result && outgoing && result !== 'Net'
  const shot = target(x, z, ax, az, 'Topspin')
  aim.position.set(shot.x, 0.017, shot.z)
  const swing =
    hitAge < 0.52
      ? Math.min(hitAge * 5, 1.18)
      : phase === 'swing'
        ? -0.68 *
          clamp(untilContact(ball!) / Math.max(0.01, 0.14 - timing), 0, 1)
        : -0.16 - 0.52 * clamp(load / 0.35, 0, 1)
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
