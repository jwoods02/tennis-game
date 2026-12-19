const studyNotes = {
  v003: ['Drill forehand', 'A real player’s captured swing (4F4) with an earlier shoulder turn and a longer finish keyed in Unreal. The player steps forward into the shot.'],
  v003_Step: ['Step & recovery', 'The right foot lifts into the turn, the front foot plants and the racket finishes higher. Holding left after the shot gives a slightly later first step back.'],
  v002: ['Captured stroke', 'The original 85 samples with corrected foot targets. Starts mid-step.'],
  v003_Finish: ['Raised wrap', 'Lifts the racket over the left shoulder during follow-through.'],
  v003_Recovery: ['Recovery study', 'The left foot catches the weight as the right foot lifts back.'],
  v003_Plant: ['Foot plants', 'Tests contact curves alone. The front foot holds but the rear foot still slides.'],
  v001: ['First bake', 'Early export with standing foot targets. Kept for comparison.'],
}

const references = [
  ['01-adjust', 'Short adjustment', 356.50, 277, [[160, 'Strike'], [230, 'Brake'], [254, 'Gather'], [277, 'Strike']],
    'The near player brakes left, gathers the feet under the hips and takes one small step right to hit the next forehand.'],
  ['02-reverse', 'Reverse & recover', 737.10, 90, [[45, 'Lean'], [76, 'Step'], [90, 'Strike'], [150, 'Crossover']],
    'Watch the near player’s right foot step across for a backhand. The hips keep travelling left before a crossover brings the player back.'],
  ['03-slice', 'Slice & split step', 351.60, 106, [[106, 'Strike'], [211, 'Split'], [222, 'Push']],
    'After the slice the near player widens the feet as the opponent hits. The right shoe stays briefly planted as the player pushes left.'],
  ['04-run', 'Running reach', 309.90, 108, [[57, 'Split'], [108, 'Reach'], [122, 'Brace'], [145, 'Reverse']],
    'The near player reaches right at full speed and takes one more stride to brake. Watch how far the hips travel after the shot.'],
]

export function matchingView(view, item) {
  if (!view?.sync) return
  const matches = item.views.filter(v => v.sync === view.sync && v.fps === view.fps)
  return matches.find(v => v.kind === view.kind) ?? matches[0]
}

export function overlap(view, peer) {
  if (!peer) return view
  const shift = (view.contact ?? 0) - (peer.contact ?? 0)
  const start = Math.max(view.start, peer.start + shift)
  const end = Math.min(view.end, peer.end + shift)
  return {...view, start, end, markers: view.markers.filter(([f]) => start <= f && f <= end)}
}

function origin(kind, current) {
  if (kind === 'isolated') return 'Unreal · Isolated animation'
  if (kind === 'swings') return 'Play.command · Mixed feeds'
  if (kind === 'movement') return 'Play.command · Ball feed off'
  return current ? 'Play Forehands.command · Default' : 'Forehand drill · Override'
}

export function catalogue(files, {assets = [], game = {}, drill, previews = []} = {}) {
  const result = []
  const used = new Set()
  function add(group, id, title, version, subtitle, description, variants, extra) {
    const views = variants.flatMap(view => {
      const file = view.film + '.mp4'
      const info = files[file]
      if (!info || view.start >= info.frames) return []
      used.add(file)
      const end = Math.min(view.end ?? Infinity, info.frames - 1)
      const start = view.start ?? 0
      const poster = Math.max(start, Math.min(end, view.poster ?? Math.floor(end / 2)))
      const markers = (view.markers || []).filter(([f]) => start <= f && f <= end).sort((a, b) => a[0] - b[0])
      return [{...info, ...view, file, start, end, poster, markers}]
    })
    if (views.length || extra) result.push({id, group, title, version, subtitle, description, views, ...extra})
  }
  const plans = new Map()
  for (const plan of previews) {
    for (const path of plan.path ? [plan.path] : plan.views.map(v => game[v.id] ?? v.id)) {
      if (!plans.has(path)) plans.set(path, [])
      plans.get(path).push(plan)
    }
  }
  function animation(group, id, title, version, subtitle, description, asset) {
    const variants = [], slots = []
    const path = asset?.path ?? game[id] ?? id
    for (const plan of plans.get(path) ?? []) {
      const {slot, kind, record, blocked} = plan
      const matches = v => !v.id || v.id === id
      const specs = plan.views.filter(matches)
      slots.push({slot, kind, specs, blocked, path: plan.path})
      if (!record) continue
      const {film, recorded, commit, build, scenarioRevision, flags, stale} = record
      for (const v of record.views.filter(matches)) {
        const isolated = kind === 'isolated'
        const sync = v.contact == null && !isolated ? null : [asset?.labels.Wing || asset?.labels.Family,
          isolated ? 'isolated' : kind === 'input' ? v.key : 'feed', v.camera, v.contact == null ? 'start' : 'contact'].join(':')
        variants.push({...v, kind, slot, film, recorded, commit, build, scenarioRevision, flags, stale, isolated,
          revision: record.assets?.[path], sync, origin: origin(kind, path === drill),
          label: game[id] ? `Game ${title.toLowerCase()}` : title,
          movement: kind === 'movement' ? 'Epic Motion Matching · SandboxCharacter_CMC' : null})
      }
    }
    add(group, id, title, version, subtitle, description, variants, {asset, slots})
  }
  const byPath = new Map(assets.map(a => [a.path, a]))
  for (const [side, path] of Object.entries(game)) {
    const asset = byPath.get(path)
    if (!asset) continue
    const scenario = plans.get(path)?.[0].views.find(v => v.id === side)?.scenario
    animation('In the game', side, side, 'In game', scenario,
      `The regular game’s ${asset.labels.Source || 'current'} ${side.toLowerCase()}. ${side === 'Forehand' ? 'The captured swing is in a separate drill.' : ''}`, asset)
  }
  for (const move of previews.find(p => p.kind === 'movement')?.views ?? []) {
    animation('In-game movement', move.id, move.title, 'In game', move.scenario, move.detail)
  }
  for (const asset of [...assets].sort((a, b) => Number(b.path === drill) - Number(a.path === drill))) {
    const {path, labels} = asset
    if (Object.values(game).includes(path)) continue
    const name = path.split('/').pop()
    const version = labels.Version || ''
    const study = path.endsWith('/Forehand/A_4F4_' + version) && version
    const [alias, note] = study && studyNotes[version] || []
    const current = path === drill
    const alternative = study && (version === 'v003_Step' || !alias)
    const prior = alias || /\/Generated\/Takes\/|\/StrokeStudio\/(?:A_4F4_|Forehand\/(?:Preview|A_4F4_Source))/.test(path)
    const group = current || alternative ? 'Forehand drill' : prior ? 'Earlier takes' : labels.Family || 'Unreal animations'
    const subtitle = current ? 'Drill default · 4F4' : alternative ? 'Alternative · ' + version : labels.Source || labels.Wing || 'Unreal animation'
    const description = labels.Description || note || [labels.Source, labels.Family, labels.Wing, labels.Stance, labels.Movement].filter(Boolean).join(' · ') || 'Saved Unreal animation.'
    animation(group, study || path, labels.Title || alias || name, version, subtitle, description, asset)
  }
  for (const [code, title, offset, poster, markers, description] of references) {
    const source = [1, 4].includes(Number(code.slice(0, 2))) ? 'High Level Play Example.mp4' : 'Semi-Pro Gameplay - Similar Camera Angle.mp4'
    add('Match footage', code, title, 'Ref ' + code.slice(0, 2), 'Real match · near player', description, [
      {key: 'ref', film: 'Ref-' + code, scenario: title, camera: 'Match', source, offset, poster, markers, origin: 'Real match · Estimated timing'},
    ])
  }
  add('Earlier takes', 'sample', 'Lateral reversal', 'CMC', 'Before the racket', 'Epic’s free-turning run. Move right, reverse left and stop.', [
    {key: 'run', film: 'Sample-Close', scenario: 'Free turn', camera: 'Close', poster: 129,
      markers: [[42, 'Right'], [114, 'Reverse'], [186, 'Release']]},
  ])
  add('Earlier takes', 'routine', 'Footwork routine', 'CMC', 'Before the racket', 'Epic’s movement sample. Side steps, small adjustments, retreat, run and sprint.', [
    {key: 'routine', film: 'Sample', scenario: 'Stick routine', camera: 'Match', poster: 103,
      markers: [[60, 'Right'], [138, 'Reverse'], [270, 'Adjust'], [342, 'Retreat'], [528, 'Run'], [744, 'Sprint']]},
  ])
  const pairs = {
    Baseline: ['v002', 'v003_Step'], Takes: ['v002', 'v003'], Step: ['v003', 'v003_Step'],
    Inputs: ['v003', 'v003_Step'], Plants: ['v003', 'v003_Plant'], Recovery: ['v003', 'v003_Recovery'],
    Finish: ['v003', 'v003_Finish'], 'Finish-Inputs': ['v003', 'v003_Finish'],
  }
  for (const [name, pair] of Object.entries(pairs)) {
    const film = '4F4-' + name
    add('Comparison films', film, name.replaceAll('-', ' '), '4F4', 'Edited comparison', `Left: ${pair[0]}. Right: ${pair[1]}. Timing refers to the edited film.`, [
      {key: 'edit', film, camera: 'Edited', scenario: name.includes('Inputs') ? 'Moving / late' : 'Centred feed',
        detail: `Left: ${pair[0]}, right: ${pair[1]}. Edited playback including slow motion.`, poster: 95},
    ])
  }
  for (const file of Object.keys(files)) {
    if (used.has(file)) continue
    const film = file.slice(0, -4)
    add('Other films', 'film:' + film, film, '', 'Local recording', 'Uncatalogued footage. The original animation and controls have not been verified.', [
      {key: 'full', film, scenario: 'Full recording', camera: 'As filmed'},
    ])
  }
  return result
}

export function stamp(seconds) {
  const ms = Math.round(seconds * 1000)
  return `${String(Math.floor(ms / 60000)).padStart(2, '0')}:${(ms % 60000 / 1000).toFixed(3).padStart(6, '0')}`
}

export function relative(frame, view) {
  if (view.contact == null) return ''
  const delta = frame - view.contact
  return delta === 0 ? 'Contact' : `${delta > 0 ? '+' : '−'}${Math.abs(delta)}f ${delta > 0 ? 'after' : 'before'} contact`
}

export function promptFor(clip, view, selection, other) {
  const {first, last, text} = selection
  const frames = first === last ? [first] : [first, last]
  const timing = f => `F${f} (${stamp(f / view.fps)} in film${view.start ? ', ' + stamp((f - view.start) / view.fps) + ' in view' : ''}${view.contact == null ? '' : ', ' + relative(f, view)})`
  return [
    `Baseline / Tennis Studio — ${clip.group} / ${clip.title}${clip.version && clip.version !== 'In game' ? ' · ' + clip.version : ''}`,
    view.origin && `Source: ${view.origin}${view.commit ? ' · base commit ' + view.commit : ''}`,
    view.movement && `Movement: ${view.movement}`,
    view.animation && `Animation: ${view.animation}${view.revision ? ' · ' + view.revision : ''}`,
    view.sequence && `Sequencer: ${view.sequence}`,
    `Scenario: ${view.scenario} · ${view.camera} view. ${view.detail || clip.description}`,
    view.build && `Game fingerprint: ${view.build} · scenario ${view.scenarioRevision} · ${view.recorded}`,
    view.flags && `Replay: ${view.flags.join(' ')}`,
    view.stale && 'Earlier recording. Regenerate to check the current Unreal assets and game.',
    `Film: unreal-game/Saved/Film/${view.file} · ${view.fps} fps, zero-based source frames`,
    `Focus: ${frames.map(timing).join(' through ')}`,
    view.contact != null && `${view.isolated ? 'Contact marker' : 'Hit decision'}: F${view.contact} in film. Animation Contact marker: ${view.assetContact} s.`,
    view.outcome && `Result: ${view.outcome}${view.gap != null ? ` · live ball ${view.gap} cm from string centre` : ''}.`,
    view.source && `Original: ${view.source} at ${frames.map(f => stamp(view.offset + f / view.fps)).join(' through ')}. Visual reference only.`,
    other && `Left: ${view.label}. Right: ${other.label} · ${other.origin} · ${other.scenario}, ${other.camera}.`,
    other && `Right: ${other.animation}${other.sequence ? ' (' + other.sequence + ')' : ''}, ${other.file}, ${frames.map(f => 'F' + (f - (view.contact ?? 0) + (other.contact ?? 0))).join(' through ')}. Aligned at ${other.contact == null ? 'start' : other.isolated ? 'marker' : 'hit decision'} F${other.contact ?? 0}.`,
    other?.revision && `Right revision: ${other.revision} · game ${other.build} · scenario ${other.scenarioRevision} · ${other.recorded}${other.stale ? ' (earlier recording)' : ''}`,
    other?.flags && `Right replay: ${other.flags.join(' ')}`,
    `\n${text.trim() || 'Please review this moment and describe what you see.'}`,
  ].filter(Boolean).join('\n')
}
