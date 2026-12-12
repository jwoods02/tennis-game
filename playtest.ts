/// <reference types="vite/client" />
import { dt, intercept, type Ball } from './court.ts'

const session = crypto.randomUUID()
let round = 0,
  ticks = 0,
  incomingAt = 0
let events: Record<string, unknown>[] = []
let movement = '',
  responded = false
const ms = () => Math.round(ticks * dt * 1000)

export function newRound() {
  round++
}
export function record(event: string, details: object = {}) {
  events.push({ ms: ms(), event, ...details })
}
export function clock(dx: number, dz: number, incoming: boolean) {
  ticks++
  const next = `${dx},${dz}`
  if (next === movement) return
  movement = next
  if (incoming && !responded) respond(dx || dz ? 'move' : 'stop')
  record('movement', { dx, dz })
}
export function respond(action: string) {
  if (responded) return
  responded = true
  record('firstInput', { action, afterMs: ms() - incomingAt })
}
export function flight(
  hitter: 'feed' | 'cpu' | 'human',
  ball: Ball,
  human: object,
  cpu: object,
  z: number,
  details: object = {},
) {
  if (hitter === 'feed') {
    events = []
    ticks = 0
    movement = '0,0'
  }
  const incoming = hitter !== 'human'
  if (incoming) {
    responded = false
    incomingAt = ms()
  }
  const prediction = intercept(ball, incoming ? z - 0.55 : z + 0.55)
  record('shot', {
    hitter,
    human,
    cpu,
    ball: { ...ball },
    horizontalKmh: Math.hypot(ball.vx, ball.vz) * 3.6,
    contactIfStationaryMs: prediction.time * 1000,
    contactX: prediction.ball.x,
    ...details,
  })
}
export function savePoint(
  mode: number,
  point: number,
  won: number,
  reason: string,
  success: boolean,
) {
  if (!import.meta.env.DEV) return
  const data = {
    session,
    round,
    ended: new Date().toISOString(),
    mode,
    point,
    score: [won, point - won],
    reason,
    winner: mode === 3 ? (success ? 'human' : 'cpu') : null,
    success,
    events,
  }
  const body = JSON.stringify(data, (_, v) =>
    typeof v === 'number' ? Math.round(v * 1000) / 1000 : v,
  )
  fetch('/__point', {
    method: 'POST',
    body,
    headers: { 'Content-Type': 'application/json' },
    keepalive: body.length < 60000,
  })
    .then((r) => {
      if (!r.ok) throw Error(String(r.status))
    })
    .catch((error) => {
      console.error('Playtest not saved', error)
      document.getElementById('logError')!.hidden = false
    })
}
