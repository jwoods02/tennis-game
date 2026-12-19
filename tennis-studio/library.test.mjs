import assert from 'node:assert/strict'
import test from 'node:test'
import { execFileSync } from 'node:child_process'
import { catalogue, matchingView, overlap, promptFor } from './library.mjs'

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
const data = JSON.parse(execFileSync('python3', ['-B', '-c', `
import sys
sys.path.insert(0, '../unreal-game/Studio')
import capture, json
from scenarios import GAME_STROKES, DRILL
rows = [dict(path=path, labels=dict(Wing=side), contact=1.03, duration=4, revision="abc", compatible=True, changed=False)
        for side, path in GAME_STROKES.items()]
for take in ('v003', 'v003_Step', 'v042'):
    rows.append(dict(rows[0], path=DRILL+take, labels=dict(Wing="Forehand", Version=take),
                     sequence="/Game/LS_4F4_Take001"))
print(json.dumps(dict(game=GAME_STROKES, drill=DRILL+"v003", assets=rows, previews=list(capture.plans(rows).values()))))
`], {cwd: new URL('.', import.meta.url)}))
for (const p of data.previews) {
  const version = p.path.split('_4F4_')[1]
  const name = {swings: 'Swings', movement: 'Movement', centred: `4F4-${version}`, input: `4F4-${version}-input`}[p.kind]
  if (!files[name + '.mp4']) continue
  const views = p.views.map(v => ({...v, animation: p.path || data.game[v.id],
    sequence: data.assets.find(a => a.path === p.path)?.sequence, assetContact: p.path ? .77 : 1.03,
    contact: v.id === 'Forehand' ? 482 : v.id === 'Backhand' ? 200 : v.start > 200 ? 395 : 139}))
  p.record = {film: name, build: 'release', assets: p.assets, views, flags: p.flags, scenarioRevision: p.scenarioRevision}
}
const clips = catalogue(files, data)
const byId = id => clips.find(c => c.id === id)

test('the regular game, local drill and previous films are distinct', () => {
  assert.equal(clips[0].id, 'Forehand')
  assert.equal(byId('Backhand').group, 'In the game')
  assert.equal(clips.filter(c => c.group === 'In-game movement').length, 6)
  assert.match(byId('v003').subtitle, /default/)
  assert.match(byId('v003_Step').subtitle, /Alternative/)
  assert.equal(byId('film:Old').group, 'Other films')
  assert.equal(byId('v042').views.length, 0)
  assert.equal(byId('v042').slots.length, 5)
  assert.equal(byId('v042').asset.path, data.assets.at(-1).path)
  assert.equal(byId('v042').group, 'Forehand drill')
})

test('a comparison prompt identifies both shots and maps frames around their own hit decisions', () => {
  const current = byId('Forehand')
  const close = current.views[0]
  const peer = matchingView(close, byId('v003'))
  const prompt = promptFor(current, close, {first: 475, last: 497, text: 'Compare the feet.'}, peer)
  assert.match(prompt, /Tennis\/Strokes\/Forehand/)
  assert.match(prompt, /F475 .*−7f before contact.*F497 .*\+15f after contact/)
  assert.match(prompt, /LS_4F4_Take001.*F388 through F410/)
  assert.match(prompt, /Right revision: abc/)
  assert.match(prompt, /Right replay: -ForehandDrill/)
  assert.match(prompt, /Compare the feet\./)
  assert.equal(matchingView(current.views[1], byId('v003')).contact, 139)
  assert.ok(!matchingView(close, byId('Backhand')))
  assert.ok(!matchingView(byId('v003_Step').views[2], byId('v003')))
})

test('different length isolated animations share only frames around their markers', () => {
  const left = {start: 0, end: 239, contact: 62, markers: [[7, 'Start'], [62, 'Contact']]}
  const right = {start: 0, end: 85, contact: 46}
  const view = overlap(left, right)
  assert.deepEqual([view.start, view.end], [16, 101])
  assert.deepEqual(view.markers, [[62, 'Contact']])
  assert.equal(overlap(left, null), left)
})

test('reference frames use the original match clock', () => {
  const ref = byId('01-adjust')
  const prompt = promptFor(ref, ref.views[0], {first: 277, last: 277, text: ''})
  assert.match(prompt, /F277 \(00:05.540 in film\)/)
  assert.match(prompt, /High Level Play Example.mp4 at 06:02.040/)
  assert.doesNotMatch(prompt, /Hit decision/)
})
