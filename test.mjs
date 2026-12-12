import test from 'node:test'
import assert from 'node:assert/strict'
import {
  feed,
  step,
  launch,
  target,
  strokes,
  base,
  side,
  dt,
  intercept,
} from './court.ts'
import { accelerate, Opponent, strike, setupDepth } from './rally.ts'
import { beatApproach, netFeed, volley } from './net.ts'

test('net practice alternates punch volleys and overheads without retreating', () => {
  for (let i = 0; i < 4; i++) {
    const b = netFeed(i)
    assert.equal(setupDepth(b, 0, 4), 4)
    const hit = intercept(b, 3.45).ball
    assert.equal(hit.bounces, 0)
    const reply = volley(hit, 0, 1, -1, 0.75, 0)
    assert.equal(reply.feedback, i % 2 ? 'Overhead' : 'Punch volley')
    const landing = reply.ball
    for (let j = 0; j < 200 && !landing.bounces; j++)
      assert.notEqual(step(landing), 'net')
    assert.equal(landing.bounces, 1)
    assert.ok(landing.z < 0 && landing.z >= -base && Math.abs(landing.x) < side)
  }
})
test('low volleys trade pace for clearance', () => {
  const b = intercept(netFeed(0), 3.45).ball
  const low = volley({ ...b, y: 0.43 }, 0, 1, -1, 0.75, 0)
  const punch = volley(b, 0, 1, -1, 0.75, 0)
  assert.equal(low.feedback, 'Defensive volley')
  assert.ok(low.pace < punch.pace)
  assert.ok(Number.isFinite(intercept(low.ball, 0).time))
})
test('a forced reply sits up for the approaching player, but a lob beats a tight position', () => {
  const p = { ...netFeed(0), x: -3.4, z: -12.59, y: 0.327 }
  const forced = beatApproach(p, 1, 0.5, 1, 0)
  const hit = intercept(forced.ball, 4.5)
  assert.ok(hit.ball.y > 1 && hit.ball.y < 2.65)
  assert.equal(hit.ball.bounces, 0)
  assert.equal(setupDepth(forced.ball, 0, 5.05), 5.05)
  const lob = beatApproach({ ...p, y: 1 }, 1, 0.1, 0, 0)
  assert.ok(intercept(lob.ball, 2).ball.y > 2.65)
  assert.ok(intercept(lob.ball, 8).ball.y < 2.65)
  const pass = beatApproach({ ...p, y: 1 }, 1, 0.8, 0, 0)
  assert.equal(pass.feedback, 'Passing shot')
  assert.ok(intercept(pass.ball, 4).ball.x > 1.6)
})

test('adjustment steps retreat for depth, advance for a falling ball and stop near contact', () => {
  const deep = launch({ x: 0, y: 1, z: -11 }, 0, 11, 'Topspin', 26)
  const short = launch({ x: 0, y: 1, z: -11 }, 0, 6, 'Topspin', 17)
  assert.ok(setupDepth(deep, 0, 12.25) > 12.8)
  assert.ok(setupDepth(short, 0, 12.25) < 12.25)
  assert.equal(setupDepth(intercept(deep, 11.4).ball, 0, 12.25), 12.25)
})
test('a sitter rewards a committed, balanced swing with pace, not a riskier target', () => {
  const p = intercept(
    launch({ x: 0, y: 0.48, z: -12 }, 1, 7.8, 'Topspin', 18),
    11.7,
  ).ball
  const hit = (seconds, charge = 1, timing = 0, x = 0.23) =>
    strike(p, x, 1, -1, charge, timing, { aimSeconds: seconds })
  const drive = hit(0.5)
  assert.equal(drive.feedback, 'Power drive')
  assert.ok(drive.pace > 35)
  assert.ok(drive.contact.width < side - 0.6)
  for (const control of [
    hit(0.1),
    hit(0.5, 0.4),
    hit(0.5, 1, 0.09),
    hit(0.5, 1, 0, -0.22),
  ]) {
    assert.ok(control.pace < drive.pace - 6)
    assert.ok(control.contact.width < side)
  }
  assert.ok(hit(0.5, 1, 0.155).contact.width > side)
  assert.equal(hit(0.1).contact.width, drive.contact.width)
  const bot = new Opponent()
  bot.x = -2
  bot.read(drive.ball, () => 0.5)
  for (let i = 0; i < 250; i++) {
    const reply = bot.update(drive.ball, true, 0.23, 0)
    if (reply) {
      assert.equal(reply, 'miss')
      assert.equal(drive.ball.bounces, 1)
      return
    }
    assert.notEqual(step(drive.ball), 'net')
  }
  assert.fail('expected opponent to attempt a return')
})

test('a deep drive forces a higher, slower, more central reply on either side', () => {
  for (const side of [-1, 1]) {
    const drive = launch(
      { x: 0, y: 1, z: -11 * side },
      0,
      11.1 * side,
      'Topspin',
      26,
    )
    const low = intercept(drive, 12 * side).ball
    const waist = intercept(drive, 14.8 * side).ball
    const dig = strike(low, -1, 1, -1, 0.9, 0)
    const attack = strike(waist, -1, 1, -1, 0.9, 0)
    assert.equal(dig.feedback, 'Defensive')
    assert.ok(dig.pace < attack.pace * 0.85)
    assert.ok(dig.contact.width < attack.contact.width * 0.5)
    assert.ok(intercept(dig.ball, 0).ball.y > intercept(attack.ball, 0).ball.y)
    const reply = intercept(dig.ball, -11.7 * side)
    assert.equal(reply.ball.bounces, 1)
    assert.ok(reply.ball.y < 1.85)
    const slow = strike({ ...low, vz: side * 8 }, -1, 1, -1, 0.9, 0)
    assert.ok(slow.pace > dig.pace)
  }
})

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
test('reversing takes longer than braking and lateral speed is capped', () => {
  assert.ok(accelerate(6, 0, -1, 0).vx > accelerate(6, 0, 0, 0).vx)
  let v = { vx: 0, vz: 0 }
  for (let i = 0; i < 240; i++) v = accelerate(v.vx, v.vz, 1, 1)
  assert.ok(Math.hypot(v.vx, v.vz) <= 6.401)
})
test('drag slows the ball and topspin dips faster and carries more pace through a bounce', () => {
  const top = launch({ x: 0, y: 1, z: 10 }, 0, -10, 'Topspin', 23)
  const flat = { ...top, spin: 0 }
  step(flat)
  step(top)
  assert.ok(top.y < flat.y && Math.abs(top.vz) < 23)
  for (const b of [top, flat]) Object.assign(b, { y: 0.035, vy: -5 })
  step(flat)
  step(top)
  assert.ok(top.vy > flat.vy && Math.abs(top.vz) > Math.abs(flat.vz))
})
test('timing prediction follows the simulated bounce for different depths', () => {
  for (const depth of [-1, 0, 1]) {
    const b = strike(contact(1), 0, 0.5, depth, 0.83, 0).ball
    const prediction = intercept(b, -12.4)
    assert.ok(Number.isFinite(prediction.time))
    let ticks = 0
    while (ticks < 360 && b.z > -12.4) {
      step(b)
      ticks++
    }
    assert.ok(Math.abs(ticks * dt - prediction.time) < dt)
    assert.equal(b.bounces, 1)
    assert.equal(b.y, prediction.ball.y)
  }
})
test('opponent returns a reachable shot, recovers and cannot teleport to the other sideline', () => {
  const bot = new Opponent()
  const b = strike(contact(1), 0, 1, 0, 0.7, 0).ball
  bot.read(b, () => 0.5)
  function play() {
    for (let i = 0; i < 300; i++) {
      const reply = bot.update(b, true, 3, 0)
      if (reply) return reply
      step(b)
    }
    assert.fail('no attempt')
  }
  const reply = play()
  assert.ok(reply.vz > 0 && reply.vx < 0)
  const from = bot.x
  for (let i = 0; i < 60; i++) {
    bot.update(reply, false, 3, 0)
    step(reply)
  }
  assert.ok(bot.x < from)
  bot.x = -5
  Object.assign(b, strike(contact(1), 0, 1, 0, 1, 0).ball)
  bot.read(b, () => 0.5)
  assert.equal(play(), 'miss')
})
test('the opponent commits before contact and varies power independently of human direction', () => {
  function reply(choice, latePosition) {
    const bot = new Opponent()
    const ball = strike(contact(1), 0, 0, 0, 0.35, 0).ball
    const rolls = [0.5, 0.5, choice, 0.5]
    bot.read(ball, () => rolls.shift())
    for (let i = 0; i < 300; i++) {
      const shot = bot.update(
        ball,
        true,
        bot.forwardSwing > 0 ? latePosition : 3,
        0,
      )
      if (shot) return shot
      step(ball)
    }
    assert.fail('no return')
  }
  const control = reply(0.1, 3)
  assert.deepEqual(control, reply(0.1, -3))
  const drive = reply(0.98, 3)
  assert.ok(Math.hypot(drive.vx, drive.vz) > Math.hypot(control.vx, control.vz))
})
