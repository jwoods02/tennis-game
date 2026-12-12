import test from 'node:test'
import assert from 'node:assert/strict'
import { feed, step, launch, target, strokes, base, side } from './court.ts'

function contact(x) {
  const b = feed(x)
  for (let i = 0; i < 300 && b.z < 11.7; i++) assert.notEqual(step(b), 'net')
  assert.equal(b.bounces, 1)
  assert.ok(b.y > 0.7 && b.y < 1.8)
  return b
}
test('steady balls within reach, wide balls require movement', () => {
  for (const sign of [-1, 1]) {
    assert.ok(Math.abs(contact(sign * 1.04).x) < 1.53)
    assert.ok(Math.abs(contact(sign * 3.35).x) > 3)
  }
})
for (const stroke of Object.keys(strokes)) {
  test(`${stroke} clears the net and lands on target from the baseline`, () => {
    for (const x of [-3.35, -1.04, 1.04, 3.35]) {
      for (const ax of [-1, 0, 1])
        for (const az of [-1, 0, 1]) {
          const p = contact(x)
          const t = target(p.x, p.z, ax, az, stroke)
          const b = launch(p, t.x, t.z, stroke, t.speed)
          for (let i = 0; i < 250 && !b.bounces; i++)
            assert.notEqual(step(b), 'net')
          assert.equal(b.bounces, 1)
          assert.ok(Math.abs(b.x) < side && Math.abs(b.z) < base)
          assert.ok(Math.hypot(b.x - t.x, b.z - t.z) < 0.24)
        }
    }
  })
}
test('net stops low balls', () => {
  const b = launch({ x: 0, y: 0.45, z: 0.05 }, 0, -2, 'Flat')
  assert.equal(step(b), 'net')
})
