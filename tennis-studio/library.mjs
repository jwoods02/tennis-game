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
  return current ? 'Forehand drill · Default take' : 'Forehand drill · Selected take'
}

const drillNames = {centred: 'Forehand drill', input: 'Forehand drill', swings: 'Mixed feeds', movement: 'Movement · No ball'}

function describe(asset, slots, inGame, drillDefault) {
  if (!asset) return {role: 'In game', action: 'Movement', series: 'Motion Matching'}
  const {Wing, Family, Action, Movement, Direction, Trial, Source} = asset.labels
  const trial = Trial || (Source === '3DTennisDS · 4F4' ? '4F4' : '')
  const early = !Wing && trial === '4F4'
  const action = Wing || (early ? 'Forehand' : Family || 'Other')
  const series = [Action || Movement, Direction, trial, early && 'Early imports'].filter(Boolean).join(' · ') || Source || ''
  const role = inGame ? 'Game default' : drillDefault ? 'Drill default'
    : slots.some(s => drillNames[s.kind]) ? 'Drill option' : slots.length ? 'Preview only' : 'Asset only'
  return {role, action, series}
}

export function home(item) {
  if (item.inGame) return 'game'
  return item.asset ? 'library' : 'footage'
}

export function recordingStatus(view) {
  return Object.keys(view?.changes ?? {}).join(' · ') || (view?.stale ? 'Check recording' : '')
}

export function scenarios(item, drillsOnly = false) {
  const result = new Map()
  for (const {kind, specs} of item.slots ?? []) {
    if (!drillsOnly || drillNames[kind]) {
      for (const spec of specs) result.set(spec.scenario, kind)
    }
  }
  return result
}

export function inTab(item, tab) {
  if (tab === 'game') return item.inGame
  if (tab === 'library') return !!item.asset
  if (tab === 'drills') return item.slots?.some(s => drillNames[s.kind])
  return tab === 'footage' && !item.slots
}

export function viewFor(item, tab, scenario, camera) {
  const matches = item.views.filter(v => {
    if (tab === 'game') return v.kind === 'swings' || v.kind === 'movement'
    return !scenario || v.scenario === scenario
  })
  return matches.find(v => v.camera === camera) ?? matches[0] ?? null
}

export function browse(clips, tab, {query = '', role = '', scenario = ''} = {}) {
  const groups = new Map()
  const words = query.toLowerCase().trim().split(/\s+/)
  function add(group, folder, item, test = '') {
    if (!groups.has(group)) groups.set(group, new Map())
    const folders = groups.get(group)
    if (!folders.has(folder)) folders.set(folder, [])
    folders.get(folder).push({item, scenario: test})
  }
  for (const item of clips) {
    if (!inTab(item, tab) || (role && role !== item.role)) continue
    const tests = scenarios(item, tab === 'drills')
    if (scenario && !tests.has(scenario)) continue
    const text = [item.action, item.series, item.title, item.version, item.role, item.subtitle,
      item.asset?.path, item.asset?.sequence, ...Object.values(item.asset?.labels ?? {}),
      ...item.views.map(v => v.file)].join(' ').toLowerCase()
    if (tab === 'drills') {
      for (const [test, kind] of tests) {
        const group = drillNames[kind]
        if (words.every(word => `${group} ${test} ${text}`.toLowerCase().includes(word))) {
          add(group, kind === 'centred' || kind === 'input' ? test : '', item, test)
        }
      }
      continue
    }
    const terms = `${text} ${item.group} ${[...tests.keys()].join(' ')}`.toLowerCase()
    if (!words.every(word => terms.includes(word))) continue
    if (tab === 'library') add(item.action, item.inGame ? '' : item.series || 'Other takes', item, scenario)
    if (tab === 'game') add(item.asset ? 'Strokes' : 'Movement examples', '', item)
    if (tab === 'footage') add(item.group, '', item)
  }
  for (const folders of groups.values()) {
    for (const [folder, rows] of folders) {
      if (!folder) continue
      function priority({item, scenario}) {
        if (item.drillDefault) return 0
        const view = viewFor(item, tab, scenario)
        return !view ? 3 : recordingStatus(view) ? 2 : 1
      }
      rows.sort((a, b) => priority(a) - priority(b) || b.item.currentViews - a.item.currentViews)
    }
  }
  if (tab === 'drills') return new Map([...groups].sort(([a], [b]) =>
    Number(b === drillNames.centred) - Number(a === drillNames.centred)))
  return groups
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
  function animation(id, title, version, description, asset) {
    const variants = [], slots = []
    const path = asset?.path ?? game[id] ?? id
    for (const plan of plans.get(path) ?? []) {
      const {slot, kind, record, blocked} = plan
      const matches = v => !v.id || v.id === id
      const specs = plan.views.filter(matches)
      slots.push({slot, kind, specs, blocked, path: plan.path})
      if (!record) continue
      const {film, recorded, commit, build, scenarioRevision, flags, stale, changes, gameNote} = record
      for (const v of record.views.filter(matches)) {
        const isolated = kind === 'isolated'
        const sync = v.contact == null && !isolated ? null : [asset?.labels.Wing || asset?.labels.Family,
          isolated ? 'isolated' : kind === 'input' ? v.key : 'feed', v.camera, v.contact == null ? 'start' : 'contact'].join(':')
        variants.push({...v, kind, slot, film, recorded, commit, build, scenarioRevision, flags, stale, changes, gameNote, isolated,
          revision: record.assets?.[path], sync, origin: origin(kind, path === drill),
          label: game[id] ? `Game ${title.toLowerCase()}` : title,
          movement: kind === 'movement' ? 'Epic Motion Matching · SandboxCharacter_CMC' : null})
      }
    }
    const inGame = !asset || game[id] === path
    const drillDefault = path === drill
    const info = describe(asset, slots, inGame, drillDefault)
    const group = inGame ? asset ? 'In the game' : 'In-game movement' : info.action
    const subtitle = asset ? [inGame ? info.action : info.role, inGame ? asset.labels.Source : version].filter(Boolean).join(' · ')
      : slots[0]?.specs[0]?.scenario
    const currentViews = variants.filter(v => !recordingStatus(v)).length
    add(group, id, title, version, subtitle, description, variants, {asset, slots, inGame, drillDefault, currentViews, ...info})
  }
  const byPath = new Map(assets.map(a => [a.path, a]))
  for (const [side, path] of Object.entries(game)) {
    const asset = byPath.get(path)
    if (!asset) continue
    animation(side, asset.labels.Title || side, asset.labels.Version || '',
      asset.labels.Description || `Play uses this ${asset.labels.Source || ''} ${side.toLowerCase()} when it puts the strings closest to the incoming ball.`, asset)
  }
  for (const move of previews.find(p => p.kind === 'movement')?.views ?? []) {
    animation(move.id, move.title, '', move.detail)
  }
  for (const asset of [...assets].sort((a, b) => Number(b.path === drill) - Number(a.path === drill))) {
    const {path, labels} = asset
    if (Object.values(game).includes(path)) continue
    const name = path.split('/').pop()
    const version = labels.Version || ''
    const study = path.endsWith('/Forehand/A_4F4_' + version) && version
    const [alias, note] = study && studyNotes[version] || []
    const description = labels.Description || note || [labels.Source, labels.Family, labels.Wing, labels.Stance, labels.Movement].filter(Boolean).join(' · ') || 'Saved Unreal animation.'
    animation(study || path, labels.Title || alias || name, version, description, asset)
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
  add('Comparison films', 'film:Studio-Load-and-Drive', 'Step vs Load & drive', '4F4', 'Edited comparison',
    'Left: Step & recovery. Right: Load & drive. Full swing, first step at quarter speed and centred feed.', [
      {key: 'full', film: 'Studio-Load-and-Drive', camera: 'Edited', scenario: 'First step', poster: 134},
    ])
  for (const file of Object.keys(files)) {
    if (used.has(file)) continue
    const film = file.slice(0, -4)
    add('Other films', 'film:' + film, film, '', 'Local recording', 'Uncatalogued footage. The original animation and controls have not been verified.', [
      {key: 'full', film, scenario: 'Full recording', camera: 'As filmed'},
    ])
  }
  return result
}

export function byAddress(clips, id) {
  return clips.find(c => c.id === id) ?? clips.find(c => c.inGame && c.asset?.labels.Trial === '4F4' && c.version === id)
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
    recordingStatus(view),
    `Film: unreal-game/Saved/Film/${view.file} · ${view.fps} fps, zero-based source frames`,
    `Focus: ${frames.map(timing).join(' through ')}`,
    view.contact != null && `${view.isolated ? 'Contact marker' : 'Hit decision'}: F${view.contact} in film. Animation Contact marker: ${view.assetContact} s.`,
    view.outcome && `Result: ${view.outcome}${view.gap != null ? ` · live ball ${view.gap} cm from string centre` : ''}.`,
    view.source && `Original: ${view.source} at ${frames.map(f => stamp(view.offset + f / view.fps)).join(' through ')}. Visual reference only.`,
    other && `Left: ${view.label}. Right: ${other.label} · ${other.origin} · ${other.scenario}, ${other.camera}.`,
    other && `Right: ${other.animation}${other.sequence ? ' (' + other.sequence + ')' : ''}, ${other.file}, ${frames.map(f => 'F' + (f - (view.contact ?? 0) + (other.contact ?? 0))).join(' through ')}. Aligned at ${other.contact == null ? 'start' : other.isolated ? 'marker' : 'hit decision'} F${other.contact ?? 0}.`,
    other?.revision && `Right revision: ${other.revision} · game ${other.build} · scenario ${other.scenarioRevision} · ${other.recorded}`,
    recordingStatus(other) && `Right: ${recordingStatus(other)}`,
    other?.flags && `Right replay: ${other.flags.join(' ')}`,
    `\n${text.trim() || 'Please review this moment and describe what you see.'}`,
  ].filter(Boolean).join('\n')
}
