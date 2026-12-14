import { Vector3 as V } from 'three'
import {
  base,
  bodyAt,
  clamp,
  feedPath,
  feeds,
  inFront,
  move,
  plan,
  step,
  strike,
  strokes as specs,
  windup,
  type Feed,
  type Shot,
  type Stroke,
} from './physics.ts'
import { createView } from './view.ts'

const el = (name: string) => document.getElementById(name)!
const button = (name: string) => el(name) as HTMLButtonElement
let dirty = true
const invalidate = () => {
  dirty = true
}
const view = createView(el('court'), invalidate)
const dialog = document.querySelector('dialog')!
const preset = el('preset') as HTMLSelectElement
const loop = el('repeat') as HTMLInputElement
const keys = new Set<string>()
const ms = (seconds: number) => Math.round(seconds * 1000) + ' ms'
const signed = (n: number) => (n > 0 ? '+' : '') + n
const spacing = (gap: number) => signed(Math.round(gap * 100)) + ' cm'
const offset = (dt: number) => signed(Math.round(dt * 1000)) + ' ms'
const strokes: Stroke[] = ['Drive', 'Topspin', 'Slice']
const rates = [1, 0.75, 0.5, 0.25]
let spec = { ...feeds['Rally ball'] }
let path = feedPath(spec)
let start = bodyAt(),
  body = bodyAt()
let setup = plan(path, body, 0)
let mode: 'play' | 'set' = 'play'
let state: 'ready' | 'playing' | 'done' = 'ready'
let time = 0,
  repeatIn = 0,
  pressed: number | null = null,
  shot: Shot | null = null
let stroke: Stroke = 'Drive',
  aim = 0,
  preparation = 0.55,
  timing = 0,
  rate = 0
let sequence = 0,
  pin: number | null = null
const history: { id: number; shot: Shot }[] = []
const sliders: Record<string, HTMLInputElement> = {}
let audio: AudioContext | undefined
let padActive = false
const stick = new V()

function enabled(id: string) {
  return el(id).getAttribute('aria-pressed') === 'true'
}
function tone(hz: number, duration: number, volume: number) {
  if (!enabled('sound') || !audio || audio.state !== 'running') return
  const wave = audio.createOscillator(),
    gain = audio.createGain(),
    at = audio.currentTime
  wave.frequency.setValueAtTime(hz, at)
  wave.frequency.exponentialRampToValueAtTime(hz * 0.43, at + duration)
  gain.gain.setValueAtTime(volume, at)
  gain.gain.exponentialRampToValueAtTime(0.0001, at + duration)
  wave.connect(gain).connect(audio.destination)
  wave.start()
  wave.stop(at + duration)
}
function ready() {
  invalidate()
  body = bodyAt(start.p.x, start.p.z)
  setup = plan(path, body, 0)
  state = 'ready'
  pressed = null
  time = 0
  accumulator = 0
  shot = null
  el('verdict').hidden = true
}
function begin() {
  if (dialog.open || path.clearance < 0) return
  if (enabled('sound') && window.AudioContext) {
    audio ??= new AudioContext()
    if (audio.state === 'suspended') void audio.resume()
  }
  ready()
  state = 'playing'
  if (mode === 'set') {
    pressed = setup.cue + timing - preparation
    shot = strike(path, setup, { stroke, aim, prep: preparation, error: timing })
  }
  tone(350, 0.095, 0.13)
}
function hold() {
  if (mode !== 'play' || dialog.open || path.clearance < 0) return
  if (state !== 'playing') begin()
  if (pressed !== null || shot) return
  pressed = time
  setup = plan(path, body, time)
}
function release() {
  if (pressed === null || shot || mode !== 'play' || state !== 'playing') return
  shot = strike(path, setup, { stroke, aim, prep: time - pressed, error: time - setup.cue })
}
function stop() {
  ready()
  keys.clear()
}
function tick() {
  if (state !== 'playing') return
  const previous = time
  time += step
  if (pressed === null) {
    move(body, direction(), step)
    setup = plan(path, body, time)
  } else move(body, new V(), step)
  if (time >= path.bounceTime && previous < path.bounceTime) tone(190, 0.11, 0.23)
  if (!shot && time > setup.cue + windup) {
    shot = strike(path, setup, {
      stroke,
      aim,
      prep: pressed === null ? 0 : time - pressed,
      error: time - setup.cue,
    })
    if (pressed === null) shot.feedback = 'Hold Space to prepare'
  }
  if (!shot) return
  const elapsed = time - shot.time
  if (shot.out && elapsed >= 0 && elapsed < step) tone(580, 0.105, 0.29)
  const out = shot.out
  if (out && elapsed >= out.bounceTime && elapsed - out.bounceTime < step) tone(200, 0.12, 0.2)
  const end = out ? Math.min(out.duration, out.bounceTime) + 0.32 : 0.44
  if (elapsed < end) return
  state = 'done'
  repeatIn = 1.8
  history.unshift({ id: ++sequence, shot })
  if (history.length > 40) {
    const last = history.at(-1)!
    history.splice(last.id === pin ? -2 : -1, 1)
  }
  el('verdict').hidden = false
  el('result').textContent = shot.result + (out ? ' · ' + pace(shot) + ' km/h' : '')
  el('result').style.color = shot.result === 'In' ? 'var(--lime)' : '#ffba92'
  el('feedback').textContent = shot.feedback
  const incoming = shot.ball
  const part = Math.abs(incoming.v.y) < 0.7 ? 'Near peak' : incoming.v.y > 0 ? 'Rising' : 'Falling'
  const net =
    out && out.netTime < out.bounceTime
      ? ' · ' +
        Math.round(Math.abs(out.clearance) * 100) +
        (out.clearance < 0 ? ' cm below tape' : ' cm over net')
      : ''
  el('detail').textContent = out ? part + ' at ' + incoming.p.y.toFixed(2) + ' m' + net : ''
  renderHistory()
}

function pace(s: Shot) {
  return Math.round(s.out!.frames[0].v.length() * 3.6)
}
function renderHistory() {
  invalidate()
  el('count').textContent = String(sequence)
  el('empty').hidden = !!history.length
  button('clear').disabled = !history.length
  el('ghost').textContent = pin === null ? 'Show previous' : 'Show #' + pin
  const rows = el('rows')
  rows.replaceChildren()
  for (const { id, shot: s } of history) {
    const tr = document.createElement('tr')
    const out = s.out,
      landing = out?.contacts[0],
      { error, prep, stroke } = s.request
    const units = out
      ? Math.round(
          (out.frames[0].spin.dot(new V(0, 1, 0).cross(out.frames[0].v).normalize()) * 30) /
            Math.PI,
        )
      : 0
    const cells = [
      id,
      s.result,
      stroke,
      spacing(s.spacing),
      s.setup.playable ? s.ball.p.y.toFixed(2) + ' m' : '—',
      ms(prep),
      offset(error),
      out ? pace(s) + ' km/h' : '—',
      out ? units + ' rpm' : '—',
      out && out.netTime < out.bounceTime ? Math.round(out.clearance * 100) + ' cm' : '—',
      landing ? (-landing.z).toFixed(2) + ' m' : '—',
      landing ? landing.x.toFixed(2) + ' m' : '—',
    ]
    cells.forEach((value, i) => {
      const td = tr.insertCell()
      td.textContent = String(value)
      if (i === 1) td.className = s.result === 'In' ? 'good' : 'bad'
    })
    const select = document.createElement('button')
    select.className = 'link'
    select.textContent = id === pin ? 'Unpin' : 'Pin'
    select.disabled = !out
    select.onclick = () => {
      pin = pin === id ? null : id
      el('ghost').setAttribute('aria-pressed', 'true')
      renderHistory()
    }
    tr.insertCell().append(select)
    tr.classList.toggle('pinned', id === pin)
    rows.append(tr)
  }
}
function clearHistory() {
  history.length = 0
  sequence = 0
  pin = null
  renderHistory()
}
function slider(
  parent: string,
  id: string,
  label: string,
  min: number,
  max: number,
  increment: number,
  value: number,
  format: (n: number) => string,
  change: (n: number) => void,
) {
  const wrap = document.createElement('label')
  wrap.className = 'slider'
  wrap.innerHTML = '<span class="pair">' + label + '<output></output></span><input type="range">'
  const input = wrap.querySelector('input')!,
    output = wrap.querySelector('output')!
  sliders[id] = input
  Object.assign(input, { id, min, max, step: increment, value })
  input.setAttribute('aria-label', label)
  function display() {
    input.style.setProperty('--value', (100 * (+input.value - min)) / (max - min) + '%')
    output.textContent = format(+input.value)
    input.setAttribute('aria-valuetext', output.textContent)
  }
  input.oninput = () => {
    display()
    change(+input.value)
  }
  input.onchange = display
  display()
  el(parent).append(wrap)
}
function updateFeed() {
  path = feedPath(spec)
  clearHistory()
  ready()
}
function loadFeed(name: string) {
  spec = { ...feeds[name] }
  preset.value = name
  for (const k of Object.keys(spec) as (keyof Feed)[]) {
    sliders[k].value = String(spec[k])
    sliders[k].dispatchEvent(new Event('change'))
  }
  updateFeed()
}
for (const name of Object.keys(feeds)) preset.add(new Option(name, name))
const custom = new Option('Custom feed', 'custom')
custom.disabled = true
preset.add(custom)
preset.onchange = () => {
  loadFeed(preset.value)
  preset.blur()
}
function machine(
  id: keyof Feed,
  label: string,
  min: number,
  max: number,
  increment: number,
  format: (n: number) => string,
) {
  slider('sliders', id, label, min, max, increment, spec[id], format, (n) => {
    spec[id] = n
    preset.value = 'custom'
    updateFeed()
  })
}
machine('speed', 'Speed', 70, 115, 1, (n) => n + ' km/h')
machine('spin', 'Spin', -1200, 3500, 50, (n) => n.toLocaleString('en-GB') + ' rpm')
machine('depth', 'Bounce depth', 5, 10, 0.1, (n) => n.toFixed(1) + ' m')
machine('width', 'Width', -3.5, 3.5, 0.1, (n) =>
  n === 0 ? 'Centre' : Math.abs(n).toFixed(1) + ' m ' + (n < 0 ? 'left' : 'right'),
)
slider(
  'aimControl',
  'aim',
  'Aim',
  -3.8,
  3.8,
  0.1,
  0,
  (n) => (n === 0 ? 'Centre' : Math.abs(n).toFixed(1) + ' m ' + (n < 0 ? 'left' : 'right')),
  (n) => {
    aim = n
    ready()
  },
)
slider(
  'program',
  'duration',
  'Preparation',
  0,
  700,
  10,
  550,
  (n) => n + ' ms',
  (n) => {
    preparation = n / 1000
    ready()
  },
)
slider(
  'program',
  'error',
  'Release offset',
  -200,
  200,
  5,
  0,
  (n) => signed(n) + ' ms',
  (n) => {
    timing = n / 1000
    ready()
  },
)
function pickStroke(index: number) {
  stroke = strokes[index]
  el('strokes')
    .querySelectorAll('button')
    .forEach((b, i) => b.setAttribute('aria-pressed', String(i === index)))
  ready()
}
el('strokes')
  .querySelectorAll('button')
  .forEach((b, i) => (b.onclick = () => pickStroke(i)))
el('modes')
  .querySelectorAll('button')
  .forEach(
    (b) =>
      (b.onclick = () => {
        mode = b.dataset.mode as typeof mode
        el('modes')
          .querySelectorAll('button')
          .forEach((m) => m.setAttribute('aria-pressed', String(m === b)))
        el('program').hidden = mode === 'play'
        ready()
        hints()
      }),
  )
button('reset').onclick = () => {
  start = bodyAt()
  loadFeed('Rally ball')
}
button('clear').onclick = () => {
  clearHistory()
  ready()
}
button('feed').onclick = begin
function place(x: number, z: number) {
  start = bodyAt(clamp(x, -5.5, 5.5), clamp(z, 5.8, 16))
  ready()
}
el('steps')
  .querySelectorAll('button')
  .forEach(
    (b) =>
      (b.onclick = () => {
        place(
          start.p.x + Number(b.dataset.x ?? 0) * 0.1,
          start.p.z + Number(b.dataset.z ?? 0) * 0.1,
        )
      }),
  )
button('align').onclick = () => {
  let z = start.p.z
  if (!plan(path, start, 0).playable) {
    const peak = path.frames.slice(Math.ceil(path.bounceTime / step)).find((f) => f.v.y <= 0)
    if (!peak) return
    z = clamp(peak.p.z + inFront, 5.8, 16)
  }
  place(plan(path, bodyAt(0, z), 0).idealX, z)
}
button('help').onclick = () => {
  keys.clear()
  dialog.showModal()
}
button('close').onclick = () => dialog.close()
for (const id of ['guides', 'sound', 'ghost'])
  button(id).onclick = () => {
    button(id).setAttribute('aria-pressed', String(!enabled(id)))
    invalidate()
  }
let sideView = false
button('camera').onclick = () => {
  sideView = !sideView
  el('camera').textContent = sideView ? 'Side' : 'Behind'
  invalidate()
}
button('rate').onclick = () => {
  rate = (rate + 1) % rates.length
  el('rate').textContent = rates[rate] + '×'
}
function hints() {
  const choices = [
    [padActive ? 'Y' : 'Enter', 'Feed again'],
    [padActive ? 'Stick' : 'W A S D', 'Move'],
  ]
  if (mode === 'play')
    choices.push([padActive ? 'A' : 'Space', 'Hold to prepare, release in green'])
  else choices.push(['Set timing', 'Automatic swing'])
  el('hints').innerHTML = choices
    .map(([k, text]) => '<span><kbd>' + k + '</kbd> ' + text + '</span>')
    .join('')
  if (matchMedia('(pointer: coarse)').matches && !padActive)
    el('hints').textContent =
      'Tap the court to set your feet.' +
      (mode === 'play' ? ' After feeding, hold the court and lift in green.' : '')
}
function direction() {
  const down = (key: string, alt: string) => Number(keys.has(key) || keys.has(alt))
  return stick
    .clone()
    .add(
      new V(
        down('KeyD', 'ArrowRight') - down('KeyA', 'ArrowLeft'),
        0,
        down('KeyS', 'ArrowDown') - down('KeyW', 'ArrowUp'),
      ),
    )
}
const commands = [
  'Enter',
  'Space',
  'KeyR',
  'KeyG',
  'KeyC',
  'KeyV',
  'Escape',
  'Digit1',
  'Digit2',
  'Digit3',
  'KeyA',
  'KeyS',
  'KeyD',
  'KeyW',
  'ArrowDown',
  'ArrowUp',
  'ArrowRight',
  'ArrowLeft',
]
addEventListener('keydown', (e) => {
  if (dialog.open || e.metaKey || e.ctrlKey || e.altKey || !commands.includes(e.code)) return
  if (e.target instanceof HTMLSelectElement && !e.code.startsWith('Key')) return
  if (e.target === loop && e.code === 'Space' && loop.matches(':focus-visible')) return
  if (e.target instanceof HTMLInputElement && e.code.startsWith('Arrow')) return
  if (
    e.target instanceof HTMLButtonElement &&
    e.code === 'Enter' &&
    e.target.matches(':focus-visible')
  )
    return
  e.preventDefault()
  if (e.repeat) return
  keys.add(e.code)
  if (e.code === 'Enter' || e.code === 'KeyR') begin()
  if (e.code === 'Space') hold()
  if (e.code === 'Escape') stop()
  if (e.code === 'KeyC') button('camera').click()
  if (e.code === 'KeyG') button('guides').click()
  if (e.code === 'KeyV') button('rate').click()
  if (e.code.startsWith('Digit')) pickStroke(+e.code.at(-1)! - 1)
})
addEventListener('keyup', (e) => {
  keys.delete(e.code)
  if (e.code === 'Space') release()
})
addEventListener('blur', () => {
  keys.clear()
  if (state === 'playing') stop()
})
document.addEventListener('pointerup', (e) => {
  if (e.target instanceof HTMLElement && e.target.closest('button'))
    (e.target.closest('button') as HTMLButtonElement).blur()
})
view.canvas.onpointerdown = (e) => {
  if (state === 'playing') {
    view.canvas.setPointerCapture(e.pointerId)
    hold()
    return
  }
  const ground = view.pick(e)
  if (!ground) return
  place(ground.x, ground.z)
}
view.canvas.onpointerup = release
view.canvas.onpointercancel = stop
let padButtons: boolean[] = []
function gamepad() {
  const pad = navigator.getGamepads?.().find((g) => g?.connected)
  if (padActive !== !!pad) {
    padActive = !!pad
    hints()
  }
  stick.set(0, 0, 0)
  if (!pad) {
    padButtons = []
    return
  }
  stick.set(pad.axes[0] || 0, 0, pad.axes[1] || 0)
  if (stick.length() < 0.17) stick.set(0, 0, 0)
  const buttons = pad.buttons.map((b) => b.pressed)
  const hit = (i: number) => buttons[i] && !padButtons[i]
  if (hit(3)) begin()
  if (hit(0)) hold()
  if (!buttons[0] && padButtons[0]) release()
  if (hit(1)) stop()
  if (hit(4) || hit(5)) pickStroke((strokes.indexOf(stroke) + (hit(4) ? 2 : 1)) % 3)
  padButtons = buttons
}

function display() {
  const running = state === 'playing'
  const positioned = setup.playable
  const dist = setup.idealX - setup.body.p.x
  const error = shot ? shot.request.error : time - setup.cue
  const finished = shot && time >= setup.cue + error
  const prep =
    pressed === null ? 0 : Math.max(0, finished && shot ? shot.request.prep : time - pressed)
  const charge = clamp(prep / specs[stroke].maxLoad, 0, 1)
  const delta = finished ? error : time - setup.cue
  el('xPos').textContent = start.p.x.toFixed(2) + ' m'
  el('zPos').textContent = (start.p.z - base).toFixed(2) + ' m'
  el('prep').textContent = ms(prep)
  el('spacing').textContent = positioned
    ? Math.abs(dist) < 0.08
      ? 'Centred'
      : spacing(dist)
    : setup.at.p.z < (path.contacts[0]?.z ?? 0)
      ? 'Step back'
      : 'Step in'
  el('spacing').className = positioned && Math.abs(dist) < 0.15 ? 'good' : 'bad'
  el('gap').style.left = clamp(50 + dist * 68, 1, 99) + '%'
  el('charge').style.width = charge * 100 + '%'
  el('release').textContent = finished
    ? offset(error)
    : running
      ? delta < 0
        ? ms(-delta)
        : 'Release!'
      : mode === 'play'
        ? 'Hold Space'
        : offset(timing)
  el('release').className = finished ? (Math.abs(error) < 0.06 ? 'good' : 'bad') : ''
  const mark = state === 'ready' && mode === 'set' ? timing : delta
  const percent =
    mark < -0.06
      ? 62 * clamp(1 + (mark + 0.06) / Math.max(0.1, setup.cue - 0.06), 0, 1)
      : 71 + mark * 150
  el('marker').style.left = clamp(percent, 1, 99) + '%'
  const invalid = path.clearance < 0
  el('phase').textContent = invalid
    ? 'Feed hits net · Adjust spin or speed'
    : state === 'ready'
      ? 'Ready'
      : state === 'done'
        ? 'Shot ' + sequence
        : finished
          ? 'Swing'
          : pressed !== null && time >= pressed
            ? 'Preparing'
            : mode === 'set'
              ? 'Automatic'
              : 'Incoming'
  button('feed').disabled = invalid
  button('align').disabled = invalid
  const reference =
    pin === null
      ? history.find((item) => item.shot !== shot && item.shot.out)
      : history.find((item) => item.id === pin)
  view.draw({
    body,
    path,
    time,
    shot,
    setup,
    stroke,
    aim,
    load: charge,
    ghost: enabled('ghost') ? (reference?.shot ?? null) : null,
    ready: state === 'ready',
    done: state === 'done',
    guides: enabled('guides'),
    sideView,
  })
}
let last = performance.now(),
  accumulator = 0
function frame(now: number) {
  const dt = Math.min(0.1, (now - last) / 1000)
  last = now
  if (!dialog.open && !document.hidden) {
    gamepad()
    if (state === 'playing') {
      invalidate()
      accumulator += dt * rates[rate]
      while (accumulator >= step) {
        tick()
        accumulator -= step
      }
    } else {
      accumulator = 0
      const input = direction()
      if (input.lengthSq() > 0 && state === 'done') ready()
      if (state === 'ready' && (input.lengthSq() || body.v.lengthSq())) {
        invalidate()
        move(body, input, dt)
        start = bodyAt(body.p.x, body.p.z)
        setup = plan(path, body, 0)
      }
      if (state === 'done' && loop.checked && (repeatIn -= dt) <= 0) begin()
    }
    if (dirty) {
      display()
      dirty = false
    }
  }
  requestAnimationFrame(frame)
}
hints()
renderHistory()
requestAnimationFrame(frame)
