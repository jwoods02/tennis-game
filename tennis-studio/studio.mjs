import { browse, byAddress, catalogue, home, inTab, matchingView, overlap, promptFor, recordingStatus, relative, scenarios, stamp, viewFor } from './library.mjs'

const $ = id => document.getElementById(id)
const dialog = document.querySelector('dialog')
const primary = $('primary')
const secondary = $('secondary')
const scrubber = $('scrubber')
const pressed = (button, value) => button.setAttribute('aria-pressed', value)
const options = (select, choices) => select.replaceChildren(...choices.map(([key, name]) => new Option(name, key)))
const fileURL = view => `${encodeURIComponent(view.file)}?v=${view.version}`
const frameLabel = ({ first, last }) => first === last ? `F${first}` : `F${first}–${last}`

function element(tag, className = '', text = '') {
  const node = document.createElement(tag)
  node.className = className
  node.textContent = text
  return node
}

function icon(name) {
  const svg = document.createElementNS('http://www.w3.org/2000/svg', 'svg')
  svg.setAttribute('class', 'icon ' + name)
  svg.setAttribute('aria-hidden', 'true')
  const use = document.createElementNS(svg.namespaceURI, 'use')
  use.setAttribute('href', `icons.svg#${name}`)
  svg.append(use)
  return svg
}

function button(label, action, symbol, className = '') {
  const node = element('button', className, className === 'iconOnly' ? '' : label)
  node.title = label
  node.setAttribute('aria-label', label)
  if (symbol) node.prepend(icon(symbol))
  node.onclick = action
  return node
}

let toastTimer
function toast(message) {
  $('toast').textContent = message
  $('toast').hidden = false
  clearTimeout(toastTimer)
  toastTimer = setTimeout(() => $('toast').hidden = true, 3200)
}

function modal(title, ...content) {
  pause()
  $('modalTitle').textContent = title
  $('modalBody').replaceChildren(...content)
  dialog.showModal()
}

function preview(text, manual = false) {
  const area = element('textarea')
  area.id = 'previewText'
  area.value = text
  area.readOnly = true
  modal(manual ? 'Select and copy with ⌘C' : 'Prompt preview', area, button('Copy prompt', () => copy(text), 'copy', 'accent'))
  if (manual) area.select()
}

async function copy(text) {
  try {
    await navigator.clipboard.writeText(text)
    dialog.close()
    toast('Prompt copied')
  } catch {
    preview(text, true)
  }
}

let clips = [], reviews, clip, view, originalView, other, peer
let job = {}, generation, requested, recordingsOpen = false
let frame, markIn, markOut, editing, atPoster
let playing = false, looping = true, saving = false
let tab = 'game', selectedScenario = ''
const tabs = {game: 'Current game', library: 'All animations', drills: 'Drills', footage: 'Footage'}
const sections = new Map()
const limits = new Map()
const filters = () => ({query: $('query').value, role: $('role').value, scenario: $('scope').value})
const currentNotes = () => reviews.notes.filter(note => note.clip === clip.id && clip.views.some(v => v.file === note.file))
const shortDate = value => new Date(value).toLocaleString(undefined, {day: 'numeric', month: 'short', hour: '2-digit', minute: '2-digit'})

function isSelected({item, scenario}) {
  return item === clip && (!scenario || scenario === selectedScenario)
}

function libraryRow(entry, folder) {
  const {item, scenario} = entry
  const target = viewFor(item, tab, scenario, view?.camera)
  const test = tab === 'drills' && !folder
  const title = test ? scenario : item.title
  const subtitle = test ? item.title : item.subtitle
  const row = button(title, () => openClip(item, target, {scenario}), null, 'clip')
  row.setAttribute('aria-current', isSelected(entry))
  row.title = [subtitle, item.asset?.path || item.description].join('\n')
  const thumb = element('span', 'thumb')
  if (target) {
    const image = element('img')
    image.alt = ''
    image.loading = 'lazy'
    image.src = `/preview/${target.poster}/${target.poster}/${fileURL(target)}`
    thumb.append(image)
  } else {
    thumb.append(icon('camera'))
    thumb.title = 'No recording yet'
  }
  const info = element('span')
  info.append(element('b', '', title), element('span', 'row', subtitle))
  row.replaceChildren(thumb, info)
  if (!target) row.setAttribute('aria-label', `${title} · ${subtitle} · No recording`)
  return row
}

function disclosure(key, title, count, open, populate, style) {
  const list = element('div')
  const heading = button(title, () => {
    sections.set(key, list.hidden)
    toggle(list.hidden)
  }, 'down', style)
  heading.append(element('small', '', count))
  function toggle(show) {
    heading.setAttribute('aria-expanded', show)
    list.hidden = !show
    if (show && !list.childElementCount) populate(list)
  }
  toggle(open)
  return [heading, list]
}

function renderFolder(list, key, folder, rows, searching, reveal) {
  const selected = rows.findIndex(isSelected)
  function populate(container) {
    function append(start, end) {
      for (const row of rows.slice(start, end)) container.append(libraryRow(row, folder))
      if (end >= rows.length) return
      const next = Math.min(rows.length, end + 40)
      const more = button(`Show ${next - end} more`, () => {
        more.remove()
        if (!searching) limits.set(key, next)
        append(end, next)
      }, 'plus', 'more')
      container.append(more)
    }
    const limit = searching ? 40 : limits.get(key) ?? (folder ? 3 : 40)
    append(0, Math.max(selected + 1, limit))
  }
  if (!folder) return populate(list)
  const defaultFolder = tab === 'library' && rows.some(r => r.item.drillDefault)
  const open = searching || (reveal && selected >= 0) || (sections.get(key) ?? (selected >= 0 || defaultFolder))
  list.append(...disclosure(key, folder, rows.length, open, populate, 'folder'))
}

function renderLibrary(reveal = false) {
  const {query, role, scenario} = filters()
  const groups = browse(clips, tab, {query, role, scenario})
  const searching = !!(query || role || scenario)
  $('collection').textContent = tabs[tab]
  $('query').placeholder = `Search ${tabs[tab].toLowerCase()}`
  $('filters').hidden = tab !== 'library'
  for (const select of [$('role'), $('scope')]) {
    select.parentElement.querySelector('span').textContent = select.selectedOptions[0]?.textContent
    select.parentElement.classList.toggle('active', !!select.value)
  }
  const nodes = []
  let count = 0
  for (const [group, folders] of groups) {
    const entries = [...folders.values()].flat()
    count += entries.length
    const key = `${tab}:${group}`
    const open = searching || (reveal && entries.some(isSelected)) ||
      (sections.get(key) ?? (tab === 'game' || !nodes.length || entries.some(isSelected)))
    const size = tab === 'drills' ? new Set(entries.map(e => e.scenario)).size : entries.length
    nodes.push(...disclosure(key, group, size, open, list => {
      for (const [folder, rows] of folders) {
        renderFolder(list, `${key}:${folder}`, folder, rows, searching, reveal)
      }
    }, 'group'))
  }
  if (tab === 'library' || tab === 'footage') $('collection').append(element('small', '', count))
  if (!nodes.length) nodes.push(element('p', 'empty', 'No matches'))
  if (tab === 'game' && query) {
    nodes.push(button('Search all animations', () => switchTab('library', query), 'magnify', 'more'))
  }
  $('groups').replaceChildren(...nodes)
  if (reveal) $('groups').querySelector('[aria-current=true]')?.scrollIntoView({block: 'nearest'})
}

function renderUsage() {
  $('usage').hidden = !clip.asset
  if (!clip.asset) return
  const related = clips.filter(c => c.asset && c.action === clip.action)
  const game = related.find(c => c.inGame)
  const drill = related.find(c => c.drillDefault)
  $('related').textContent = `All ${related.length} takes`
  $('related').hidden = related.length < 2
  $('related').onclick = () => switchTab('library', clip.action)
  const list = $('defaults')
  list.replaceChildren()
  function link(label, item, destination) {
    const name = item.inGame ? item.asset.labels.Title || item.asset.labels.Source || item.title : item.version || item.title
    const row = button(`${label}: ${name}`, () => switchTab(destination, '', item))
    row.replaceChildren(element('span', '', label), element('b', '', name), icon('down'))
    row.classList.toggle('active', item === clip)
    list.append(row)
  }
  if (game) link('In game', game, 'game')
  if (drill) link('Drill default', drill, 'drills')
  const single = game?.asset.contact && !related.some(c => c !== game && c.asset.compatible && c.asset.contact)
  let note = ''
  if (clip.inGame && single && related.length > 1) note = `Only this ${clip.action.toLowerCase()} has a contact marker. The others can be previewed in isolation.`
  else if (clip.drillDefault) note = clip.inGame ? 'Play Forehands and regular play use this take.'
    : 'Play Forehands starts with this take. Regular play uses the game default.'
  else if (clip.slots.some(s => s.kind === 'footwork')) note = 'Play Footwork uses all four study clips. Play keeps the original movement.'
  else if (!clip.inGame) note = scenarios(clip, true).size ? 'Choose this take for a drill. Regular play never selects it.'
    : 'This take is outside regular play and the drills.'
  $('usageNote').textContent = note
}

function renderDetails() {
  const asset = clip.asset
  $('origin').textContent = view?.origin || asset?.labels.Source || clip.group
  $('description').textContent = clip.description
  $('action').textContent = view?.movement ? 'Epic’s Motion Matching chooses and blends the steps in play.'
    : view?.kind === 'swings' ? view.detail + ' Contact marks the game’s hit decision. The ball can still appear to miss the strings.'
    : view?.kind ? view.detail : ''
  $('details').replaceChildren()
  function field(name, value, code = false) {
    if (!value) return
    const dd = element('dd', code ? 'code' : '', code ? value.split('/').pop() : value)
    dd.title = value
    $('details').append(element('dt', '', name), dd)
  }
  if (view?.kind) {
    for (const [name, detail] of Object.entries(view.changes ?? {})) field(name, detail)
    if (!recordingStatus(view)) field('Recording check', asset ? 'Animation file and test inputs match.' : 'Test inputs match.')
    field('Game files changed', view.gameNote)
  }
  field('Animation', asset?.path ?? view?.animation, true)
  if (asset) {
    field('Sequence', asset.sequence || 'No source tag', true)
    field('Indexed revision', asset.revision, true)
    if (asset.changed) field('On disk', asset.fileRevision || 'Missing', true)
    field('Duration', `${asset.duration} s`)
    if (asset.contact != null) field('Contact marker', `${asset.contact} s`)
    for (const [name, value] of Object.entries(asset.labels)) {
      if (!['Title', 'Description'].includes(name)) field(name, value)
    }
    const {travel, position, speed, plants, hipChange} = asset.metrics
    if (travel) field('Root travel', `${travel[0]} cm forward, ${travel[1]} cm right`)
    if (hipChange) {
      const interval = asset.contact == null ? 'in the clip' : 'before contact'
      field('Hip velocity', `Largest horizontal change ${interval}: ${hipChange.delta} m/s at animation F${hipChange.frame} (60 fps)`)
    }
    if (position) field('At contact', `${position[0]} cm forward, ${position[1]} cm right, ${position[2]} cm up`)
    if (speed != null) field('String speed', `${speed} m/s at marker`)
    if (plants) for (const [foot, keys] of Object.entries(plants)) {
      if (keys.length) field(`${foot === 'l' ? 'Left' : 'Right'} plant keys`, keys.join(', ') + ' s')
    }
    field('Credit', asset.credit)
  }
  if (!view) return
  field('Movement', view.movement)
  field('Stroke', view.stroke, true)
  field('Recorded', view.recorded && shortDate(view.recorded))
  field('Film revision', view.revision, true)
  field('Base commit', view.commit, true)
  field('Game build', view.build, true)
  field('Scenario', view.scenario)
  field('Scenario ID', view.scenarioRevision, true)
  if (view.contact != null) {
    field(view.isolated ? 'Marker frame' : 'Hit decision', `F${view.contact} in the film`)
  }
  field('Result', view.outcome)
  if (view.gap != null) field('Live ball gap', `${view.gap} cm`)
  field('Film', view.file, true)
  field('Original', view.source)
  if (view.source) field('Excerpt starts', stamp(view.offset))
}

function showNotebook(show) {
  pause()
  $('notebook').hidden = !show
  $('review').hidden = show || !clip
  pressed($('notesTab'), show)
  for (const node of document.querySelectorAll('[data-tab]')) pressed(node, !show && node.dataset.tab === tab)
  if (show) renderNotes()
}

function canLeave() {
  return !saving && (!$('draft').value.trim() || confirm('Discard the unsaved feedback?'))
}

function showRecordings(show) {
  recordingsOpen = show
  $('recordings').hidden = !show || !clip.slots
  $('showRecordings').setAttribute('aria-expanded', show)
}

function renderSwitcher() {
  const groups = new Map()
  for (const item of clips) {
    if (!inTab(item, tab) || (tab === 'drills' && !scenarios(item, true).has(selectedScenario))) continue
    const name = item.asset ? [item.action, item.series].filter(Boolean).join(' · ') : item.group
    if (!groups.has(name)) {
      const group = element('optgroup')
      group.label = name
      groups.set(name, group)
    }
    const label = [item.title, item.asset && item.role, item.version].filter(Boolean).join(' · ')
    groups.get(name).append(new Option(label, item.id))
  }
  $('pickClip').replaceChildren(...groups.values())
  $('pickClip').value = clip.id
  $('pickClip').disabled = $('pickClip').options.length < 2
}

function renderRecordings() {
  $('sync').disabled = !!job.running
  if (!clip) return
  $('recordBar').hidden = !clip.slots
  showRecordings(recordingsOpen || !view)
  if (!clip.slots) return
  $('takes').replaceChildren()
  const missing = []
  let total = 0
  for (const {slot, specs, blocked, kind} of clip.slots) {
    const views = clip.views.filter(v => v.slot === slot)
    const first = views[0]
    total += specs.length
    if (!first && clip.asset && !blocked) missing.push(slot)
    const row = element('div', 'take')
    row.classList.toggle('wanted', !view && specs.some(s => s.scenario === selectedScenario))
    const names = element('div', 'takeNames')
    for (const spec of specs) {
      const target = views.find(v => v.key === spec.key)
      const name = `${spec.scenario} · ${spec.camera}`
      const pick = target ? button(name, () => openClip(clip, target), 'play') : element('span', '', name)
      pick.title = spec.detail
      if (target) pressed(pick, target === originalView)
      names.append(pick)
    }
    const status = recordingStatus(first)
    const date = element('small', status ? 'stale' : '', status || (first ? shortDate(first.recorded) : 'Not recorded'))
    date.title = Object.values(first?.changes ?? {}).join('\n')
    const busy = job.running && job.slot === slot
    const action = busy ? 'Working…' : first ? 'Regenerate' : 'Generate'
    const generate = button(action, () => run('record', slot), first ? 'refresh' : 'camera', 'outline')
    generate.disabled = blocked || !!job.running
    generate.setAttribute('aria-label', `${action} ${specs.map(v => `${v.scenario} ${v.camera}`).join(' and ')}`)
    generate.title = blocked ? 'Sync Unreal first' : kind === 'swings' ? 'Film both game strokes' :
      kind === 'movement' ? 'Film all six movements' : `Record ${specs.map(v => v.scenario + ' · ' + v.camera).join(' and ')}`
    row.append(names, date, generate)
    $('takes').append(row)
  }
  $('recordInfo').textContent = clip.asset?.changed || clip.slots.some(s => s.blocked) ? 'Saved assets changed. Sync Unreal first.'
    : !total ? 'This clip needs the game mannequin skeleton to record.'
    : clip.slots[0].kind === 'movement' ? 'Each camera records all six movements together.'
    : clip.slots[0].kind === 'footwork' ? 'Each camera records the four footwork clips and both game strokes together.'
    : clip.slots[0].kind === 'swings' ? 'Each mixed-feed run films both game strokes. Drills use the selected clip.'
    : 'Each row runs Unreal once. Previous films stay in Footage.'
  const owner = clip.slots.find(s => s.path)
  $('missing').hidden = !owner || missing.length < 2 || clip.slots.some(s => s.blocked)
  $('missing').disabled = !!job.running
  $('missing').textContent = `Generate missing (${missing.length})`
  $('missing').onclick = () => run('missing', owner.slot)
  $('showRecordings').querySelector('span').textContent = `Recordings ${clip.views.length}/${total}`
  const status = recordingStatus(view)
  $('recordDate').textContent = status || (view?.recorded ? shortDate(view.recorded) : 'No recording yet')
  $('recordDate').classList.toggle('stale', !!status)
  $('recordDate').title = [...Object.values(view?.changes ?? {}), view?.gameNote, 'Show animation and recording details'].filter(Boolean).join('\n')
  const playable = clip.slots.find(s => s.kind !== 'isolated' && (view ? s.slot === view.slot :
    s.specs.some(v => v.scenario === selectedScenario))) ?? clip.slots.find(s => s.kind !== 'isolated')
  $('native').hidden = !playable
  if (playable) {
    const angle = view?.slot === playable.slot ? view.camera : playable.specs[0].camera
    $('native').disabled = playable.blocked || !!job.running
    const drill = playable.path
    $('native').querySelector('span').textContent = drill ? 'Try in drill' : playable.kind === 'movement' ? 'Play without ball'
      : playable.kind === 'footwork' ? 'Play footwork' : 'Play mixed feeds'
    $('native').title = drill ? 'Play this take on a repeated forehand feed for one session. You control the timing.'
      : 'Open the native game with this camera. You control the player.'
    $('native').onclick = () => run('play', playable.slot, angle)
  }
}

function switchTab(next, query = '', preferred) {
  const groups = browse(clips, next, {query})
  const rows = [...groups.values()].flatMap(folders => [...folders.values()].flat())
  const wanted = preferred ?? (next === 'drills' && clip?.inGame ? null : clip)
  const entry = rows.find(r => r.item === wanted && r.scenario === selectedScenario)
    ?? rows.find(r => r.item === wanted) ?? rows[0]
  if (!entry) {
    toast(query ? 'No matching animations in the library.' : `No ${tabs[next].toLowerCase()} available.`)
    return
  }
  const {item, scenario} = entry
  const target = item === clip && next === 'library' ? originalView : viewFor(item, next, scenario, view?.camera)
  if (!openClip(item, target, {page: next, scenario, query})) return
  if (!preferred && matchMedia('(max-width: 1080px)').matches) $('review').classList.add('show')
  return true
}

function openClip(item, target, {note, page = tab, scenario = '', query} = {}) {
  if (!canLeave()) {
    if (view) $('scenario').value = view.scenario
    return false
  }
  pause()
  if (page === 'game' && target && !['movement', 'swings'].includes(target.kind)) page = 'drills'
  if (page === 'drills' && target?.isolated) page = 'library'
  if (page !== tab || query != null || note) {
    $('query').value = query || ''
    $('scope').value = $('role').value = ''
    $('groups').scrollTop = 0
  }
  tab = page
  selectedScenario = target?.scenario || scenario
  if ($('scope').value && $('scope').value !== selectedScenario) $('scope').value = ''
  const sameItem = clip === item && !!view && !!target && originalView !== target
  atPoster = !note && (!sameItem || atPoster)
  const start = note?.first ?? (sameItem && !atPoster ? frame - (view.contact ?? 0) + (target.contact ?? 0) : target?.poster)
  if (clip?.id !== item.id || (view && target && view.slot !== target.slot) || (!view && target)) recordingsOpen = false
  clip = item
  originalView = view = target
  const address = new URLSearchParams({animation: item.id, tab})
  if (view) address.set('view', view.key)
  else if (selectedScenario) address.set('scenario', selectedScenario)
  history.replaceState(null, '', '#' + address)
  renderSwitcher()
  showNotebook(false)
  $('review').classList.remove('show')
  $('title').textContent = item.title
  $('roleBadge').textContent = item.role || item.group
  $('roleBadge').classList.toggle('current', !!item.inGame)
  $('roleBadge').classList.toggle('drill', !!item.drillDefault)
  $('path').textContent = [item.action, item.series, item.version, !view && selectedScenario].filter(Boolean).join('  /  ')
  $('composer').hidden = $('viewer').hidden = $('options').hidden = !view
  resetDraft()
  renderUsage()
  renderRecordings()
  if (!view) {
    other = peer = null
    $('compare').hidden = $('comparison').hidden = true
    $('details').parentElement.open = true
    renderDetails()
    renderLibrary(true)
    renderNotes()
    $('desk').scrollTop = $('inspector').scrollTop = 0
    return true
  }
  const scenarios = [...new Set(item.views.map(v => v.scenario))]
  options($('scenario'), scenarios.map(name => [name, name]))
  $('scenario').value = view.scenario
  $('scenario').disabled = scenarios.length < 2
  $('scenarioPicker').querySelector('span').textContent = view.scenario
  $('scenarioPicker').title = view.detail || ''
  const angles = item.views.filter(v => v.scenario === view.scenario)
  $('camera').replaceChildren(icon('camera'))
  if (angles.length === 1) $('camera').append(view.camera)
  else for (const angle of angles) {
    const toggle = button(angle.camera, () => { if (angle !== originalView) openClip(item, angle) })
    pressed(toggle, angle === originalView)
    $('camera').append(toggle)
  }
  const compatible = clips.filter(c => c !== clip && matchingView(view, c))
    .sort((a, b) => view.kind === 'footwork' ? Number(b.inGame) - Number(a.inGame) : Number(b.drillDefault) - Number(a.drillDefault))
  options($('other'), compatible.map(c => [c.id, `${c.title} · ${c.subtitle}`]))
  $('compare').hidden = !compatible.length
  const compareId = note ? note.other : sameItem && other?.id
  if (compatible.some(c => c.id === compareId)) $('other').value = compareId
  $('mediaError').hidden = true
  const hasRange = note && note.first !== note.last
  markIn = hasRange ? note.first : undefined
  markOut = hasRange ? note.last : undefined
  frame = clamp(start)
  loadFilm(primary, view)
  compare(!!compareId && compatible.some(c => c.id === compareId))
  renderLibrary(true)
  renderNotes()
  $('desk').scrollTop = 0
  $('inspector').scrollTop = 0
  return true
}

function renderTimeline() {
  $('position').min = view.start
  $('position').max = view.end
  scrubber.setAttribute('aria-valuemin', view.start)
  scrubber.setAttribute('aria-valuemax', view.end)
  $('fps').textContent = `${+view.fps.toFixed(3)} fps`
  $('duration').textContent = stamp((view.end + 1 - view.start) / view.fps)
  $('strip').style.backgroundImage = `url("/preview/${view.start}/${view.end}/${fileURL(view)}")`
  $('ruler').replaceChildren(...Array.from({ length: 6 }, (_, i) =>
    element('span', '', Math.round(view.start + i * (view.end - view.start) / 5))))
  renderMarkers()
}

function compare(enable) {
  pause()
  other = enable ? clips.find(c => c.id === $('other').value) : null
  peer = other && matchingView(originalView, other)
  view = overlap(originalView, peer)
  if (markIn != null) markIn = clamp(markIn)
  if (markOut != null) markOut = clamp(markOut)
  renderTimeline()
  const against = clips.find(c => c.id === $('other').value)
  const label = view.kind === 'footwork' && against?.inGame ? 'Compare with game'
    : view.kind === 'swings' && against?.drillDefault ? 'Compare with drill' : 'Compare takes'
  $('compare').querySelector('span').textContent = other ? 'Single view' : label
  $('compare').title = other ? 'Show only ' + clip.title : `Compare with ${against?.title}`
  $('comparison').hidden = !other
  pressed($('compare'), !!other)
  $('screen').classList.toggle('split', !!other)
  $('otherPane').hidden = !other
  renderDetails()
  if (other) {
    $('leftLabel').textContent = view.label
    $('rightLabel').textContent = peer.label
    $('comparison').textContent = view.isolated ? view.contact == null ? 'Aligned at the start of each animation.' : 'Aligned at the animations’ Contact markers. Only the shared time range plays.'
      : view.kind !== peer.kind ? `Left: ${view.scenario}. Right: ${peer.scenario}. Aligned at the game’s hit decision.`
      : 'Same scenario, aligned at the game’s hit decision. Watch the feet during the turn and the first step back.'
    if (recordingStatus(peer)) $('comparison').textContent += ` Right: ${recordingStatus(peer)}.`
    $('description').textContent = `Left · ${clip.title}. ${clip.description}`
    $('action').textContent = `Right · ${other.title}. ${other.description}`
    loadFilm(secondary, peer)
  }
  seek(frame)
}

function loadFilm(video, source) {
  const path = `/film/${fileURL(source)}`
  if (video.getAttribute('src') !== path) video.src = path
  video.playbackRate = +$('rate').value
}

const clamp = n => Math.max(view.start, Math.min(view.end, Math.round(n)))
const percent = f => `${100 * (f - view.start) / Math.max(1, view.end - view.start)}%`
const videos = () => other ? [primary, secondary] : [primary]

function selection() {
  const a = markIn ?? frame, b = markOut ?? frame
  return { first: Math.min(a, b), last: Math.max(a, b), text: $('draft').value }
}

function updateFrame() {
  const range = selection()
  const marked = markIn != null || markOut != null
  $('playhead').style.left = percent(frame)
  $('position').value = frame
  scrubber.setAttribute('aria-valuenow', frame)
  $('elapsed').textContent = stamp((frame - view.start) / view.fps)
  $('focusFrame').textContent = frameLabel(range)
  $('offset').textContent = range.first === range.last ? relative(range.first, view) :
    `${range.last - range.first + 1} frames`
  $('clear').hidden = $('range').hidden = !marked
  pressed($('markIn'), markIn != null)
  pressed($('markOut'), markOut != null)
  $('range').style.left = percent(range.first)
  $('range').style.right = `calc(100% - ${percent(range.last)})`
  for (const jump of $('jump').children) jump.classList.toggle('active', +jump.dataset.frame === frame)
}

function seek(n) {
  frame = clamp(n)
  primary.currentTime = (frame + .5) / view.fps
  if (peer) secondary.currentTime = (frame - (view.contact ?? 0) + (peer.contact ?? 0) + .5) / peer.fps
  updateFrame()
}

function pause() {
  if (!playing) return
  playing = false
  cancelAnimationFrame(tick)
  for (const video of videos()) video.pause()
  $('play').replaceChildren(icon('play'))
  $('play').setAttribute('aria-label', 'Play')
  seek(frame)
}

function go(n) {
  pause()
  atPoster = false
  seek(n)
}

let tick
function togglePlay() {
  if (playing) return pause()
  const single = markIn != null && markIn === markOut
  const first = single ? view.start : markIn ?? view.start
  const last = single ? view.end : markOut ?? view.end
  if (atPoster || frame < first || frame >= last) seek(first)
  atPoster = false
  playing = true
  $('play').setAttribute('aria-label', 'Pause')
  $('play').replaceChildren(icon('pause'))
  function play() {
    for (const video of videos()) video.play().catch(error => {
      if (error.name !== 'AbortError') mediaError()
    })
  }
  function advance() {
    const now = Math.floor(primary.currentTime * view.fps)
    if (now > last || primary.ended) {
      if (!looping) return go(last)
      seek(first)
      play()
    } else if (now !== frame) {
      frame = clamp(now)
      if (peer && !secondary.seeking) {
        const target = primary.currentTime + ((peer.contact ?? 0) - (view.contact ?? 0)) / view.fps
        if (Math.abs(target - secondary.currentTime) * view.fps > 1) secondary.currentTime = target
      }
      updateFrame()
    }
    tick = requestAnimationFrame(advance)
  }
  play()
  tick = requestAnimationFrame(advance)
}

function mediaError() {
  pause()
  $('mediaError').textContent = 'Cannot play this film. Check the file or open Studio in Chrome or Safari.'
  $('mediaError').hidden = false
}

function renderMarkers() {
  $('events').replaceChildren()
  $('jump').replaceChildren()
  if (!view) return
  function place(f, label, style, action) {
    const pin = button(`${label} · F${f}`, action, null, style)
    pin.textContent = ''
    pin.style.left = percent(f)
    $('events').append(pin)
  }
  for (const [f, label] of view.markers) {
    const style = f === view.contact ? 'contact' : ''
    const jump = button(label, () => go(f), null, style)
    jump.title = `${label} · F${f}`
    jump.dataset.frame = f
    jump.classList.toggle('active', f === frame)
    $('jump').append(jump)
    place(f, label, style, jump.onclick)
  }
  for (const note of currentNotes()) {
    if (note.file === view.file && note.view === view.key && note.first >= view.start && note.first <= view.end) {
      place(note.first, note.text, 'noteMark', () => visit(note))
    }
  }
}

function mark(which) {
  pause()
  atPoster = false
  if (which === 'in') {
    markIn = frame
    if (markOut < frame) markOut = undefined
  } else if (which === 'out') {
    markOut = frame
    if (markIn > frame) markIn = undefined
  } else markIn = markOut = undefined
  updateFrame()
}

function scrub(event) {
  const rect = scrubber.getBoundingClientRect()
  const f = clamp(view.start + (event.clientX - rect.left) / rect.width * (view.end - view.start))
  $('hoverFrame').textContent = 'F' + f
  $('hoverFrame').style.left = percent(f)
  $('hoverFrame').hidden = false
  if (scrubber.hasPointerCapture(event.pointerId)) go(f)
}

function makePrompt() {
  pause()
  return promptFor(clip, view, selection(), peer)
}

async function persist(next) {
  if (saving) return false
  saving = true
  $('storage').textContent = 'Saving…'
  $('save').disabled = true
  try {
    const response = await fetch('/reviews', {
      method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify(next),
    })
    if (response.status === 409) throw new Error('Another tab saved a change. Copy your draft and reload.')
    if (!response.ok) throw new Error('Could not save. Check the Studio server and try again.')
    next.revision = (await response.json()).revision
    reviews = next
    $('storage').classList.remove('error')
    $('storage').replaceChildren(icon('saved'), 'Saved locally')
    return true
  } catch (error) {
    $('storage').classList.add('error')
    $('storage').textContent = 'Save failed'
    toast(error.message)
    return false
  } finally {
    saving = false
    $('save').disabled = !$('draft').value.trim()
    renderNotes()
  }
}

function resetDraft() {
  editing = null
  $('composeTitle').textContent = 'Your note'
  $('draft').value = ''
  $('save').replaceChildren(icon('plus'), 'Save note')
  $('save').disabled = $('cancel').hidden = true
}

async function saveNote() {
  if (!$('draft').value.trim() || saving) return
  const note = {
    id: editing?.id ?? crypto.randomUUID(), otherFile: peer?.file,
    ...selection(), clip: clip.id, view: view.key, other: other?.id,
    title: `${clip.title} ${clip.version}`, context: `${view.scenario} · ${view.camera}`,
    file: view.file, version: view.version, date: new Date().toISOString(), prompt: makePrompt(),
  }
  const notes = [note, ...reviews.notes.filter(n => n.id !== note.id)]
  $('draft').readOnly = true
  if (await persist({ ...reviews, notes })) {
    resetDraft()
    toast('Note saved')
  }
  $('draft').readOnly = false
}

function visit(note, edit = false) {
  const item = clips.find(c => c.id === note.clip && c.views.some(v => v.file === note.file))
    ?? clips.find(c => c.id === 'film:' + note.file.slice(0, -4))
  const target = item?.views.find(v => (v.key === note.view || v.key === 'full') && v.file === note.file)
  if (!target || target.version !== note.version) {
    toast('Film missing or replaced. The saved prompt is still available.')
    return
  }
  if (edit && item.id !== note.clip) {
    toast('This recording is now in older footage. Open the frame to add a new note.')
    return
  }
  if (note.otherFile && !clips.find(c => c.id === note.other)?.views.some(v => v.file === note.otherFile)) {
    toast('The comparison has been re-recorded. The original filenames are in the saved prompt.')
    note = {...note, other: null}
  }
  if (!openClip(item, target, {note, page: home(item)})) return
  if (edit) {
    editing = note
    $('composeTitle').textContent = 'Edit note'
    $('cancel').hidden = false
    $('draft').value = note.text
    $('save').replaceChildren(icon('check'), 'Update note')
    $('save').disabled = false
    $('draft').focus()
  }
}

function noteCard(note, full) {
  const card = element('article', 'note')
  const top = element('div', 'line top')
  if (full) top.append(element('b', '', note.title))
  top.append(button(frameLabel(note), () => visit(note), 'target', 'go'), element('small', '', note.context))
  const bottom = element('div', 'line')
  const controls = element('div', 'row')
  controls.append(button('Edit note', () => visit(note, true), 'edit', 'iconOnly'),
    button('Copy saved prompt', () => copy(note.prompt), 'copy', 'iconOnly'),
    button('Delete note', () => {
      if (confirm('Delete this note?')) persist({ ...reviews, notes: reviews.notes.filter(n => n !== note) })
    }, 'trash', 'iconOnly'))
  const date = new Date(note.date).toLocaleDateString(undefined, { day: 'numeric', month: 'short' })
  bottom.append(element('small', '', date), controls)
  card.append(top, element('p', '', note.text), bottom)
  return card
}

function renderNotes() {
  if (clip) {
    const notes = currentNotes()
    $('count').textContent = notes.length
    $('clipNotes').replaceChildren(...notes.map(n => noteCard(n, false)))
    if (!notes.length) $('clipNotes').append(element('p', 'empty', 'No notes on this animation yet.'))
    renderMarkers()
  }
  const query = $('findNote').value.trim().toLowerCase()
  const notes = reviews.notes.filter(n => n.prompt.toLowerCase().includes(query))
  $('notes').replaceChildren(...notes.map(n => noteCard(n, true)))
  if (!notes.length) $('notes').append(element('p', 'empty', reviews.notes.length ? 'No matching notes.' : 'Save feedback on a frame to see it here.'))
}

function shortcuts() {
  const rows = [
    ['Play / pause', 'Space'], ['Step one frame', '← / →'], ['Step ten frames', 'Shift + ← / →'],
    ['Mark in / out', 'I / O'], ['Clear selection', 'Esc'], ['Jump to contact', 'C'],
    ['Loop', 'L'], ['Fullscreen', 'F'], ['Search', '/'], ['Save note', '⌘ + Enter'],
  ]
  modal('Keyboard shortcuts', ...rows.map(([label, keys]) => {
    const row = element('div', 'line', label)
    row.append(element('kbd', '', keys))
    return row
  }))
}

function keydown(event) {
  if (dialog.open || !clip || $('review').hidden) return
  const key = event.key.toLowerCase()
  if (key === 'escape') {
    if ($('review').classList.contains('show')) $('review').classList.remove('show')
    else if (event.target.matches('input, textarea, select')) event.target.blur()
    else if (view) mark()
    return
  }
  if (event.metaKey || event.ctrlKey) {
    if (key === 'enter' && event.target === $('draft')) saveNote()
    return
  }
  if (event.target.matches('input, textarea, select')) return
  if (!view && !['/', '?'].includes(key)) return
  const step = event.shiftKey ? 10 : 1
  const commands = {
    ' ': togglePlay, arrowleft: () => go(frame - step), arrowright: () => go(frame + step),
    i: () => mark('in'), o: () => mark('out'), c: () => go(view.contact ?? view.poster),
    l: () => $('loop').click(), f: () => $('expand').click(), '?': shortcuts,
    '/': () => { $('review').classList.add('show'); $('query').focus() },
  }
  if (Object.hasOwn(commands, key)) {
    event.preventDefault()
    commands[key]()
  }
}

function bind() {
  for (const select of document.querySelectorAll('select')) {
    select.addEventListener('change', () => select.blur())
  }
  $('keys').onclick = shortcuts
  $('dismiss').onclick = () => dialog.close()
  for (const node of document.querySelectorAll('[data-tab]')) {
    node.onclick = () => {
      if (tab !== node.dataset.tab) switchTab(node.dataset.tab)
      else {
        showNotebook(false)
        if (matchMedia('(max-width: 1080px)').matches) $('review').classList.add('show')
      }
    }
  }
  $('notesTab').onclick = $('allNotes').onclick = () => showNotebook(true)
  $('findNote').oninput = renderNotes
  $('showLibrary').onclick = () => $('review').classList.add('show')
  $('hideLibrary').onclick = $('shade').onclick = () => $('review').classList.remove('show')
  $('query').oninput = $('scope').onchange = $('role').onchange = () => {
    renderLibrary()
    $('groups').scrollTop = 0
  }
  $('pickClip').onchange = () => {
    const item = clips.find(c => c.id === $('pickClip').value)
    const scenario = tab === 'drills' || scenarios(item).has(selectedScenario) ? selectedScenario : ''
    const target = viewFor(item, tab, scenario, view?.camera)
    if (!openClip(item, target, {scenario, query: ''})) $('pickClip').value = clip.id
  }
  $('showRecordings').onclick = () => showRecordings(!recordingsOpen)
  $('recordDate').onclick = () => {
    $('details').parentElement.open = true
    $('details').parentElement.scrollIntoView({block: 'nearest'})
  }
  $('sync').onclick = () => run('sync')
  $('scenario').onchange = () => openClip(clip, clip.views.find(v => v.scenario === $('scenario').value))
  $('other').onchange = () => compare(true)
  $('compare').onclick = () => compare(!other)
  $('play').onclick = primary.onclick = secondary.onclick = togglePlay
  primary.onerror = secondary.onerror = mediaError
  $('previous').onclick = () => go(frame - 1)
  $('next').onclick = () => go(frame + 1)
  $('loop').onclick = () => pressed($('loop'), looping = !looping)
  $('rate').onchange = () => {
    $('rateLabel').textContent = `${+$('rate').value}×`
    for (const video of videos()) video.playbackRate = +$('rate').value
  }
  $('expand').onclick = () => document.fullscreenElement ? document.exitFullscreen() : $('viewer').requestFullscreen()
  $('markIn').onclick = () => mark('in')
  $('markOut').onclick = () => mark('out')
  $('clear').onclick = () => mark()
  $('position').onfocus = $('draft').onfocus = pause
  $('position').onchange = () => go(+$('position').value)
  $('position').onkeydown = e => { if (e.key === 'Enter') $('position').blur() }
  scrubber.onpointerdown = event => { scrubber.setPointerCapture(event.pointerId); scrub(event) }
  scrubber.onpointermove = scrub
  scrubber.onpointerleave = scrubber.onpointerup = () => $('hoverFrame').hidden = true
  $('draft').oninput = () => $('save').disabled = !$('draft').value.trim()
  $('save').onclick = saveNote
  $('cancel').onclick = resetDraft
  $('preview').onclick = () => preview(makePrompt())
  $('copy').onclick = () => copy(makePrompt())
  document.addEventListener('keydown', keydown)
  window.addEventListener('hashchange', event => {
    const address = new URLSearchParams(location.hash.slice(1))
    if (!openAddress(address)) history.replaceState(null, '', event.oldURL)
  })
  window.addEventListener('beforeunload', event => {
    if (saving || $('draft').value.trim()) {
      event.preventDefault()
      event.returnValue = true
    }
  })
}

async function api(path, data) {
  const response = await fetch(path, data && {
    method: 'POST', headers: {'Content-Type': 'application/json'}, body: JSON.stringify(data),
  })
  if (!response.ok) throw new Error(`Could not load ${path}`)
  return response.json()
}

function openAddress(address, preferred) {
  const item = byAddress(clips, address.get('animation'))
  const page = address.get('tab')
  if (!item) return Object.hasOwn(tabs, page) && switchTab(page)
  const scenario = scenarios(item).has(address.get('scenario')) ? address.get('scenario') : ''
  const destination = inTab(item, page) ? page : home(item)
  const target = item.views.find(v => preferred && v.slot === preferred && v.scenario === (scenario || selectedScenario))
    ?? item.views.find(v => preferred && v.slot === preferred)
    ?? item.views.find(v => v.key === address.get('view'))
    ?? viewFor(item, destination, scenario)
  return openClip(item, target, {page: destination, scenario})
}

async function reload(preferred) {
  const [films, playback] = await Promise.all([api('/library'), api('/playback')])
  if (saving || $('draft').value.trim()) return false
  clips = catalogue(films, playback)
  const assets = clips.filter(c => c.asset)
  function fillFilter(select, label, values) {
    const current = select.value
    const names = [...new Set(values)]
    options(select, [['', label], ...names.map(name => [name, name])])
    if (names.includes(current)) select.value = current
  }
  fillFilter($('scope'), 'All scenarios', assets.flatMap(c => [...scenarios(c).keys()]))
  fillFilter($('role'), 'All roles', assets.map(c => c.role))
  $('sync').title = playback.updated ? `${playback.assets.length} animations · synced ${shortDate(playback.updated)}` : 'Read saved animations from Unreal'
  $('recordingHint').hidden = !!playback.updated && !playback.assets.some(a => a.changed)
  $('recordingHint').textContent = playback.updated ? 'Assets changed. Sync Unreal to update the library.' : 'Click Sync Unreal to index saved animations.'
  $('loading').hidden = !!clips.length
  if (clips.length) {
    const notebook = !$('notebook').hidden
    const address = new URLSearchParams(location.hash.slice(1))
    if (!openAddress(address, preferred)) openClip(clips[0], viewFor(clips[0], home(clips[0])), {page: home(clips[0])})
    if (notebook) showNotebook(true)
  } else $('loading').textContent = 'Click Sync Unreal to read saved tennis animations.'
  return true
}

function renderJob() {
  const bar = $('job')
  bar.hidden = !job.running && !job.error
  if (job.running) {
    const progress = job.completed ? ` · ${Math.min(100, Math.round(job.completed * 100 / job.frames))}%` : ''
    bar.textContent = job.action === 'external' ? 'Unreal is busy outside Studio. Recording controls will return when it finishes.'
      : job.action === 'sync' ? 'Reading saved animations in Unreal…'
      : job.action === 'play' ? 'Launching the native game…'
      : `Recording ${job.index} of ${job.total} in Unreal${job.label ? ' · ' + job.label : ''}${progress}…`
  } else if (job.error) {
    bar.replaceChildren(job.error, button('Dismiss', () => { bar.hidden = true }, 'close', 'iconOnly'))
  }
  renderRecordings()
}

async function run(action, slot, camera) {
  if (job.running) return
  if (action === 'play') pause()
  job = {running: true, action, slot, index: 1, total: 1}
  renderJob()
  try {
    job = await api('/job', {action, slot, camera})
    requested = {id: job.id, clip: clip?.id, slot: job.slot, view}
  } catch (error) {
    job = {error: error.message}
  }
  renderJob()
}

async function monitor() {
  try {
    const before = job
    const state = await api('/job')
    if (before !== job || (job.running && !job.id)) return
    const completed = job.running && !state.running
    const external = job.action === 'external'
    if (state.running || completed) {
      job = state
      renderJob()
    }
    if (!state.running && state.generation !== generation && !playing && !saving && !$('draft').value.trim()) {
      const focused = requested?.id === state.id && requested?.clip === clip?.id && requested?.view === view
      if (await reload(focused ? requested.slot : null)) {
        generation = state.generation
        toast(state.action === 'sync' ? 'Unreal library updated' : 'Recordings updated')
      }
    } else if (completed && !external && !state.error && state.action !== 'play') {
      toast('Finished. Studio will refresh after playback or editing.')
    }
  } catch {
    if (job.running) toast('Cannot reach Studio. Checking again…')
  } finally {
    setTimeout(monitor, job.running ? 1200 : 3500)
  }
}

async function init() {
  document.querySelectorAll('[data-icon]').forEach(i => i.replaceWith(icon(i.dataset.icon)))
  const [saved, state] = await Promise.all([api('/reviews'), api('/job')])
  reviews = saved
  job = state
  generation = job.generation
  bind()
  await reload()
  renderJob()
  monitor()
}

init().catch(error => {
  $('loading').textContent = `${error.message}. Check the Studio server and reload.`
  console.error(error)
})
