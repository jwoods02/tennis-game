import { catalogue, matchingView, promptFor, relative, stamp } from './library.mjs'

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

let clips = [], reviews, clip, view, other, peer
let frame, markIn, markOut, editing, atPoster
let playing = false, looping = true, saving = false, archive = false
const collapsed = new Set(['Match footage'])
const historical = item => ['Earlier takes', 'Comparison films', 'Other films'].includes(item.group)
const currentNotes = () => reviews.notes.filter(note => note.clip === clip.id && clip.views.some(v => v.file === note.file))

function renderLibrary() {
  const query = $('query').value.trim().toLowerCase()
  pressed($('archive'), archive)
  $('archive').querySelector('span').textContent = archive ? 'Back to animations' : 'Show older footage'
  const groups = new Map()
  for (const item of clips) {
    if (historical(item) !== archive) continue
    const terms = [item.group, item.title, item.version, item.subtitle, ...item.views.flatMap(v => [v.file, v.scenario, v.animation, v.sequence])]
    if (!terms.join(' ').toLowerCase().includes(query)) continue
    if (!groups.has(item.group)) groups.set(item.group, [])
    groups.get(item.group).push(item)
  }
  const nodes = []
  for (const [group, items] of groups) {
    const list = element('div')
    list.hidden = !query && collapsed.has(group)
    const heading = button(group, () => {
      list.hidden = !list.hidden
      if (list.hidden) collapsed.add(group)
      else collapsed.delete(group)
      heading.setAttribute('aria-expanded', !list.hidden)
    }, 'down', 'group')
    heading.setAttribute('aria-expanded', !list.hidden)
    heading.append(element('small', '', items.length))
    for (const item of items) {
      const v = item.views[0]
      const row = button(item.title, () => openClip(item), null, 'clip')
      row.setAttribute('aria-current', item === clip)
      row.title = item.description
      const thumb = element('span', 'thumb')
      const image = element('img')
      image.alt = ''
      image.loading = 'lazy'
      image.src = `/preview/${v.poster}/${v.poster}/${fileURL(v)}`
      thumb.append(image)
      const info = element('span')
      info.append(element('b', '', item.title), element('span', 'row', item.subtitle))
      row.replaceChildren(thumb, info)
      list.append(row)
    }
    nodes.push(heading, list)
  }
  if (!nodes.length) nodes.push(element('p', 'empty', 'No matching films'))
  $('groups').replaceChildren(...nodes)
}

function renderDetails() {
  $('origin').textContent = view.origin || clip.group
  $('description').textContent = clip.description
  $('action').textContent = view.movement ? 'Epic’s Motion Matching chooses and blends the steps in play.'
    : view.commit ? 'Contact marks when the game counts the hit. The ball can still appear to miss the strings.'
    : view.sync ? view.detail : ''
  $('refilm').hidden = !view.commit
  $('details').replaceChildren()
  function field(name, value, code = false) {
    if (!value) return
    const dd = element('dd', code ? 'code' : '', code ? value.split('/').pop() : value)
    dd.title = value
    $('details').append(element('dt', '', name), dd)
  }
  field('Animation', view.animation, true)
  field('Sequence', view.sequence, true)
  field('Movement', view.movement)
  field('Game build', view.commit, true)
  field('Scenario', view.scenario)
  if (view.contact != null) {
    field('Hit decision', `F${view.contact} in the film`)
    field('Contact marker', `${view.assetContact.toFixed(2)} s in the animation`)
  }
  field('Film', view.file, true)
  field('Original', view.source)
  if (view.source) field('Excerpt starts', stamp(view.offset))
}

function showNotebook(show) {
  pause()
  $('notebook').hidden = !show
  $('review').hidden = show || !clip
  pressed($('notesTab'), show)
  pressed($('reviewTab'), !show)
  if (show) renderNotes()
}

function canLeave() {
  return !saving && (!$('draft').value.trim() || confirm('Discard the unsaved feedback?'))
}

function openClip(item, target = item.views[0], note) {
  if (!canLeave()) {
    if (view) $('scenario').value = view.scenario
    return false
  }
  pause()
  const sameItem = clip === item && view !== target
  atPoster = !note && (!sameItem || atPoster)
  const start = note?.first ?? (sameItem ? frame - (view.contact ?? 0) + (target.contact ?? 0) : target.poster)
  archive = historical(item)
  clip = item
  view = target
  showNotebook(false)
  $('review').classList.remove('show')
  $('title').textContent = item.title
  $('version').hidden = !item.version
  $('version').textContent = item.version
  $('version').classList.toggle('current', item.version === 'In game')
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
    const toggle = button(angle.camera, () => { if (angle !== view) openClip(item, angle) })
    pressed(toggle, angle === view)
    $('camera').append(toggle)
  }
  const compatible = clips.filter(c => c !== clip && (!historical(c) || archive) && matchingView(view, c))
  options($('other'), compatible.map(c => [c.id, `${c.title} · ${c.subtitle}`]))
  $('compare').hidden = !compatible.length
  const compareId = note ? note.other : sameItem && other?.id
  if (compatible.some(c => c.id === compareId)) $('other').value = compareId
  $('mediaError').hidden = true
  resetDraft()
  const hasRange = note && note.first !== note.last
  markIn = hasRange ? note.first : undefined
  markOut = hasRange ? note.last : undefined
  $('position').min = view.start
  $('position').max = view.end
  scrubber.setAttribute('aria-valuemin', view.start)
  scrubber.setAttribute('aria-valuemax', view.end)
  $('fps').textContent = `${+view.fps.toFixed(3)} fps`
  $('duration').textContent = stamp((view.end + 1 - view.start) / view.fps)
  $('strip').style.backgroundImage = `url("/preview/${view.start}/${view.end}/${fileURL(view)}")`
  $('ruler').replaceChildren(...Array.from({ length: 6 }, (_, i) =>
    element('span', '', Math.round(view.start + i * (view.end - view.start) / 5))))
  frame = clamp(start)
  loadFilm(primary, view)
  compare(!!compareId && compatible.some(c => c.id === compareId))
  renderLibrary()
  renderNotes()
  $('desk').scrollTop = 0
  $('inspector').scrollTop = 0
  return true
}

function compare(enable) {
  pause()
  other = enable ? clips.find(c => c.id === $('other').value) : null
  peer = other && matchingView(view, other)
  const against = clips.find(c => c.id === $('other').value)
  const label = view.commit ? 'Compare with drill' : 'Compare takes'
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
    $('comparison').textContent = view.commit
      ? 'Left: a wide ball in the game. Right: a stationary start in the forehand drill. Both reach the game’s hit decision together.'
      : 'Same feed and inputs, aligned at contact. Watch the feet during the turn and the first step back.'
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
  if (peer) secondary.currentTime = (frame - view.contact + peer.contact + .5) / peer.fps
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
        const target = primary.currentTime + (peer.contact - view.contact) / view.fps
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
    if (note.view === view.key) place(note.first, note.text, 'noteMark', () => visit(note))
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
    id: editing?.id ?? crypto.randomUUID(),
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
  if (!openClip(item, target, note)) return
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
    else mark()
    return
  }
  if (event.metaKey || event.ctrlKey) {
    if (key === 'enter' && event.target === $('draft')) saveNote()
    return
  }
  if (event.target.matches('input, textarea, select')) return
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
  $('reviewTab').onclick = () => showNotebook(false)
  $('notesTab').onclick = $('allNotes').onclick = () => showNotebook(true)
  $('findNote').oninput = renderNotes
  $('showLibrary').onclick = () => $('review').classList.add('show')
  $('hideLibrary').onclick = $('shade').onclick = () => $('review').classList.remove('show')
  $('query').oninput = renderLibrary
  $('archive').onclick = () => {
    archive = !archive
    $('query').value = ''
    renderLibrary()
    $('groups').scrollTop = 0
  }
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
  window.addEventListener('beforeunload', event => {
    if (saving || $('draft').value.trim()) {
      event.preventDefault()
      event.returnValue = true
    }
  })
}

async function init() {
  document.querySelectorAll('[data-icon]').forEach(i => i.replaceWith(icon(i.dataset.icon)))
  const [films, saved, playback] = await Promise.all(['/library', '/reviews', '/playback'].map(async path => {
    const response = await fetch(path)
    if (!response.ok) throw new Error(`Could not load ${path}`)
    return response.json()
  }))
  clips = catalogue(films, playback)
  reviews = saved
  if (!playback.game?.current || !clips.some(c => c.group === 'In the game')) {
    $('recordingHint').hidden = false
    $('recordingHint').textContent = 'Run Film Current Game.command and reload to see the current build.'
  }
  bind()
  if (clips.length) {
    openClip(clips[0])
    $('loading').hidden = true
  } else {
    $('loading').textContent = 'No local films. Run Film Current Game.command in unreal-game with Unreal and FFmpeg installed, then reload.'
  }
}

init().catch(error => {
  $('loading').textContent = `${error.message}. Check the Studio server and reload.`
  console.error(error)
})
