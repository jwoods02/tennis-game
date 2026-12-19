import assert from 'node:assert/strict'
import test from 'node:test'
import { catalogue, matchingView, promptFor } from './library.mjs'

const film = { fps: 60, frames: 480 }
const files = {
  'Swings.mp4': { ...film, frames: 540 },
  'Movement.mp4': { ...film, frames: 1002 },
  '4F4-v003.mp4': film,
  '4F4-v003_Step.mp4': film,
  '4F4-v003_Step-input.mp4': film,
  'Ref-01-adjust.mp4': { fps: 50, frames: 370 },
  'Old.mp4': film,
}
const swings = {
  film: 'Swings',
  Forehand: {feed: 370, swing: 435, bounce: 441, contact: 482, assetContact: 1.03},
  Backhand: {feed: 99, swing: 152, bounce: 169, contact: 200, assetContact: 2.23},
}
const game = {commit: '3576b91', current: true, Close: swings, Match: swings, MovementClose: 'Movement', MovementMatch: 'Movement'}
const clips = catalogue(files, {game, drill: 'v003'})
const byId = id => clips.find(c => c.id === id)

test('the regular game, local drill and previous films are distinct', () => {
  assert.equal(clips[0].id, 'Forehand')
  assert.equal(byId('Backhand').group, 'In the game')
  assert.equal(clips.filter(c => c.group === 'In-game movement').length, 6)
  assert.match(byId('v003').subtitle, /default/)
  assert.match(byId('v003_Step').subtitle, /Alternative/)
  assert.equal(byId('film:Old').group, 'Other films')
  assert.equal(catalogue(files, {game: {...game, current: false}})[0].group, 'Previous build')
})

test('a comparison prompt identifies both shots and maps frames around their own hit decisions', () => {
  const current = byId('Forehand')
  const close = current.views[0]
  const peer = matchingView(close, byId('v003'))
  const prompt = promptFor(current, close, {first: 475, last: 497, text: 'Compare the feet.'}, peer)
  assert.match(prompt, /Tennis\/Strokes\/Forehand/)
  assert.match(prompt, /F475 .*−7f before contact.*F497 .*\+15f after contact/)
  assert.match(prompt, /LS_4F4_Take001.*F388 through F410/)
  assert.match(prompt, /Compare the feet\./)
  assert.equal(matchingView(current.views[1], byId('v003')).contact, 139)
  assert.ok(!matchingView(close, byId('Backhand')))
  assert.ok(!matchingView(byId('v003_Step').views[2], byId('v003')))
})

test('reference frames use the original match clock', () => {
  const ref = byId('01-adjust')
  const prompt = promptFor(ref, ref.views[0], {first: 277, last: 277, text: ''})
  assert.match(prompt, /F277 \(00:05.540 in film\)/)
  assert.match(prompt, /High Level Play Example.mp4 at 06:02.040/)
  assert.doesNotMatch(prompt, /Hit decision/)
})
