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
  assist = 0,
  stepLift = 0,
  stepSide = 1,
  movement = 0,
  stance = 0,
  prep = 0,
  setup = 0,
  charge = 0,
  feedback = ''
let phase: 'run' | 'load' | 'swing' = 'run'
const meter = el('meter')
const powerBar = document.createElement('div')
powerBar.style.cssText =
  'position:absolute;top:16px;height:4px;background:#ffbf66;border-radius:3px'
meter.append(powerBar)
const windowSize = () => 0.078 - 0.034 * charge
function untilContact(b: Ball) {
  const remaining = z - 0.55 - b.z
  if (b.bounces) return remaining / b.vz
  return (6.6 - b.z) / b.vz + (z - 0.55 - 6.6) / (b.vz * b.skid)
}
function ready() {
  phase = 'run'
  ax = az = load = assist = charge = 0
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
  movement = stance = prep = setup = stepLift = 0
  reach = 1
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
    assist = 0.56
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
  stepLift = Math.max(0, stepLift - dt * 7)
  movement = Math.max(Math.hypot(vx, vz) / 6.4, movement - dt * 1.65)
  if (outgoing || result || !ball) {
    prep = Math.max(0, prep - dt * 3)
    setup = Math.min(setup, prep)
    stance = Math.max(0, stance - dt * 2)
  }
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
      charge = clamp(load / 0.75, 0, 1)
      ax += clamp(dx - ax, -dt * 5, dt * 5)
      az += clamp(dz - az, -dt * 5, dt * 5)
    }
    const remaining = untilContact(ball)
    const projected = ball.x + ((z - 0.55 - ball.z) * ball.vx) / ball.vz
    const hand =
      Math.abs(projected - x) < 0.1
        ? Math.sign(reach) || 1
        : Math.sign(projected - x)
    if (phase !== 'run' && remaining < 0.64 && assist > 0) {
      const limit = Math.min(assist, dt * 2.65)
      const adjustment = clamp(projected - x - hand * 0.97, -limit, limit)
      x += adjustment
      assist -= Math.abs(adjustment)
      if (Math.abs(adjustment) > 0.005) {
        stepLift = Math.min(1, stepLift + dt * 17)
        stepSide = Math.sign(adjustment)
      }
    }
    const anticipation = clamp((0.84 - remaining) / 0.44, 0, 1)
    const crossing =
      phase === 'run' && Math.abs(projected - x) < 0.72 && Math.abs(vx) > 1
    const desired = crossing ? 0 : Math.max(anticipation, clamp(load * 3, 0, 1))
    prep += clamp(desired - prep, -dt * 4, dt * 4)
    stance += clamp(prep * (1 - movement) - stance, -dt * 4, dt * 2.6)
    const gap = ball.x - x
    reach = hand * clamp(Math.abs(projected - x), 0.1, 1.53)
    offset = clamp(ball.z - z, -0.55, 0.18)
    height = remaining > 0.24 ? 1.18 : clamp(ball.y, 0.55, 1.65)
    setup = prep * (0.6 + 0.4 * charge)
    if (phase === 'swing' && untilContact(ball) <= 0) {
      hitAge = 0
      if (Math.abs(gap) > 1.53 || ball.y > 1.85) {
        finish('Out of reach · Move before loading')
        return
      }
      const shot = target(ball.x, ball.z, ax, az, 'Topspin')
      const stretch = clamp((Math.abs(gap) - 1.08) / 0.45, 0, 1)
      const cramped = clamp((0.62 - Math.abs(gap)) / 0.62, 0, 1)
      const error =
        Math.sign(timing) *
        clamp((Math.abs(timing) - windowSize()) / (0.16 - windowSize()), 0, 1)
      const penalty = clamp(
        0.45 * stretch + 0.38 * cramped + 0.55 * Math.abs(error),
        0,
        1,
      )
      const drift =
        hand * (error * (0.95 + 1.55 * charge) + stretch * 0.65 - cramped * 0.5)
      feedback =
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
      ball = launch(ball, shot.x + drift, shot.z + penalty * 3, 'Topspin', pace)
      ready()
      outgoing = true
      status.textContent = `${reach > 0 ? 'Forehand' : 'Backhand'} · ${feedback} · ${Math.round(pace * 3.6)} km/h`
      sound(270 + pace * 4 - penalty * 120, pace * 0.023 - penalty * 0.18)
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
    const green = (100 * windowSize()) / 0.64
    meter.style.background = `linear-gradient(to right,#103033 ${71.875 - green}%,#caff53 ${71.875 - green}% ${71.875 + green}%,#103033 ${71.875 + green}%)`
    powerBar.style.width = `${charge * 100}%`
    el('needle').style.left = `${progress * 100}%`
  }
  mark.visible = !!result && outgoing && result !== 'Net'
  const shot = target(x, z, ax, az, 'Topspin')
  aim.position.set(shot.x, 0.017, shot.z)
  const swing =
    phase === 'swing'
      ? 1 - clamp(untilContact(ball!) / Math.max(0.01, 0.14 - timing), 0, 1)
      : hitAge < 0.68
        ? 1 + Math.min(1, hitAge / 0.27)
        : 0
  pose(
    x,
    z,
    Math.sin(walk) * Math.min(1, Math.hypot(vx, vz) / 3),
    reach,
    swing,
    height,
    offset,
    prep,
    stance,
    setup,
    clamp((0.68 - hitAge) / 0.34, 0, 1),
    stepLift * stepSide,
  )
  draw(ball, x)
  requestAnimationFrame(frame)
}
requestAnimationFrame(frame)
