import * as THREE from 'three'
import { buildAthlete } from './mesh.js'

const $ = id => document.getElementById(id)
const { clips } = window.catalog
const byId = new Map(clips.map(c => [c.id, c]))
const references = new Set(clips.flatMap(c => [c.reference, c.previous]))
const library = clips.filter(c => !references.has(c.id))
const saved = new Set()
const storageKey = 'baseline.motion.saved'
try {
  for (const id of JSON.parse(localStorage.getItem(storageKey) || '[]')) saved.add(id)
} catch {}
let clip, visible, frame, onlySaved = false, mode = '', ready = false, playing = false
let follow = true, angle = 'Front', yaw, pitch, zoom, panX, panY

function button(parent, label, action) {
  const b = document.createElement('button')
  b.textContent = label
  b.onclick = action
  parent.append(b)
  return b
}

function heading(parent, tag, label) {
  const el = document.createElement(tag)
  el.textContent = label
  parent.append(el)
}

function gallery() {
  const active = library.filter(c => saved.has(c.id))
  visible = onlySaved ? active : library
  $('all').lastElementChild.textContent = library.length
  $('saved').lastElementChild.textContent = active.length
  $('all').ariaPressed = !onlySaved
  $('saved').ariaPressed = onlySaved
  $('clips').replaceChildren()
  if (!visible.length) heading($('clips'), 'p', 'Use the star to save a clip here.')
  function entry(parent, c, label) {
    const b = button(parent, label, () => {
      select(c)
      if (innerWidth <= 820) document.querySelector('main').scrollIntoView()
    })
    b.dataset.id = c.id
    b.classList.toggle('marked', saved.has(c.id))
    b.title = [c.group, c.wing, c.stroke, c.label, c.stance].join(' · ')
    return b
  }
  for (const group of new Set(visible.map(c => c.group))) {
    const section = document.createElement('div')
    section.className = 'group'
    $('clips').append(section)
    heading(section, 'h2', group)
    const members = visible.filter(c => c.group === group)
    if (group === 'Rally') {
      for (const c of members) {
        const b = entry(section, c, c.label)
        b.className += ' single'
        heading(b, 'span', c.stroke)
      }
      continue
    }
    for (const wing of new Set(members.map(c => c.wing))) {
      const side = members.filter(c => c.wing === wing)
      heading(section, 'h3', wing)
      if (group === 'Pressure') {
        const row = document.createElement('div')
        row.className = 'row pressure'
        section.append(row)
        for (const c of side) entry(row, c, c.label)
        continue
      }
      for (const stroke of new Set(side.map(c => c.stroke))) {
        const row = document.createElement('div')
        row.className = group === 'Power' ? 'row power' : 'row'
        section.append(row)
        heading(row, 'span', stroke)
        for (const c of side.filter(c => c.stroke === stroke)) {
          const power = group === 'Power'
          const b = entry(row, c, power ? c.label : c.height)
          if (!power) b.style.gridColumn = ['Low', 'Middle', 'High'].indexOf(c.height) + 2
        }
      }
    }
  }
  visible = Array.from($('clips').querySelectorAll('button'), b => byId.get(b.dataset.id))
}

function highlight(reveal) {
  $('save').ariaPressed = saved.has(clip.id)
  for (const b of $('clips').querySelectorAll('button')) {
    b.ariaCurrent = b.dataset.id === clip.id
    if (reveal && b.dataset.id === clip.id && innerWidth > 820) {
      const target = clip.group === 'Pressure' ? b.closest('.group') : b
      target.scrollIntoView({block:'nearest'})
    }
  }
  $('previous').disabled = $('next').disabled = !visible.length
}

function filter(value) {
  onlySaved = value
  gallery()
  if (visible.length && !visible.includes(clip)) select(visible[0])
  else highlight(true)
}
$('all').onclick = () => filter(false)
$('saved').onclick = () => filter(true)
$('save').onclick = () => {
  if (saved.has(clip.id)) saved.delete(clip.id)
  else saved.add(clip.id)
  try { localStorage.setItem(storageKey, JSON.stringify([...saved])) } catch {}
  const scroll = $('clips').scrollTop
  gallery()
  highlight(false)
  $('clips').scrollTop = scroll
}
function cycle(direction) {
  const index = visible.indexOf(clip)
  const start = index < 0 && direction < 0 ? 0 : index
  if (visible.length) select(visible[(start + direction + visible.length) % visible.length])
}
$('previous').onclick = () => cycle(-1)
$('next').onclick = () => cycle(1)

const canvas = document.querySelector('canvas')
let renderer
try {
  renderer = new THREE.WebGLRenderer({canvas, antialias:true})
} catch (error) {
  $('status').hidden = false
  $('status').textContent = 'WebGL 2 is unavailable. Open this page in a browser with graphics acceleration enabled or use Watch rally.'
  throw error
}
renderer.shadowMap.enabled = true
renderer.shadowMap.type = THREE.PCFShadowMap
renderer.setScissorTest(true)
const camera = new THREE.PerspectiveCamera(32, 1, 2, 7000)
const scene = new THREE.Scene()
scene.background = new THREE.Color(0xc5e3ea)
scene.fog = new THREE.FogExp2(0xc5e3ea, .00038)
scene.add(new THREE.HemisphereLight(0xfffaff, 0xb5d4ee, 1.8))
const sun = new THREE.DirectionalLight(0xfff3d8, 2.2)
sun.castShadow = true
sun.shadow.mapSize.set(1536, 1536)
Object.assign(sun.shadow.camera, {left:-290, right:290, top:290, bottom:-290, far:1300})
sun.shadow.normalBias = .28
sun.shadow.bias = -.0001
scene.add(sun, sun.target)

const cube = new THREE.BoxGeometry()
function box(color, x,y,z, w,h,d) {
  const mesh = new THREE.Mesh(cube, new THREE.MeshStandardMaterial({color}))
  mesh.position.set(x,y,z)
  mesh.scale.set(w,h,d)
  mesh.receiveShadow = true
  scene.add(mesh)
  return mesh
}
function texture(width, height, paint) {
  const source = document.createElement('canvas')
  source.width = width
  source.height = height
  paint(source.getContext('2d'))
  const map = new THREE.CanvasTexture(source)
  map.colorSpace = THREE.SRGBColorSpace
  map.wrapS = map.wrapT = THREE.RepeatWrapping
  map.anisotropy = Math.min(8, renderer.capabilities.getMaxAnisotropy())
  return map
}
const grit = texture(256,256,ctx => {
  ctx.fillStyle = '#fff'
  ctx.fillRect(0,0,256,256)
  ctx.fillStyle = '#0001'
  for (let i=0;i<29000;i++) ctx.fillRect(Math.random()*256, Math.random()*256,1,1)
})
for (const ground of [box(0x318674,0,-2,0,2800,3,4200), box(0x347eb6,0,-1,0,1097,2,2377)]) {
  const map = grit.clone()
  map.repeat.set(ground.scale.x/160, ground.scale.z/160)
  ground.material.map = map
}
const white = 0xf9f8ec
const screens = []
for (const s of [-1,1]) {
  box(white,0,.05,s*1188.5,1102,.2,9)
  box(white,0,.05,s*1175,5,.2,27)
  box(white,0,.05,s*640,823,.2,5)
  for (const side of [411.5,548.5]) box(white,side*s,.05,0,5,.2,2377)
  const back = [box(0x153f3d,0,165,s*1900,2400,330,12)]
  const side = [box(0x164441,s*1200,165,0,12,330,3800)]
  for (let i=-1200;i<=1200;i+=300) back.push(box(0x10302f,i,179,s*1894,8,358,9))
  for (let i=-1800;i<=1800;i+=300) side.push(box(0x10302f,s*1194,179,i,9,358,8))
  screens.push({s,back,side})
  box(0x182e32,s*503,55,0,9,110,9)
}
box(white,0,.05,0,5,.2,1280)
const net = box(0x132c36,0,46,0,1006,92,1)
net.material.transparent = true
net.material.opacity = .68
net.material.map = texture(32,32,ctx => {
  ctx.fillStyle = '#fff'
  ctx.fillRect(0,0,6,32)
  ctx.fillRect(0,0,32,6)
})
net.material.map.repeat.set(200,18)
box(white,0,92,0,1006,5,1.5)
const ball = new THREE.Mesh(new THREE.SphereGeometry(3.35,32,16), new THREE.MeshStandardMaterial({color:0xe5ff21}))
ball.castShadow = true
scene.add(ball)
const athlete = buildAthlete(THREE, scene)
let views, anchors
window.addEventListener('pagehide', event => {
  if (event.persisted) return
  ready = false
  athlete.dispose()
  renderer.dispose()
})

function render() {
  if (!ready) return
  const stacked = views.length > 1 && canvas.clientWidth < canvas.clientHeight
  $('split').classList.toggle('stacked', stacked)
  const w = canvas.clientWidth / (stacked ? 1 : views.length)
  const h = canvas.clientHeight / (stacked ? views.length : 1)
  camera.aspect = w/h
  camera.updateProjectionMatrix()
  const feet = angle === 'Feet'
  const court = angle === 'Court level'
  const span = feet ? Math.max(128,165/camera.aspect) : Math.max(court ? 280 : 264,290/camera.aspect)
  const distance = span/(2*Math.tan(camera.fov*Math.PI/360)*zoom)
  const centre = new THREE.Vector3()
  for (const [i,c] of views.entries()) {
    const target = frame - clip.contact + c.contact
    const index = THREE.MathUtils.clamp(target, 0, c.frames-1)
    const badge = $('split').children[i]
    if (index !== target) badge.dataset.held = target < 0 ? 'First frame held' : 'Last frame held'
    else delete badge.dataset.held
    const pose = athlete.setFrame(window.takes[c.id], index)
    ball.position.copy(pose.ball)
    const {x,y,z} = pose.hip
    const baseline = Math.round(z-1188.5)
    const location = baseline ? Math.abs(baseline)+' cm '+(baseline>0 ? 'behind' : 'inside')+' baseline' : 'At baseline'
    const height = 'Hips '+Math.round(y)+' cm'
    const metric = $('metrics').children[i]
    metric.textContent = w<310 ? height : height+(w<360 ? '' : ' high')+'  ·  '+location
    if ($('elbows').ariaPressed === 'true') {
      const [left, right] = c.elbows.slice(2*index, 2*index+2)
      metric.textContent = w<310 ? 'L '+left+'°   R '+right+'°' : 'Left '+left+'°   ·   Right '+right+'°'
    }
    sun.target.position.set(x,0,z)
    sun.position.set(x-370,655,z-240)
    centre.copy(follow ? pose.hip : anchors[i])
    centre.y = (feet ? 28 : court ? 108 : 97) + panY
    centre.x += panX*Math.cos(yaw) + (feet ? 0 : clip.wing === 'Backhand' ? -24 : 24)
    centre.z += panX*Math.sin(yaw) - (feet ? 0 : 17)
    camera.position.setFromSphericalCoords(distance, Math.PI/2-pitch, Math.PI-yaw).add(centre)
    camera.position.y = Math.max(5,camera.position.y)
    camera.lookAt(centre)
    for (const {s,back,side} of screens) {
      for (const m of back) m.visible = camera.position.z*s < 1880
      for (const m of side) m.visible = camera.position.x*s < 1180
    }
    const left = stacked ? 0 : i*w
    const bottom = stacked ? (views.length-1-i)*h : 0
    renderer.setViewport(left,bottom,w,h)
    renderer.setScissor(left,bottom,w,h)
    renderer.render(scene,camera)
  }
}
new ResizeObserver(() => {
  renderer.setPixelRatio(Math.min(devicePixelRatio,2))
  renderer.setSize(canvas.clientWidth,canvas.clientHeight,false)
  render()
}).observe(canvas)

const angles = {'Front':[14,12],'Side':[-90,7],'Behind':[180,13],'Court level':[24,-6],'Feet':[-32,22]}
for (const name of Object.keys(angles)) button($('views'), name, () => preset(name))
function preset(name) {
  angle = name
  const [azimuth,elevation] = angles[name]
  yaw = azimuth * Math.PI/180 * (clip.wing === 'Forehand' ? -1 : 1)
  pitch = elevation * Math.PI/180
  panX = panY = 0
  zoom = 1
  for (const b of $('views').children) b.ariaPressed = b.textContent === name
  render()
}
$('elbows').onclick = () => {
  const active = $('elbows').ariaPressed !== 'true'
  $('elbows').ariaPressed = active
  $('stage').classList.toggle('angles', active)
  render()
}
$('follow').onclick = () => {
  follow = !follow
  $('follow').ariaPressed = follow
  render()
}
$('reset').onclick = () => preset(angle)
function magnify(factor) {
  zoom = THREE.MathUtils.clamp(zoom*factor,.38,4)
  render()
}
$('in').onclick = () => magnify(1.2)
$('out').onclick = () => magnify(1/1.2)
canvas.onwheel = e => {
  e.preventDefault()
  magnify(Math.exp(-e.deltaY*.002))
}
let drag
canvas.onpointerdown = e => {
  canvas.setPointerCapture(e.pointerId)
  drag = {x:e.clientX,y:e.clientY,yaw,pitch,panX,panY,moved:false}
}
canvas.onpointermove = e => {
  if (!drag) return
  const x = e.clientX-drag.x, y = e.clientY-drag.y
  if (!drag.moved && Math.hypot(x,y)<3) return
  drag.moved = true
  if (e.shiftKey) {
    panX = drag.panX + x*250/canvas.clientHeight/zoom
    panY = drag.panY + y*250/canvas.clientHeight/zoom
  } else {
    yaw = drag.yaw + x*.008
    pitch = THREE.MathUtils.clamp(drag.pitch+y*.006,-.32,1.5)
    for (const b of $('views').children) b.ariaPressed = false
  }
  render()
}
canvas.onpointerup = () => {
  if (drag && !drag.moved) toggle()
  drag = null
}
canvas.onpointercancel = () => drag = null

const loads = new Map()
function load(c) {
  if (window.takes[c.id]) return Promise.resolve()
  if (loads.has(c.id)) return loads.get(c.id)
  const task = new Promise((resolve,reject) => {
    const script = document.createElement('script')
    script.src = c.path
    script.onload = () => window.takes[c.id] ? resolve() : reject()
    script.onerror = reject
    document.body.append(script)
  }).finally(() => loads.delete(c.id))
  loads.set(c.id, task)
  return task
}

let request = 0
function stance(c) {
  return c.stance === 'Open' ? 'Open stance' : c.stance
}

const controls = $('comparisons').querySelectorAll('button')
const spins = ['Flat','Topspin','Slice']
const situations = ['Stretched','Jammed','Defensive']

function comparisons(c) {
  const side = library.filter(t => t.group === c.group && t.wing === c.wing)
  const options = new Map()
  if (c.reference) options.set('compare', [byId.get(c.reference), c])
  if (c.previous) options.set('previous', [byId.get(c.previous), c])
  if (['Drives','Wide balls'].includes(c.group)) {
    options.set('heights', side.filter(t => t.stroke === c.stroke).sort((a,b) => a.z-b.z))
  }
  if (c.group === 'Drives' && spins.includes(c.stroke)) {
    options.set('spin', spins.map(stroke => side.find(t => t.height === c.height && t.stroke === stroke)))
  }
  if (c.group === 'Pressure') {
    options.set('pressure', situations.map(label => side.find(t => t.label === label)))
  }
  return options
}

function paneLabel(take) {
  switch (mode) {
    case 'heights': return take.height+' · '+Math.round(take.z)+' cm'
    case 'spin': return take.stroke
    case 'pressure': return take.label
    case 'previous': return take === clip ? 'Current' : 'Before · 2a01be5'
    case 'compare': return take === clip && views[0].stance === clip.stance ? clip.stance+' · current' : stance(take)
    default: return ''
  }
}

async function select(c, start = playing ? 0 : c.contact) {
  const token = ++request
  ready = false
  if (clip && clip.wing !== c.wing) yaw = -yaw
  clip = c
  if (yaw === undefined) preset(angle)
  frame = start
  const options = comparisons(c)
  views = options.get(mode) || [c]
  const hash = '#' + c.id + (views.length > 1 ? '/'+mode : '')
  try {
    if (location.hash !== hash) history.replaceState(null, '', hash)
  } catch {}
  $('comparisons').hidden = !options.size
  for (const control of controls) {
    control.hidden = !options.has(control.dataset.mode)
    control.ariaPressed = !control.hidden && control.dataset.mode === mode
  }
  $('stage').style.setProperty('--panes', views.length)
  $('split').hidden = views.length === 1
  $('split').replaceChildren()
  $('metrics').replaceChildren()
  for (const take of views) {
    const badge = document.createElement('span')
    badge.textContent = paneLabel(take)
    if (mode === 'pressure') badge.dataset.feed = Math.round(take.z)+' cm ball · '+Math.round(take.charge*100)+'% charge'
    badge.ariaCurrent = take === c
    $('split').append(badge)
    $('metrics').append(document.createElement('span'))
  }
  const wing = c.wing === 'Backhand' && c.stroke !== 'Slice' ? 'two-handed backhand' : c.wing.toLowerCase()
  document.querySelector('h1').textContent = c.stroke + ' ' + wing
  const label = c.group === 'Drives' ? '' : c.group === 'Wide balls' ? 'Wide ball' : c.label
  $('meta').textContent = [label,c.height + ' · ' + Math.round(c.z) + ' cm',stance(c),Math.round(c.charge*100) + '% charge'].filter(Boolean).join('   ·   ')
  $('meta').title = c.note || ''
  $('seek').max = c.frames-1
  phases()
  highlight(true)
  update(frame)
  $('status').textContent = 'Loading clip…'
  const delay = setTimeout(() => { if (request === token) $('status').hidden = false }, 220)
  try {
    await Promise.all(views.map(load))
    if (token !== request) return
    $('status').hidden = true
    anchors = views.map(take => athlete.setFrame(window.takes[take.id],take.contact).hip.clone())
    if (views.length === 2) anchors[0] = anchors[1]
    ready = true
    update(frame)
  } catch (error) {
    if (token !== request) return
    console.error(error)
    ready = false
    $('status').hidden = false
    $('status').textContent = 'Unable to load this clip. Select it to retry.'
  } finally {
    clearTimeout(delay)
  }
}
for (const control of controls) control.onclick = () => {
  const name = control.dataset.mode
  mode = mode === name ? '' : name
  select(clip,frame)
}

function phases() {
  $('phases').replaceChildren()
  const width = $('phases').clientWidth
  const beats = [[-48,'Approach'],[-20,'Coil'],[0,'Contact'],[14,'Transfer'],[39,'Recovery']]
    .filter(([offset]) => clip.contact + offset >= 0 && clip.contact + offset < clip.frames)
  const gap = Math.min(69, width/beats.length)
  let edge = 0
  for (const [i,[offset,name]] of beats.entries()) {
    const target = clip.contact + offset
    const x = target/(clip.frames-1)*width
    const label = THREE.MathUtils.clamp(x, edge+gap/2, width-(beats.length-i-.5)*gap)
    edge = label+gap/2
    const b = button($('phases'),name,()=>seek(target))
    b.style.left = label+'px'
    b.style.setProperty('--delta', x-label+'px')
    b.dataset.frame = target
    b.classList.toggle('hit',offset === 0)
    if (offset === 0) b.title = 'The pose is interpolated to the exact time the simulation recorded the hit. Press C to jump here.'
    b.ariaPressed = target===frame
  }
}
new ResizeObserver(phases).observe($('phases'))

function update(index) {
  frame = index
  $('seek').value = frame
  $('seek').style.setProperty('--progress',100*frame/(clip.frames-1)+'%')
  const delta = frame-clip.contact
  $('offset').textContent = delta ? (delta>0?'+':'') + Math.round(delta*1000/60)+' ms' : 'Contact'
  $('frame').textContent = 'Frame ' + (frame+1) + ' / ' + clip.frames
  for (const b of $('phases').children) b.ariaPressed = +b.dataset.frame === frame
  render()
}

let remainder = 0, last = 0
function setPlaying(value) {
  playing = value
  $('play').classList.toggle('playing',value)
  $('play').ariaLabel = value ? 'Pause' : 'Play'
  remainder = 0
  last = performance.now()
}
function seek(target) {
  setPlaying(false)
  update(THREE.MathUtils.clamp(target,0,clip.frames-1))
}
function toggle() {
  setPlaying(!playing)
}
function tick(now) {
  if (playing && ready) {
    remainder += Math.max(0,Math.min(now-last,150))*.06*Number($('speed').value)
    const frames = Math.floor(remainder)
    remainder -= frames
    if (frame+frames >= clip.frames && $('loop').value === 'list' && visible.length > 1) cycle(1)
    else if (frames) update((frame+frames)%clip.frames)
  }
  last = now
  requestAnimationFrame(tick)
}
$('seek').oninput = () => seek(+$('seek').value)
$('play').onclick = toggle
$('back').onclick = () => seek(frame-1)
$('forward').onclick = () => seek(frame+1)
const shortcuts = {
  Space:toggle, ArrowLeft:()=>seek(frame-1), ArrowRight:()=>seek(frame+1),
  ArrowUp:()=>cycle(-1), ArrowDown:()=>cycle(1),
  Home:()=>seek(0), End:()=>seek(clip.frames-1), KeyC:()=>seek(clip.contact),
  KeyR:()=>preset(angle), KeyS:()=>$('save').click()
}
document.onkeydown = e => {
  if (e.target.tagName==='SELECT' || e.ctrlKey || e.metaKey || e.altKey || !shortcuts[e.code]) return
  e.preventDefault()
  shortcuts[e.code]()
}
for (const select of document.querySelectorAll('select')) select.onchange = () => select.blur()
const defaultClip = library.find(c => c.group === 'Pressure') || library[0]
function openLink() {
  const [id,requested] = location.hash.slice(1).split('/')
  const c = library.find(c => c.id === id) || defaultClip
  if (!visible.includes(c)) {
    onlySaved = false
    gallery()
  }
  mode = id ? requested : 'pressure'
  if (!id) angle = 'Behind'
  setPlaying(false)
  select(c)
}
gallery()
window.onhashchange = openLink
openLink()
requestAnimationFrame(tick)
