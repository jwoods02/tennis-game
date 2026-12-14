import test from 'node:test'
import assert from 'node:assert/strict'
import { Vector3 as V } from 'three'
import {
  base,
  bodyAt,
  bounce,
  clamp,
  collide,
  feeds,
  feedPath,
  fly,
  move,
  plan,
  sample,
  side,
  step,
  strike,
  strokes,
} from './physics.ts'

const path = feedPath(feeds['Rally ball'])
const drive = { stroke: 'Drive', aim: 0, prep: 0.55, error: 0 }
const hit = (body = bodyAt(), request = {}, feed = path) =>
  strike(feed, plan(feed, body, 0), { ...drive, ...request })
const speed = (shot) => shot.out.frames[0].v.length() * 3.6
const landing = (shot) => shot.out.contacts[0]

test('a new feed reproduces every sample, independent of previous attempts', () => {
  const baseline = hit()
  hit(bodyAt(0.55), { stroke: 'Slice', error: 0.12 })
  const repeat = feedPath(feeds['Rally ball'])
  assert.deepEqual(repeat, path)
  assert.deepEqual(hit(bodyAt(), {}, repeat), baseline)
})

test('presets deliver the requested speed, spin and bounce', () => {
  for (const feed of Object.values(feeds)) {
    const { frames, contacts, clearance } = feedPath(feed)
    assert.ok(clearance > 0)
    assert.ok(Math.abs(frames[0].v.length() * 3.6 - feed.speed) < 1e-6)
    assert.ok(Math.abs((frames[0].spin.length() * 30) / Math.PI - Math.abs(feed.spin)) < 1e-6)
    assert.ok(contacts[0].distanceTo(new V(feed.width, 0.0335, feed.depth)) < 0.003)
    assert.equal(contacts.length, 2)
  }
  assert.ok(feedPath({ speed: 115, spin: -1200, width: 0, depth: 5 }).clearance < 0)
})

test('post-bounce flight loses energy and retains measurable spin', () => {
  for (const speed of [9, 20, 32])
    for (const rpm of [-1200, 0, 3000]) {
      const b = {
        p: new V(0, 0.034, 0),
        v: new V(0, -6, speed),
        spin: new V((rpm * Math.PI) / 30, 0, 0),
      }
      const energy = (ball) =>
        ball.v.lengthSq() + 0.63 * 0.0335 ** 2 * ball.spin.lengthSq() + 19.62 * ball.p.y
      const after = bounce(b)
      assert.ok(after.v.y > 0 && after.spin.length() > 0)
      assert.ok(energy(after) < energy(b))
      assert.ok(energy(fly(after)) < energy(after))
    }
})

test('the incoming ball and the location on the strings affect the rebound', () => {
  const at = sample(path, 1.38)
  const rebound = (b, off = 0) => collide(b, new V(0, 6, -20), new V(0, 0, -1), off)
  assert.ok(rebound(at).v.length() > rebound(at, 0.1).v.length())
  const heavy = rebound({ ...at, spin: new V(400, 0, 0) })
  assert.notEqual(heavy.spin.x, rebound(at).spin.x)
  assert.notEqual(heavy.v.y, rebound(at).v.y)
  assert.ok(rebound({ ...at, v: at.v.clone().multiplyScalar(2) }).v.z < rebound(at).v.z)
})

test('preparation, spacing and signed timing can be varied independently', () => {
  const clean = hit()
  assert.equal(clean.result, 'In')
  assert.ok(speed(clean) > speed(hit(bodyAt(), { prep: 0.1 })) + 20)
  assert.ok(landing(hit(bodyAt(), { prep: 0.1 })).z > landing(clean).z + 0.5)
  for (const x of [-0.45, 0.45]) {
    const reach = hit(bodyAt(x))
    assert.ok(speed(clean) > speed(reach) + 12)
    assert.deepEqual(reach.request, clean.request)
  }
  assert.equal(hit(bodyAt(1)).result, 'Miss')
  const early = hit(bodyAt(), { error: -0.09 }),
    late = hit(bodyAt(), { error: 0.09 })
  assert.ok(landing(early).x < landing(clean).x - 1)
  assert.ok(landing(late).x > landing(clean).x + 1)
  assert.equal(hit(bodyAt(), { error: -0.23 }).result, 'Miss')
  assert.equal(hit(bodyAt(), { error: 0.18 }).result, 'Miss')
})

test('changing the starting depth selects a different phase of the same bounce', () => {
  const early = hit(bodyAt(0, 10.75)),
    late = hit(bodyAt(0, 14.5))
  assert.ok(early.ball.v.y > 1 && late.ball.v.y < 0)
  assert.ok(early.time < late.time)
  assert.equal(hit(bodyAt(0, 6)).result, 'Miss')
  assert.equal(hit(bodyAt(0, 16), {}, feedPath(feeds['Low slice'])).result, 'Miss')
})

test('a moving plant predicts the same stopping position as the live steps', () => {
  const body = bodyAt()
  for (let i = 0; i < 90; i++) move(body, new V(1, 0, -1), step)
  const setup = plan(path, body, 90 * step)
  for (let i = 90; i < Math.ceil(setup.time / step); i++) move(body, new V(), step)
  assert.ok(body.p.distanceTo(setup.body.p) < 0.03)
})

test('stroke intent changes spin and aim changes the bounce', () => {
  assert.ok(hit(bodyAt(), { stroke: 'Topspin' }).out.frames[0].spin.x < hit().out.frames[0].spin.x)
  assert.ok(hit(bodyAt(), { stroke: 'Slice' }).out.frames[0].spin.x > 0)
  assert.ok(landing(hit(bodyAt(), { aim: 2 })).x > 1.5)
  assert.ok(landing(hit(bodyAt(), { aim: -2 })).x < -1.5)
})

test('no early bounces, net hits or out balls are counted in on varied feeds', () => {
  const outcomes = new Set()
  for (const feed of Object.values(feeds)) {
    const p = feedPath(feed)
    for (const z of [9.5, 12.45, 15.5]) {
      const { idealX } = plan(p, bodyAt(0, z), 0)
      for (const gap of [-0.6, 0, 0.6])
        for (const stroke of Object.keys(strokes))
          for (const prep of [0.1, 0.57])
            for (const error of [-0.15, 0, 0.13]) {
              const s = hit(
                bodyAt(clamp(idealX + gap, -5.5, 5.5), z),
                { stroke, prep, error, aim: -2 },
                p,
              )
              outcomes.add(s.result)
              if (!s.out) continue
              assert.ok(Number.isFinite(speed(s)))
              const point = landing(s)
              const inside =
                s.out.netTime < s.out.bounceTime &&
                s.out.clearance >= 0 &&
                point &&
                point.z <= 0 &&
                point.z >= -base &&
                Math.abs(point.x) <= side
              assert.equal(s.result === 'In', !!inside)
            }
    }
  }
  for (const expected of ['Miss', 'Net', 'Short', 'Wide', 'In']) assert.ok(outcomes.has(expected))
})
