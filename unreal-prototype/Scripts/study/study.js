import { stage, angles } from './stage.js'
import { films, recording, footwork, stamp } from './films.js'
import { chart } from './chart.js'

const $=id=>document.getElementById(id)
const {clips,sources}=window.catalog
$('mixedTip').hidden=!clips.some(c=>recording(c)==='mixed')
$('pacedTip').hidden=!clips.some(c=>recording(c)==='paced')
$('footworkTip').hidden=!clips.some(footwork)
for (const el of document.querySelectorAll('.firstFit')) el.hidden=!clips.some(c=>c.variants.E)
const names={A:'Before',B:'Retargeted',C:'Fitted',D:'Playable',E:'First fit',M:'Source markers'}
const library=new Map(clips.map(c=>[c.id,c]))
const focus=['drive-1','drive-4','drive-34'].map(id=>library.get(id)).filter(Boolean)
const storageKey='baseline.study.saved'
const saved=new Set()
try {
  for (const id of JSON.parse(localStorage.getItem(storageKey) || '[]')) if (library.has(id)) saved.add(id)
} catch {}
const settings={follow:true,joints:false,path:false}
const graph=chart(seek,link)
const small=matchMedia('(max-width:960px)')
let clip,primary,visible=[],favorites=false,choice='AD',compare=true,versionList=[]
let frame=0,playing=false,loading=true,request=0,last=0,remainder=0,angle='Front'
let scene,previousView
const landmark=()=>footwork(clip) ? 'Mark' : clip.miss ? 'Swing' : 'Contact'

function element(parent,tag,text,cls) {
  const item=document.createElement(tag)
  item.textContent=text
  if (cls) item.className=cls
  parent.append(item)
  return item
}
function button(parent,text,action,cls) {
  const item=element(parent,'button',text,cls)
  item.onclick=action
  return item
}
function title(c) {
  if (footwork(c)) return 'Footwork · '+c.label.toLowerCase()
  const wing=c.wing.toLowerCase()
  if (c.group==='Pressure') return c.label+' '+wing
  if (c.group==='New feeds') return c.label
  if (c.group==='Power') return c.label+' · '+wing
  if (c.group==='Rally') return c.label+' · '+c.stroke.toLowerCase()+' '+wing
  if (recording(c)) return c.group+' · '+c.stroke.toLowerCase()+' '+wing
  if (c.group==='Wide balls') return 'Wide '+wing
  return c.stroke+' '+wing
}

function gallery() {
  const list=clips.filter(c=>!favorites || saved.has(c.id))
  $('all').lastElementChild.textContent=clips.length
  $('saved').lastElementChild.textContent=saved.size
  $('saved').ariaPressed=favorites
  $('all').ariaPressed=!favorites
  const root=$('clips')
  const open=new Set([...root.querySelectorAll('details[open]')].map(d=>d.dataset.group))
  root.replaceChildren()
  visible=[]
  if (!list.length) element(root,'p','Star a shot to save it here.')
  function entry(parent,c,label,style) {
    const item=button(parent,label,()=>{
      select(c)
      document.body.classList.remove('open')
    },style)
    if (style==='single featured') item.dataset.focus=c.id
    else item.dataset.id=c.id
    if (!visible.includes(c)) visible.push(c)
    item.classList.toggle('marked',saved.has(c.id))
    item.title=title(c)+' · '+(footwork(c) ? stamp(c) : c.miss || c.height+' · '+c.z+' cm')
    if (recording(c)) item.title+=' · '+c.label+' · '+stamp(c)
    item.ariaLabel=item.title
    return item
  }
  if (!favorites) {
    const group=element(root,'div','','group feature')
    element(group,'h2','Start here')
    const labels=['Middle forehand','Step-through backhand','Stretched forehand']
    for (const [i,c] of focus.entries()) {
      const item=entry(group,c,'','single featured')
      element(item,'span','0'+(i+1))
      item.append(labels[i],$('next').firstElementChild.cloneNode(true))
    }
  }
  for (const name of ['Footwork','Court pace','Mixed rally','New feeds','Pressure','Drives','Wide balls','Power','Rally']) {
    const group=list.filter(c=>c.group===name)
    if (!group.length) continue
    const varied=recording(group[0])
    const steps=footwork(group[0])
    const drill=name==='New feeds' || varied || steps
    const section=element(root,drill ? 'details' : 'div','','group')
    if (drill) {
      section.dataset.group=name
      element(section,'summary',name+(steps ? ' · E + D' : varied ? ' · D only' : '')+' · '+group.length)
      section.open=favorites || open.has(name)
    } else element(section,'h2',name)
    if (varied || steps) {
      for (const c of group) {
        const item=entry(section,c,'','single')
        element(item,'span',stamp(c),'stamp')
        item.append(steps ? c.label : c.stroke+' '+c.wing.slice(0,1)+'H')
        if (varied) element(item,'span',c.miss ? 'Miss' : c.feedback,'tag')
      }
      continue
    }
    if (drill || name==='Rally') {
      for (const c of group) {
        const item=entry(section,c,drill ? c.label : c.label+' · '+c.wing,'single')
        element(item,'span',drill ? c.wing.slice(0,1)+'H' : c.stroke,'tag')
      }
      continue
    }
    for (const wing of ['Forehand','Backhand']) {
      const side=group.filter(c=>c.wing===wing)
      if (!side.length) continue
      element(section,'h3',wing)
      for (const stroke of new Set(side.map(c=>c.stroke))) {
        const row=element(section,'div','','row '+name.toLowerCase())
        const heights=['Drives','Wide balls'].includes(name)
        if (heights) element(row,'span',stroke)
        for (const c of side.filter(t=>t.stroke===stroke)) {
          const item=entry(row,c,c.label)
          if (heights) item.style.gridColumn=2+['Low','Middle','High'].indexOf(c.height)
        }
      }
    }
  }
}
function highlight() {
  $('save').ariaPressed=saved.has(clip.id)
  for (const item of $('clips').querySelectorAll('button')) {
    const active=(item.dataset.id || item.dataset.focus)===clip.id
    item.ariaCurrent=active
    if (!active || focus.includes(clip) && !favorites && !item.dataset.focus) continue
    if (item.closest('details')) item.closest('details').open=true
    const area=$('clips').getBoundingClientRect(), b=item.getBoundingClientRect()
    if (b.top<area.top || b.bottom>area.bottom) item.scrollIntoView({block:'nearest'})
  }
  $('next').disabled=$('previous').disabled=visible.length<2
}
function cycle(delta) {
  if (!visible.length) return
  const i=visible.indexOf(clip)
  select(visible[(i+delta+visible.length)%visible.length])
}
function filter(value) {
  favorites=value
  gallery()
  if (!visible.includes(clip) && visible.length) select(visible[0])
  else highlight()
}
$('saved').onclick=()=>filter(true)
$('all').onclick=()=>filter(false)
$('save').onclick=()=>{
  if (saved.has(clip.id)) saved.delete(clip.id)
  else saved.add(clip.id)
  try { localStorage.setItem(storageKey, JSON.stringify([...saved])) } catch {}
  const position=$('clips').scrollTop
  gallery()
  $('clips').scrollTop=position
  highlight()
}
$('previous').onclick=()=>cycle(-1)
$('next').onclick=()=>cycle(1)
$('drawer').onclick=()=>document.body.classList.toggle(small.matches ? 'open' : 'narrow')
$('scrim').onclick=()=>document.body.classList.remove('open')
$('focus').onclick=()=>document.body.classList.toggle('focus')
$('help').onclick=$('tips').onclick=()=>{
  setPlaying(false)
  $('guide').showModal()
}
for (const b of document.querySelectorAll('[data-close]')) b.onclick=()=>b.closest('dialog').close()

const loadingTakes=new Map()
const recent=new Set()
function take(key) {
  const cache=window.studyTakes
  if (cache[key]) return Promise.resolve(cache[key])
  if (loadingTakes.has(key)) return loadingTakes.get(key)
  const task=new Promise((resolve,reject)=>{
    const script=element(document.body,'script','')
    script.onload=()=>{
      script.remove()
      if (!cache[key]) return reject(new Error('Missing '+key))
      recent.add(key)
      resolve(cache[key])
      if (recent.size>7) {
        const first=recent.values().next().value
        recent.delete(first)
        delete cache[first]
      }
    }
    script.onerror=()=>{
      script.remove()
      reject(new Error('Cannot open '+key))
    }
    script.src='takes/'+key+'.js'
  }).finally(()=>loadingTakes.delete(key))
  loadingTakes.set(key,task)
  return task
}
function panel(version,index,available,source) {
  const pane=element($('panes'),'div','','pane')
  pane.dataset.version=version
  const canvas=element(pane,'canvas','','overlay')
  const badge=element(pane,'label','','badge')
  if (version!=='M') element(badge,'span',version,'code')
  badge.append(names[version])
  if (available.length>1) {
    badge.append($('next').firstElementChild.cloneNode(true))
    const menu=element(badge,'select','')
    menu.ariaLabel=versionList.length===1 ? 'Version' : index===0 ? 'Left version' : 'Right version'
    for (const v of available) menu.add(new Option((v==='M' ? '' : v+' · ')+names[v],v))
    menu.value=version
    menu.onchange=()=>{
      const next=versionList.slice()
      const twin=next.indexOf(menu.value)
      if (twin!==-1) next[twin]=version
      next[index]=menu.value
      choice=next.length>1 ? next.join('') : (menu.value==='A' ? 'D' : 'A')+menu.value
      select(clip,frame)
    }
  }
  const metric=element(pane,'div','','readout')
  const held=element(pane,'div','','held')
  held.hidden=true
  return {version,canvas,metric,held,id:source,meta:version==='M' ? sources[source] : clip.variants[version]}
}

function link() {
  if (!clip) return
  const analysis=!$('inspection').hidden
  const filters=(settings.joints?'J':'')+(settings.path?'T':'')+(!settings.follow?'L':'')+(analysis?'G':'')
  const parts=[clip.id,versionList.join('')]
  if (footwork(clip) || frame!==primary.contact || angle!=='Front' || filters)
    parts.push(frame!==primary.contact ? 'f'+frame : footwork(clip) ? 'mark' : 'hit',angle)
  if (filters) parts.push(filters)
  if (analysis) parts.push($('signal').value)
  const hash='#'+parts.join('/')
  if (location.hash!==hash) {
    try { history.replaceState(null,'',hash) } catch {}
  }
}
async function select(c,initial,fromLink=false) {
  const token=++request
  loading=true
  $('stage').ariaBusy=true
  scene.hold()
  if (!fromLink && footwork(c)!==footwork(clip)) {
    if (footwork(c)) {
      previousView={angle,choice,compare}
      angle='Feet'
      choice='ED'
      compare=true
    } else {
      angle=previousView?.angle ?? 'Front'
      choice=previousView?.choice ?? 'AD'
      compare=previousView?.compare ?? true
    }
    scene.preset(angle)
  }
  clip=c
  primary=c.variants.D || Object.values(c.variants)[0]
  frame=initial ?? (playing ? 0 : primary.contact)
  const fallback=primary.source || Object.values(c.variants).find(v=>v.source)?.source
  const available=Object.keys(c.variants)
  if (fallback && !recording(c)) available.push('M')
  const right=available.includes(choice[1]) ? choice[1] : available.at(-1)
  const left=available.includes(choice[0]) && choice[0]!==right ? choice[0] : available.find(v=>v!==right)
  const paired=compare && left && (left!=='M' || choice.includes('M'))
  versionList=paired ? [left,right] : [right]
  const selected=versionList.filter(v=>c.variants[v]?.source)
  const source=c.variants[selected.at(-1)]?.source || (versionList.includes('M') && fallback)
  $('compare').ariaPressed=versionList.length===2
  $('compare').disabled=!left
  $('compare').title=recording(c) ? c.group+' · D only' : 'Toggle side by side (V)'
  $('panes').replaceChildren()
  const panels=versionList.map((v,i)=>panel(v,i,available,source))
  $('title').textContent=title(clip)
  $('meta').replaceChildren()
  const details=footwork(c) ? ['Mixed rally','Point '+c.point,stamp(c)] : recording(c) ? [
    c.label, stamp(c), c.miss ? 'Miss · '+c.miss : c.feedback,
    c.miss ? '' : c.z+' cm', c.miss ? '' : c.speed+' km/h',
    Math.round(c.charge)+'% charge', primary.step ? 'Step through' : ''
  ] : [
    c.group==='New feeds' ? c.stroke+' '+c.wing.toLowerCase() : ['Drives','Rally'].includes(c.group) ? '' : c.stroke,
    c.miss ? 'Miss' : c.height+' · '+c.z+' cm', Math.round(c.charge)+'% charge',
    c.group==='New feeds' && Math.abs(c.error)>50 ? Math.abs(c.error)+' ms '+(c.error>0 ? 'late' : 'early') : '',
    primary.step ? 'Step through' : ''
  ]
  for (const label of details.filter(Boolean)) element($('meta'),'span',label)
  $('impact').lastChild.textContent=landmark()
  $('impact').title=footwork(c) ? 'Jump to '+stamp(c)+' (C)' : c.miss ? 'Jump to the swing (C)' : 'Jump to the logged hit (C)'
  $('loop').options[0].textContent=footwork(c) ? 'Full clip' : 'Full shot'
  $('loop').options[1].textContent=footwork(c) ? 'Around mark' : c.miss ? 'Swing only' : 'Around hit'
  $('source').replaceChildren()
  if (selected.length===2 && c.variants[left].source!==source) {
    element($('source'),'b','Capture '+selected.map(v=>v+' · '+c.variants[v].source).join('   /   '))
    element($('source'),'span','','blend')
  } else if (source) {
    const {frames,hz,strike}=sources[source]
    element($('source'),'b','Capture '+source)
    $('source').append('   ·   −'+Math.round(1000*strike/hz)+' to +'+Math.round(1000*(frames-1-strike)/hz)+' ms   ·   100 Hz')
    element($('source'),'span','','blend')
  } else $('source').textContent=footwork(c) ? 'Same rally clock   ·   Unreal   ·   60 fps' : 'Procedural stroke   ·   Unreal   ·   60 fps'
  $('seek').max=primary.frames-1
  highlight()
  ruler()
  link()
  $('status').textContent='Loading player…'
  const timer=setTimeout(()=>{if (request===token) $('status').hidden=false},200)
  try {
    await Promise.all(panels.map(async p=>{
      if (p.version!=='M') p.data=await take(clip.id+'-'+p.version)
    }))
    if (token!==request) return
    scene.load(panels,c.wing || 'Forehand')
    graph.load(panels,primary)
    loading=false
    remainder=0
    last=performance.now()
    update(frame)
    $('stage').ariaBusy=false
    $('status').hidden=true
  } catch (e) {
    if (token!==request) return
    setPlaying(false)
    $('status').textContent='This shot could not load. Choose it again to retry.'
    $('status').hidden=false
    console.error(e)
  } finally { clearTimeout(timer) }
}
$('compare').onclick=()=>{
  compare=versionList.length===1
  if (compare && !clip.variants.A && primary.source) choice=versionList[0]==='D' ? 'MD' : 'DM'
  else if (!compare) choice=versionList.join('')
  select(clip,frame)
}
for (const tool of Object.keys(settings)) {
  $(tool).onclick=()=>{
    settings[tool]=!settings[tool]
    $(tool).ariaPressed=settings[tool]
    scene.render()
    link()
  }
}
$('chart').onclick=()=>{
  graph.show($('inspection').hidden)
  link()
}
for (const [i,name] of Object.keys(angles).entries()) {
  const b=button($('views'),name,()=>{
    angle=name
    scene.preset(name)
    link()
  })
  b.title=name+' camera ('+(i+1)+')'
}

function ruler() {
  if (!primary) return
  const n=primary.frames-1
  const width=$('ruler').clientWidth
  const scale=100/n
  $('ruler').style.setProperty('--at',primary.contact*scale+'%')
  $('ticks').style.background='repeating-linear-gradient(90deg,#465962 0 1px,transparent 1px '+(5*scale)+'%)'
  $('moments').replaceChildren()
  const spacing=width/n
  const interval=spacing*15>=68 ? 15 : spacing*30>=63 ? 30 : 60
  for (let t=-120;t<=120;t+=interval) {
    const target=primary.contact+t
    if (target*spacing<24 || (n-target)*spacing<24) continue
    const label=t ? (t>0 ? '+' : '−')+Math.round(Math.abs(t)*1000/60) : landmark()
    const tick=button($('moments'),label,()=>seek(t ? Math.round(target) : target),t ? '' : 'hit')
    tick.style.left=target*scale+'%'
    tick.title=t ? label+' ms, nearest frame' : $('impact').title
  }
}
new ResizeObserver(ruler).observe($('ruler'))

function update(next) {
  frame=Math.min(primary.frames-1,Math.max(0,next))
  const delta=frame-primary.contact
  $('seek').value=frame
  $('ruler').style.setProperty('--now',100*frame/(primary.frames-1)+'%')
  $('offset').textContent=delta ? (delta>0 ? '+' : '−')+Math.round(Math.abs(delta)*1000/60)+' ms' : '0 ms'
  $('frame').textContent=footwork(clip) ? (primary.time+delta/60).toFixed(2)+' s' :
    !Number.isInteger(frame) ? 'Interpolated' : 'Frame '+(frame+1)+' / '+primary.frames
  $('seek').ariaValueText=$('frame').textContent+', '+$('offset').textContent
  scene.render(delta)
  graph.move(frame)
}
function setPlaying(value) {
  playing=value
  $('play').ariaLabel=value ? 'Pause' : 'Play'
  $('play').querySelector('use').setAttribute('href',value ? '#pauseIcon' : '#playIcon')
  remainder=0
  last=performance.now()
  if (!playing) link()
}
function toggle() {
  if (!playing && frame>=primary.frames-1) update(0)
  setPlaying(!playing)
}
function seek(next) {
  setPlaying(false)
  update(next)
  link()
}
function step(n) {
  seek((n>0 ? Math.floor(frame) : Math.ceil(frame))+n)
}
function tick(now) {
  if (playing && !loading && !document.hidden) {
    remainder+=Math.max(0,Math.min(now-last,180))*.06*Number($('rate').value)
    const count=Math.floor(remainder)
    remainder-=count
    const hit=$('loop').value==='hit'
    const first=hit ? Math.max(0,Math.ceil(primary.contact-15)) : 0
    const end=hit ? Math.min(primary.frames,Math.floor(primary.contact+15)+1) : primary.frames
    if (count>0) {
      const target=Math.floor(frame)+count
      if (target>=end && $('loop').value==='list' && visible.length>1) cycle(1)
      else update(target<first || target>=end ? first : target)
    }
  }
  last=now
  requestAnimationFrame(tick)
}
$('seek').oninput=()=>{
  const next=+$('seek').value
  seek(Math.abs(next-primary.contact)<.45 ? primary.contact : Math.round(next))
}
$('back').onclick=()=>step(-1)
$('forward').onclick=()=>step(1)
$('play').onclick=toggle
$('impact').onclick=()=>seek(primary.contact)
for (const select of [$('rate'),$('loop')]) select.onchange=()=>select.blur()
document.onkeydown=e=>{
  if (!scene || document.querySelector('dialog[open]') || e.ctrlKey || e.metaKey || e.altKey || e.target.tagName==='SELECT') return
  const delta=e.shiftKey ? 5 : 1
  const actions={
    Space:toggle, ArrowLeft:()=>step(-delta), ArrowRight:()=>step(delta),
    ArrowUp:()=>cycle(-1), ArrowDown:()=>cycle(1),
    Home:()=>seek(0), End:()=>seek(primary.frames-1),
    KeyC:()=>$('impact').click(), KeyR:()=>$('reset').click(), KeyT:()=>$('path').click(),
    KeyS:()=>$('save').click(), KeyV:()=>$('compare').click(), KeyJ:()=>$('joints').click(),
    KeyG:()=>$('chart').click(),
    KeyF:()=>$('follow').click(), KeyX:()=>$('focus').click(), Slash:()=>$('help').click(),
    Escape:()=>document.body.classList.remove('open','focus')
  }
  const action=actions[e.code] || (/^Digit[1-6]$/.test(e.code) ? ()=>$('views').children[+e.key-1]?.click() : null)
  if (action) {
    e.preventDefault()
    action()
  }
}
function openLink() {
  const [id,versions,at,view,filters='',channel='speed']=location.hash.slice(1).split('/')
  const shot=library.get(id) || focus[0] || clips[0]
  if (favorites && !saved.has(shot.id)) filter(false)
  setPlaying(false)
  previousView=null
  const codes=!recording(shot) && /^[ABCDEM]{1,2}$/.test(versions) ? versions : footwork(shot) ? 'ED' : 'AD'
  compare=codes.length===2
  choice=compare ? codes : (codes==='A' ? 'D' : 'A')+codes
  settings.follow=!filters.includes('L')
  settings.joints=filters.includes('J')
  settings.path=filters.includes('T')
  graph.show(filters.includes('G'),channel)
  for (const tool of Object.keys(settings)) $(tool).ariaPressed=settings[tool]
  angle=Object.hasOwn(angles,view) ? view : footwork(shot) ? 'Feet' : 'Front'
  scene.preset(angle)
  select(shot,/^f\d+$/.test(at) ? +at.slice(1) : undefined,true)
}

films(()=>setPlaying(false),()=>clip,c=>{
  if (favorites && !saved.has(c.id)) filter(false)
  select(c)
  document.body.classList.remove('open')
})
try {
  scene=stage(settings)
  gallery()
  window.onhashchange=openLink
  openLink()
  requestAnimationFrame(tick)
} catch (e) {
  document.body.classList.add('noWebGL')
  $('status').textContent='The 3D player needs WebGL 2. Try a browser with graphics acceleration.'
  if (!$('watch').hidden) button($('status'),'Watch rally',()=>$('watch').click(),'outlined')
  console.error(e)
}
