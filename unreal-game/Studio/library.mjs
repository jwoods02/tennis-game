const folder = '/Game/Generated/StrokeStudio/Forehand/'
const takes = [
  ['v003', 'Drill forehand', 'Take001', 377,
    'A real player’s captured swing (4F4) with an earlier shoulder turn and a longer finish keyed in Unreal. The player steps forward into the shot.'],
  ['v003_Step', 'Step & recovery', 'Take004', 367,
    'Same captured swing as the drill. The right foot lifts into the turn, the front foot plants and the racket finishes higher. Holding left after the shot gives a slightly later first step back.'],
  ['v002', 'Captured stroke', '', 395,
    'The original 85 samples with corrected foot targets. Starts mid-step.'],
  ['v003_Finish', 'Raised wrap', 'Take003', 413,
    'Lifts the racket over the left shoulder during follow-through.'],
  ['v003_Recovery', 'Recovery study', 'Take002', 423,
    'The left foot catches the weight as the right foot lifts back.'],
  ['v003_Plant', 'Foot plants', 'Take001', 383,
    'Tests contact curves alone. The front foot holds but the rear foot still slides.'],
  ['v001', 'First bake', '', 131,
    'Early export with standing foot targets. Kept for comparison.'],
]

const scenarios = {
  close: ['Centred feed', 'Close', 'Centred stick, early press, second feed.'],
  match: ['Centred feed', 'Match', 'Centred stick, early press, first feed.'],
  move: ['Moving entry', 'Close', 'Step right through the press, release, then hold left at F160.'],
  late: ['Late press', 'Close', 'Press at the bounce, 1.5× montage from 0.04 s.'],
  first: ['Centred feed', 'Close', 'Centred stick, early press, first feed.'],
}

function forehand([version, title, take, poster]) {
  const base = '4F4-' + version
  const input = version === 'v003_Recovery' ? '4F4-input-Recovery' : base + '-input'
  const original = version === 'v001' || version === 'v002'
  const variants = version === 'v001' ? [['first', 'Drill-v001', 0, 209, 139]] : [
    ['close', base, 234, 479, 395], ['match', base, 0, 233, 139],
    ['move', input, 0, 255, 139], ['late', input, 256, 479, 395],
  ]
  return variants.map(([key, film, start, end, contact]) => {
    const [scenario, camera, detail] = scenarios[key]
    const swing = key === 'late' || original ? contact - 29 : contact === 139 ? 93 : 350
    return {
      key, film, start, end, contact, scenario, camera, detail, sync: '4F4:' + key, label: title,
      poster: Math.max(start, Math.min(end, poster + contact - (version === 'v001' ? 139 : 395))),
      markers: [[contact - 91, 'Feed'], [swing, 'Swing'], [contact - 30, 'Bounce'], [contact, 'Contact'],
        ...(key === 'move' ? [[160, 'Left input']] : []), [contact + 67, 'Return bounce']],
      animation: folder + 'A_4F4_' + version,
      sequence: folder + 'LS_4F4' + (take ? '_' + take : ''),
      assetContact: original ? 0.49 : 0.77,
    }
  })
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

const moves = [
  ['idle', 'Standing idle', 0, 59, 31, [], 'Stick released', 'The starting pose with a racket in the right hand. The player stands upright between movements. A two-handed tennis ready stance is still missing.'],
  ['lateral', 'Side steps', 40, 269, 124, [[60, 'Right'], [138, 'Reverse'], [216, 'Release']], 'Right, left, stop', 'The player keeps facing the net, moves right, reverses to the left and slows to a stop when the stick is released.'],
  ['adjust', 'Short adjustment', 240, 341, 295, [[270, 'Right'], [306, 'Release']], 'Small move right', 'A short push right at one third stick deflection, then release. Watch how much ground the player covers before the feet settle.'],
  ['retreat', 'Retreat & advance', 315, 521, 384, [[342, 'Back'], [402, 'Forward'], [462, 'Release']], 'Back, forward, stop', 'The player backs away from the baseline for a second, then steps forward while staying square to the net.'],
  ['run', 'Run & turn', 506, 743, 593, [[528, 'Right'], [606, 'Reverse'], [684, 'Release']], 'Turn to run', 'Free turning is switched on. The torso turns towards the run, then the player brakes and changes direction.'],
  ['sprint', 'Sprint & brake', 711, 1001, 817, [[744, 'Sprint left'], [834, 'Reverse'], [924, 'Release']], 'Sprint left, then right', 'With sprint held, the player runs left and cuts back right. Watch the extra distance needed to stop at speed.'],
]

export function matchingView(view, item) {
  return view.sync && item.views.find(v => v.sync === view.sync && v.fps === view.fps &&
    view.start - view.contact >= v.start - v.contact && view.end - view.contact <= v.end - v.contact)
}

export function catalogue(files, {game, drill} = {}) {
  const result = []
  const used = new Set()
  function add(group, id, title, version, subtitle, description, variants) {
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
    if (views.length) result.push({id, group, title, version, subtitle, description, views})
  }
  if (game) {
    const cameras = ['Close', 'Match']
    const group = game.current ? 'In the game' : 'Previous build'
    const movement = game.current ? 'In-game movement' : group
    const version = game.current ? 'In game' : game.commit
    const common = {commit: game.commit, origin: 'Play.command · Mixed feeds'}
    for (const side of ['Forehand', 'Backhand']) {
      const right = side === 'Forehand'
      const scenario = right ? 'Wide ball to the right' : 'Ball to the left'
      const description = right
        ? 'The regular game’s original Kimodo forehand. The player has already moved right and released the stick for the third feed. The captured forehand is in a separate drill.'
        : 'The regular game’s original Kimodo backhand. The player steps left to meet the second feed, releases the stick and returns the ball down the middle.'
      add(group, side, side, version, scenario, description, cameras.map(camera => {
        const {feed, swing, bounce, contact, assetContact} = game[camera][side]
        return {
          ...common, key: camera, scenario, camera, film: game[camera].film, start: right ? 350 : 60,
          end: right ? 539 : 300, contact, assetContact, poster: contact - 16, label: 'Game ' + side.toLowerCase(),
          sync: right ? '4F4:' + camera.toLowerCase() : null,
          animation: '/Game/Tennis/Strokes/' + side, sequence: '/Game/Generated/LS_' + side,
          markers: [[feed, 'Feed'], [bounce, 'Bounce'], [swing, 'Swing'], [contact, 'Contact']],
        }
      }))
    }
    for (const [id, title, start, end, poster, markers, scenario, description] of moves) {
      add(movement, id, title, version, scenario, description, cameras.map(camera => ({
        key: camera, scenario, camera, film: game['Movement' + camera], start, end, poster, markers,
        commit: game.commit, origin: 'Play.command · Ball feed off', detail: description,
        movement: 'Epic Motion Matching · SandboxCharacter_CMC',
      })))
    }
  }
  for (const take of takes) {
    const [version, title, , , description] = take
    const current = version === drill
    const visible = current || version === 'v003_Step'
    const origin = current ? 'Play Forehands.command · Default' : `Optional drill · ${version}`
    const subtitle = current ? 'Drill default · 4F4' : visible ? 'Alternative · 4F4' : version
    add(visible ? 'Forehand drill' : 'Earlier takes', version, title, version, subtitle, description,
      forehand(take).map(v => ({...v, origin})))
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
    view.origin && `Source: ${view.origin}${view.commit ? ' · recorded at ' + view.commit : ''}`,
    view.movement && `Movement: ${view.movement}`,
    view.animation && `Animation: ${view.animation}`,
    view.sequence && `Sequencer: ${view.sequence}`,
    `Scenario: ${view.scenario} · ${view.camera} view. ${view.detail || clip.description}`,
    `Film: unreal-game/Saved/Film/${view.file} · ${view.fps} fps, zero-based source frames`,
    `Focus: ${frames.map(timing).join(' through ')}`,
    view.contact != null && `Hit decision: F${view.contact} in film. Animation Contact marker: ${view.assetContact.toFixed(2)} s.`,
    view.source && `Original: ${view.source} at ${frames.map(f => stamp(view.offset + f / view.fps)).join(' through ')}. Visual reference only.`,
    other && `Left: ${view.label}. Right: ${other.label} · ${other.origin} · ${other.scenario}, ${other.camera}.`,
    other && `Right: ${other.animation} (${other.sequence}), ${other.file}, ${frames.map(f => 'F' + (f - view.contact + other.contact)).join(' through ')}. Aligned at hit decision F${other.contact}.`,
    `\n${text.trim() || 'Please review this moment and describe what you see.'}`,
  ].filter(Boolean).join('\n')
}
