import assert from 'node:assert/strict'
import test from 'node:test'
import { execFileSync } from 'node:child_process'
import { browse, byAddress, catalogue, home, matchingView, overlap, promptFor, recordingStatus, scenarios, viewFor } from './library.mjs'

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
from scenarios import game_strokes, DRILL
GAME_STROKES = game_strokes()
rows = [dict(path=path, labels=dict(Wing=side), contact=1.03, duration=4, revision="abc", compatible=True, changed=False)
        for side, path in GAME_STROKES.items()]
for take in ('v003', 'v003_Step', 'v042'):
    rows.append(dict(rows[0], path=DRILL+take, labels=dict(Wing="Forehand", Trial="4F4", Version=take),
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
  assert.match(byId('v003_Step').subtitle, /Drill option/)
  assert.equal(byId('film:Old').group, 'Other films')
  assert.equal(byId('v042').views.length, 0)
  assert.equal(byId('v042').slots.length, 5)
  assert.equal(byId('v042').asset.path, data.assets.at(-1).path)
  assert.equal(byId('v042').role, 'Drill option')
})

function items(groups) {
  return [...groups.values()].flatMap(folders => [...folders.values()].flat()).map(r => r.item)
}

test('the game lists only selected strokes and movement examples, and films have their own tab', () => {
  const game = items(browse(clips, 'game'))
  assert.deepEqual(game.map(c => c.id), ['Forehand', 'Backhand', 'idle', 'lateral', 'adjust', 'retreat', 'run', 'sprint'])
  assert.deepEqual(game.filter(c => c.role === 'Game default').map(c => c.asset.path), Object.values(data.game))
  assert.deepEqual(items(browse(clips, 'footage')).map(c => c.id), ['01-adjust', 'film:Old'])
  assert.deepEqual(['Forehand', 'lateral', 'v003', 'film:Old'].map(id => home(byId(id))), ['game', 'game', 'library', 'footage'])
  assert.equal(viewFor(byId('Forehand'), 'game', '', 'Match').kind, 'swings')
  assert.equal(viewFor(byId('v003'), 'game'), null)
})

test('the promoted study keeps its old link and appears once with the game, drill and isolated slots', () => {
  const copy = structuredClone(data)
  Object.assign(copy.assets[0].labels, {Title: 'Load & drive', Trial: '4F4', Version: 'v003_Drive'})
  const entries = catalogue(files, copy)
  const item = byAddress(entries, 'v003_Drive')
  assert.equal(item, byAddress(entries, 'Forehand'))
  assert.equal(item.inGame, true)
  assert.deepEqual([...new Set(item.slots.map(s => s.kind))], ['swings', 'centred', 'input', 'isolated'])
  assert.equal(entries.filter(c => c.version === 'v003_Drive').length, 1)
})

test('a game file advisory stays in details while a specific recording warning surfaces', () => {
  const copy = structuredClone(data)
  const {record} = copy.previews.find(p => p.kind === 'swings')
  record.gameNote = 'Source/Rally/Stroke.cpp'
  const current = () => catalogue(files, copy)[0].views[0]
  assert.equal(current().gameNote, record.gameNote)
  assert.equal(recordingStatus(current()), '')
  record.changes = {'Animation file changed': 'Forehand'}
  assert.equal(recordingStatus(current()), 'Animation file changed')
})

test('one row per asset includes unfilmed takes and responds to the actual drill choice', () => {
  const library = browse(clips, 'library')
  assert.equal(items(library).length, data.assets.length)
  assert.deepEqual(library.get('Forehand').get('4F4').map(r => r.item.id), ['v003', 'v003_Step', 'v042'])
  assert.deepEqual(items(browse(clips, 'library', {query: 'step forehand ls_4f4', role: 'Drill option',
    scenario: 'Late press'})), [byId('v003_Step')])
  const changed = catalogue(files, {...data, drill: data.assets.at(-1).path})
  assert.deepEqual(items(browse(changed, 'library', {role: 'Drill default'})).map(c => c.id), ['v042'])
  assert.equal(changed.find(c => c.id === 'v003').role, 'Drill option')
})

test('drills group cameras under a test, retain missing views, and exclude isolated previews', () => {
  const drills = browse(clips, 'drills')
  const feeds = drills.get('Forehand drill')
  assert.deepEqual([...feeds.keys()], ['Centred feed', 'Moving entry', 'Late press'])
  assert.deepEqual(feeds.get('Centred feed').map(r => r.item.id), ['v003', 'v003_Step', 'Forehand', 'v042'])
  assert.equal(drills.get('Mixed feeds').get('').length, 2)
  assert.equal(drills.get('Movement · No ball').get('').length, 6)
  assert.equal(scenarios(byId('Backhand'), true).has('Isolated'), false)
  assert.equal(viewFor(byId('v003_Step'), 'drills', 'Centred feed', 'Match').contact, 139)
  assert.equal(viewFor(byId('v003_Step'), 'drills', 'Late press').contact, 395)
  assert.equal(viewFor(byId('v003'), 'drills', 'Late press'), null)
  assert.deepEqual(items(browse(clips, 'drills', {query: 'step late'})), [byId('v003_Step')])
})

test('hundreds of new tagged movement takes stay grouped without changing the game', () => {
  const assets = Array.from({length: 400}, (_, i) => ({
    path: `/Game/Tennis/Movement/Step_${i}`, labels: {Family: 'Movement', Action: 'Side step',
      Direction: i % 2 ? 'Left' : 'Right', Version: 'v' + i, Stance: 'Ready'},
  }))
  const expanded = catalogue(files, {...data, assets: [...assets, ...data.assets]})
  const movement = browse(expanded, 'library').get('Movement')
  assert.equal(movement.get('Side step · Right').length, 200)
  assert.equal(movement.get('Side step · Left').length, 200)
  assert.deepEqual(items(browse(expanded, 'library', {query: 'ready left v399'})).map(c => c.id), [assets[399].path])
  assert.equal(items(browse(expanded, 'game')).length, 8)
})

test('footwork clips share a recording and compare against the corresponding game stroke', () => {
  const copy = structuredClone(data)
  const views = ['Left', 'Right'].map((name, i) => {
    const path = `/Game/Tennis/Movement/A_${name}`
    copy.assets.push({path, labels: {Title: name, Family: 'Movement', Direction: name}})
    return {id: path, key: 'Close', camera: 'Close', scenario: name, wing: ['Backhand', 'Forehand'][i],
      contact: i ? 424 : 171, start: i ? 217 : 60, end: i ? 539 : 300}
  })
  copy.previews.push({kind: 'footwork', slot: 'footwork:Close:', views, record: {film: 'Steps', views}})
  const result = catalogue({...files, 'Steps.mp4': files['Swings.mp4']}, copy)
  const drills = browse(result, 'drills').get('Footwork study').get('')
  assert.equal(drills.length, 2)
  for (const {item} of drills) {
    assert.equal(item.inGame, false)
    assert.equal(item.views.length, 1)
    const [view] = item.views
    assert.equal(matchingView(view, byId(view.wing)).kind, 'swings')
    assert.equal(view.origin, 'Play Footwork.command · Mixed feeds')
  }
})

test('a comparison prompt identifies both shots and maps frames around their own hit decisions', () => {
  const current = byId('Forehand')
  const close = current.views[0]
  const peer = matchingView(close, byId('v003'))
  const prompt = promptFor(current, close, {first: 475, last: 497, text: 'Compare the feet.'}, peer)
  assert.equal(prompt.split('\n').length, 3)
  assert.match(prompt, /^Compare the feet\.\nLeft: .*Swings\.mp4 · F475–F497 · decision F482/)
  assert.match(prompt, /Right: A_4F4_v003 .*4F4-v003\.mp4 · F388–F410 · decision F395/)
  assert.doesNotMatch(prompt, /-Stick|fingerprint|Replay:/)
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

test('the identical stick routine includes the whole run back to the forehand in either pane', () => {
  const game = {kind: 'swings', start: 310, end: 539, flags: ['-Stick=shared'], contact: 424, markers: []}
  const study = {...game, kind: 'footwork', start: 217, flags: ['-Footwork', ...game.flags]}
  assert.equal(overlap(study, game).start, 217)
  assert.equal(overlap(game, study).start, 217)
  assert.equal(overlap(study, {...game, flags: ['-Stick=other']}).start, 310)
})

test('reference frames use the original match clock', () => {
  const ref = byId('01-adjust')
  const prompt = promptFor(ref, ref.views[0], {first: 277, last: 277, text: ''})
  assert.match(prompt, /Ref-01-adjust\.mp4 · F277/)
  assert.match(prompt, /High Level Play Example.mp4 at 06:02.040/)
  assert.doesNotMatch(prompt, /Hit decision/)
})
