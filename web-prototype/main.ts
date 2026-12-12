import {
  base,
  side,
  clamp,
  dt,
  feed,
  intercept,
  step,
  target,
  type Ball,
} from './court.ts'
import { aim, mark, pose, draw, opponentPose, rallyView } from './view.ts'
import {
  accelerate,
  Opponent,
  strike,
  windowSize,
  setupDepth,
  playerAim,
} from './rally.ts'
import * as log from './playtest.ts'
import { netLimit, netFeed, volley, volleyTarget } from './net.ts'

const el = (id: string) => document.getElementById(id)!
const keys = new Set<string>()
const directions = new Set([
  'KeyW',
  'KeyA',
  'KeyS',
  'KeyD',
  'ArrowUp',
  'ArrowLeft',
  'ArrowDown',
  'ArrowRight',
])
const heldDirections = () =>
  [...keys]
    .filter((k) => directions.has(k))
    .sort()
    .join(',')
let heldAim = ''
let audio: AudioContext
let noise: AudioBuffer
function texture(frequency: number, volume: number, length: number) {
  if (!audio) return
  if (!noise) {
    noise = audio.createBuffer(
      1,
      Math.ceil(audio.sampleRate * 0.18),
      audio.sampleRate,
    )
    const samples = noise.getChannelData(0)
    for (let i = 0; i < samples.length; i++) samples[i] = Math.random() * 2 - 1
  }
  const source = audio.createBufferSource(),
    filter = audio.createBiquadFilter(),
    envelope = audio.createGain()
  source.buffer = noise
  filter.type = 'bandpass'
  filter.frequency.value = frequency
  const t = audio.currentTime
  envelope.gain.setValueAtTime(volume, t)
  envelope.gain.exponentialRampToValueAtTime(0.001, t + length)
  source.connect(filter).connect(envelope).connect(audio.destination)
  source.start()
}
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
  mode = 3,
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
  aimSeconds = 0,
  aimSide = 0,
  preferredZ = z,
  assist = 0,
  stepLift = 0,
  stepSide = 1,
  movement = 0,
  stance = 0,
  prep = 0,
  setup = 0,
  charge = 0
let rival = new Opponent(),
  hits = 0,
  markAge = 2,
  feedback = ''
let phase: 'run' | 'load' | 'swing' = 'run'
let airShot: 'ground' | 'volley' | 'overhead' = 'ground'
const human = () => ({ x, z, vx, vz })
const cpu = () => ({ x: rival.x, z: rival.z, vx: rival.vx, vz: rival.vz })
const meter = el('meter')
const powerBar = document.createElement('div')
powerBar.style.cssText =
  'position:absolute;top:16px;height:4px;background:#ffbf66;border-radius:3px'
meter.append(powerBar)
function untilContact(b: Ball) {
  return intercept(b, z - 0.55).time
}
function ready() {
  phase = 'run'
  ax = az = load = assist = charge = aimSeconds = aimSide = 0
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
  heldAim = ''
  if (ball && !result && !paused) log.record('pause', { phase })
  if (phase === 'load') ready()
  if (started) {
    paused = true
    status.textContent = 'Paused · Esc or P to resume'
  }
}
function positions() {
  heldAim = ''
  rival = new Opponent()
  hits = 0
  x = vx = vz = 0
  z = mode === 4 ? 4 : 12.25
  airShot = 'ground'
  hitAge = markAge = 2
  movement = stance = prep = setup = stepLift = 0
  reach = 1
}
function score() {
  el('stats').textContent =
    mode === 3
      ? `You ${inCount} – ${total - inCount} CPU · ${hits} shot${hits === 1 ? '' : 's'}`
      : `${inCount} / ${total} in`
}
function reset(next: number) {
  log.newRound()
  ready()
  outgoing = false
  mode = next
  positions()
  rallyView(mode === 3)
  inCount = total = 0
  ball = null
  delay = 0.6
  result = ''
  el('mode').textContent = [
    '',
    'Steady feed',
    'Wide feed',
    'Rally',
    'Net practice',
  ][mode]
  score()
  start()
}
rallyView(true)
score()
document.querySelector('button')!.onclick = start
addEventListener('keydown', (e) => {
  if (e.metaKey || e.ctrlKey || e.altKey) return
  if (e.code === 'Space' || e.code.startsWith('Arrow')) e.preventDefault()
  if (e.repeat) return
  if (e.code === 'KeyP' || e.code === 'Escape')
    return paused ? start() : pause()
  if (/^Digit[1234]$/.test(e.code)) return reset(Number(e.code.slice(-1)))
  if (!started && e.code === 'Space') return start()
  if (paused) return
  if (directions.has(e.code)) heldAim = ''
  if (e.code === 'Space' && ball && !outgoing && !result && phase === 'run') {
    phase = 'load'
    preferredZ = setupDepth(ball, x, z)
    log.respond('load')
    log.record('load', {
      human: human(),
      preferredZ,
      remainingMs: untilContact(ball) * 1000,
    })
    assist = 0.56
  }
  keys.add(e.code)
})
addEventListener('keyup', (e) => {
  keys.delete(e.code)
  if (directions.has(e.code)) heldAim = ''
  if (e.code !== 'Space' || phase !== 'load' || !ball || paused) return
  const incoming = intercept(ball, z - 0.55)
  if (!incoming.ball.bounces && incoming.ball.y > 2.65 && incoming.time > 0.3) {
    log.record('leaveLob')
    ready()
    return
  }
  phase = 'swing'
  heldAim = heldDirections()
  timing = 0.14 - untilContact(ball)
  log.record('release', {
    human: human(),
    loadMs: load * 1000,
    charge,
    timingMs: timing * 1000,
    aim: [ax, az],
  })
  if (timing < -0.16 || timing > 0.16) {
    hitAge = 0
    finish(timing < 0 ? 'Too early · Miss' : 'Too late · Miss')
  }
})
addEventListener('blur', pause)
const axis = (a: string, b: string) => Number(keys.has(a)) - Number(keys.has(b))
function finish(message: string, good = false) {
  if (result) return
  result =
    mode === 3 ? `${good ? 'Your point' : 'CPU point'} · ${message}` : message
  status.textContent = result
  total++
  if (good) inCount++
  log.record('end', {
    human: human(),
    cpu: cpu(),
    ball: ball && { ...ball },
    phaseAtEnd: phase,
  })
  log.savePoint(mode, total, inCount, message, good)
  ready()
  score()
  delay = mode === 3 ? 1.55 : 1.05
}
function tick() {
  const dx = clamp(
      axis('KeyD', 'KeyA') + axis('ArrowRight', 'ArrowLeft'),
      -1,
      1,
    ),
    dz = clamp(axis('KeyS', 'KeyW') + axis('ArrowDown', 'ArrowUp'), -1, 1)
  const grace = heldAim !== '' && hitAge < 0.24 && heldAim === heldDirections()
  if (heldAim && hitAge >= 0.24 && outgoing && phase === 'run') {
    if (!result) log.record('heldAimExpired', { human: human(), dx, dz })
    heldAim = ''
  }
  const moving = phase === 'run' && !(mode === 3 && result) && !grace
  if (ball && !result)
    log.clock(moving ? dx : 0, moving ? dz : 0, !outgoing && phase === 'run')
  const adjust =
    phase === 'load' && ball && untilContact(ball) > 0.23
      ? clamp((preferredZ - z) * 1.6, -0.46, 0.46)
      : 0
  const velocity = accelerate(vx, vz, moving ? dx : 0, moving ? dz : adjust)
  vx = velocity.vx
  vz = velocity.vz
  x = clamp(x + vx * dt, -6, 6)
  z = clamp(z + vz * dt, netLimit, 13.1)
  if (z === netLimit || z === 13.1) vz = 0
  const lastStep = Math.floor(walk / Math.PI)
  walk += Math.hypot(vx, vz) * dt * 3
  if (Math.floor(walk / Math.PI) !== lastStep)
    texture(850, 0.015 * Math.hypot(vx, vz), 0.095)
  hitAge += dt
  markAge += dt
  stepLift = Math.max(0, stepLift - dt * 7)
  movement = Math.max(Math.hypot(vx, vz) / 6.4, movement - dt * 1.65)
  if (outgoing || result || !ball) {
    prep = Math.max(0, prep - dt * 3)
    setup = Math.min(setup, prep)
    stance = Math.max(0, stance - dt * 2)
  }
  if (result || !ball) {
    if ((delay -= dt) <= 0) {
      if (mode === 3) {
        positions()
        rival.hitAge = 0
        score()
      }
      ball =
        mode === 4
          ? netFeed(total)
          : feed((total % 2 ? -1 : 1) * (mode === 2 ? 3.35 : 1.04))
      log.flight('feed', ball, human(), cpu(), z)
      outgoing = false
      result = ''
      status.textContent = ''
      sound(280, 0.13)
    }
  }
  if (!ball) return
  if (mode === 3 && !result) {
    const reply = rival.update(ball, outgoing, x, vx, z, vz)
    if (reply === 'miss') {
      log.record('cpuMiss', rival.lastShot)
      finish('Winner', true)
    } else if (reply) {
      ball = reply
      log.flight('cpu', ball, human(), cpu(), z, rival.lastShot)
      outgoing = false
      hits++
      score()
      status.textContent = `CPU · ${rival.lastShot.feedback} · ${Math.round(Math.hypot(ball.vx, ball.vz) * 3.6)} km/h`
      sound(260 + 110 * rival.power, 0.25 + 0.19 * rival.power)
      texture(1900, 0.19, 0.074)
    }
  }
  if (!outgoing && !result) {
    if (phase === 'load') {
      load += dt
      if (dx !== aimSide) aimSeconds = 0
      aimSide = dx
      if (dx) aimSeconds += dt
      charge = clamp(load / 0.75, 0, 1)
      ax += clamp(dx - ax, -dt * 5, dt * 5)
      az += clamp(dz - az, -dt * 5, dt * 5)
    }
    const prediction = intercept(ball, z - 0.55)
    const remaining = prediction.time
    airShot = prediction.ball.bounces
      ? 'ground'
      : prediction.ball.y > 1.85
        ? 'overhead'
        : 'volley'
    const projected = ball.x + ((z - 0.55 - ball.z) * ball.vx) / ball.vz
    const hand =
      Math.abs(projected - x) < 0.1
        ? Math.sign(reach) || 1
        : Math.sign(projected - x)
    if (phase !== 'run' && remaining < 0.64 && assist > 0) {
      const limit = Math.min(assist, dt * 2.65)
      const adjustment = clamp(
        projected - x - hand * (airShot === 'overhead' ? 0.42 : 0.97),
        -limit,
        limit,
      )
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
    height = clamp(prediction.ball.y, 0.48, airShot === 'ground' ? 1.78 : 2.52)
    setup = prep * (0.6 + 0.4 * charge)
    if (phase === 'swing' && remaining <= 0) {
      hitAge = 0
      if (!ball.bounces && ball.y > 2.65) {
        finish('Lob · Retreat sooner')
        return
      }
      if (
        Math.abs(gap) > (airShot === 'overhead' ? 1.1 : 1.53) ||
        (ball.bounces && ball.y > 1.85)
      ) {
        finish('Out of reach · Move before loading')
        return
      }
      const shot = ball.bounces
        ? strike(ball, x, ax, az, charge, timing, { aimSeconds })
        : volley(ball, x, ax, az, charge, timing)
      const { pace } = shot
      feedback = shot.feedback
      ball = shot.ball
      log.flight('human', ball, human(), cpu(), rival.z, {
        feedback,
        stroke: airShot,
        contact: shot.contact,
        aimMs: aimSeconds * 1000,
        aim: [ax, az],
        timingMs: timing * 1000,
        charge,
        loadMs: load * 1000,
        gap,
        heldAim: !!heldAim,
      })
      if (mode === 3) {
        rival.read(ball)
        hits++
        score()
      }
      ready()
      outgoing = true
      status.textContent = `${reach > 0 ? 'Forehand' : 'Backhand'} · ${feedback} · ${Math.round(pace * 3.6)} km/h`
      sound(airShot === 'volley' ? 510 : 270 + pace * 4, pace * 0.018)
      texture(
        airShot === 'overhead' ? 2600 : 1600,
        0.012 * pace,
        airShot === 'volley' ? 0.045 : 0.095,
      )
    }
  }
  const event = step(ball)
  if (event === 'net') {
    if (!result) finish('Net', !outgoing)
    ball = null
    return
  }
  if (event === 'bounce') {
    sound(180, 0.26)
    texture(640, 0.16, 0.085)
    if (!result) {
      log.record('bounce', { x: ball.x, z: ball.z, number: ball.bounces })
      mark.position.set(ball.x, 0.018, ball.z)
      markAge = 0
      const long = Math.abs(ball.z) > base + 0.08
      const good = Math.abs(ball.x) <= side + 0.06 && !long
      if (ball.bounces === 2) finish('Double bounce', outgoing)
      else if (!good) finish(long ? 'Long' : 'Wide', !outgoing)
      else if (mode !== 3 && outgoing) finish(`${feedback} · In`, true)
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
    const green =
      (100 * (airShot === 'ground' ? windowSize(charge) : 0.055)) / 0.64
    el('netCue').textContent =
      airShot === 'ground'
        ? ''
        : height >= 2.52 && intercept(ball!, z - 0.55).ball.y > 2.65
          ? 'Release and retreat'
          : airShot === 'overhead'
            ? 'Overhead'
            : 'Volley'
    meter.style.background = `linear-gradient(to right,#103033 ${71.875 - green}%,#caff53 ${71.875 - green}% ${71.875 + green}%,#103033 ${71.875 + green}%)`
    powerBar.style.width = `${charge * 100}%`
    el('needle').style.left = `${progress * 100}%`
  }
  mark.visible = markAge < 0.55
  const shot =
    airShot === 'ground'
      ? target(x, z, playerAim(ax), az, 'Topspin')
      : volleyTarget(ax, az)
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
    airShot,
  )
  if (mode === 3) {
    const age = rival.hitAge
    const running = Math.min(1, Math.hypot(rival.vx, rival.vz) / 3)
    opponentPose(
      rival.x,
      rival.z,
      Math.sin(rival.walk) * running,
      rival.reach,
      age < 0.68
        ? 1 + Math.min(1, age / 0.27)
        : outgoing
          ? rival.forwardSwing
          : 0,
      rival.height,
      -0.55,
      rival.prep,
      rival.prep * (1 - running),
      rival.prep * (0.42 + 0.58 * rival.power),
      clamp((0.68 - age) / 0.34, 0, 1),
      0,
    )
  }
  el('cpuPower').hidden =
    mode !== 3 || !outgoing || !!result || paused || !rival.power
  el('cpuBar').style.width = `${rival.power * 100}%`
  draw(ball, x)
  requestAnimationFrame(frame)
}
requestAnimationFrame(frame)
