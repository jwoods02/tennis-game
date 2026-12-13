const $=id=>document.getElementById(id)
const names={A:'Before',D:'Playable',mixed:'Mixed · D',paced:'Court pace · D',both:'Both',
  firstFit:'First fit · E',footwork:'Footwork'}
const titles={paired:'Unreal rally',mixed:'Mixed rally',paced:'Court pace',footwork:'Footwork'}

export const recording=c=>c?.film || (c?.group==='Mixed rally' ? 'mixed' : undefined)
export const footwork=c=>c?.group==='Footwork'
export const stamp=c=>c.variants.D.time.toFixed(footwork(c) ? 2 : 1)+' s'

export function films(stop,current,inspect) {
  const {films,clips}=window.catalog
  const files=Object.keys(films)
  if (!files.length) return
  const dialog=$('film')
  const paired=files.filter(v=>v==='A' || v==='D')
  const marks=clips.filter(footwork)
  const footCut=films.firstFit && films.mixed && marks.length
  const lead=c=>Math.max(0,c.variants.D.time-.85)
  const extras=['mixed','paced'].filter(id=>films[id])
  const mainCut=paired.length>1 ? 'both' : paired[0] || extras[0]
  const videos={}
  const cuts={}
  const times={}
  let active=[],mode,animation,mark,highlights=[]
  const toggle=()=>setPlaying(active[0].paused)
  const duration=()=>Math.min(...active.map(v=>v.duration || Infinity))
  function jump(time) {
    for (const v of active) v.currentTime=Math.min(time,duration())
  }
  function setPlaying(value) {
    if (value && active[0].currentTime>=duration()) jump(0)
    for (const video of active) {
      if (value) video.play().catch(e=>{
        if (e.name!=='AbortError') $('filmTime').textContent='Open a film below'
      })
      else video.pause()
    }
    $('runFilm').querySelector('use').setAttribute('href',value ? '#pauseIcon' : '#playIcon')
    $('runFilm').ariaLabel=value ? 'Pause rally' : 'Play rally'
  }
  function show(which) {
    const playing=!active.length || !active[0].paused
    if (active.length) times[mode]=active[0].currentTime
    setPlaying(false)
    mode=titles[which] ? which : 'paired'
    const versions=which==='footwork' ? ['firstFit','mixed'] : which==='both' ? paired : [which]
    const both=versions.length===2
    active=versions.map(v=>videos[v])
    for (const [id,button] of Object.entries(cuts)) button.ariaPressed=id===which
    $('movies').classList.toggle('both',both)
    $('movies').classList.toggle('steps',mode==='footwork')
    dialog.classList.toggle('dual',both)
    for (const v of Object.values(videos)) {
      v.hidden=!active.includes(v)
      if (!v.hidden) v.preload='auto'
    }
    $('filmTitle').textContent=titles[mode]
    $('filmSeek').ariaLabel=titles[mode]+' time'
    highlights=clips.filter(c=>recording(c)===mode)
    $('filmShots').replaceChildren($('filmShots').firstElementChild,...highlights.map(shotButton))
    $('filmShots').hidden=!highlights.length || !current()
    $('filmMarks').hidden=mode!=='footwork'
    jump(times[mode] || 0)
    setPlaying(playing)
  }
  function cut(which) {
    const button=document.createElement('button')
    button.textContent=names[which]
    button.dataset.cut=which
    $('cuts').append(button)
    cuts[which]=button
    button.onclick=()=>show(which)
  }
  for (const version of files) {
    const video=document.createElement('video')
    video.muted=true
    video.preload='none'
    video.playsInline=true
    video.ariaLabel=names[version]
    video.dataset.version=version
    video.src=films[version]
    video.onclick=toggle
    video.onended=()=>{ if (active.includes(video)) setPlaying(false) }
    $('movies').append(video)
    videos[version]=video
    const link=document.createElement('a')
    link.href=films[version]
    link.target='_blank'
    link.textContent=names[version]+' ↗'
    $('files').append(link)
  }
  paired.forEach(cut)
  if (paired.length>1) cut('both')
  extras.forEach(cut)
  function selectMark(c) {
    mark=c
    for (const b of $('filmMarks').querySelectorAll('[data-mark]')) b.ariaCurrent=b.dataset.mark===mark.id
    $('inspectMark').textContent='Inspect '+stamp(mark)+' in 3D'
  }
  if (footCut) {
    cut('footwork')
    videos.firstFit.style.order='-1'
    for (const c of marks) {
      const button=document.createElement('button')
      button.textContent=stamp(c)
      button.title=c.label+' · play from '+lead(c).toFixed(2)+' s'
      button.dataset.mark=c.id
      button.onclick=()=>{
        selectMark(c)
        jump(lead(c))
        setPlaying(true)
      }
      $('inspectMark').before(button)
    }
    $('inspectMark').onclick=()=>{
      dialog.close()
      inspect(mark)
    }
  }
  function shotButton(c) {
    const button=document.createElement('button')
    button.textContent=stamp(c)+' · '+c.wing.slice(0,1)+'H'
    button.title=c.group+' · '+stamp(c)+' · '+c.stroke+' '+c.wing.toLowerCase()+' · '+c.feedback
    button.ariaLabel=button.title
    button.dataset.shot=c.id
    button.onclick=()=>{
      dialog.close()
      inspect(c)
    }
    return button
  }
  function sync() {
    if (!dialog.open) return
    const [main,second]=active
    if (Number.isFinite(main.duration)) {
      const time=main.currentTime
      $('filmSeek').max=duration()
      $('filmSeek').value=time
      $('filmTime').textContent=time.toFixed(2)+' s'
      if (second && !second.seeking && !main.seeking && Math.abs(second.currentTime-time)>.035 && time<=duration())
        second.currentTime=time
      for (const [i,c] of highlights.entries())
        $('filmShots').children[i+1].ariaCurrent=Math.abs(time-c.variants.D.time)<1
    }
    animation=requestAnimationFrame(sync)
  }
  $('watch').hidden=false
  $('watch').onclick=()=>{
    stop()
    const clip=current() || clips.find(c=>c.id===location.hash.slice(1).split('/')[0])
    if (footCut) {
      selectMark(footwork(clip) ? clip : marks[0])
      times.footwork=lead(mark)
      $('inspectMark').hidden=!current()
    }
    times.paired=clip?.group==='Rally' ? Math.max(0,(clip.variants.D || clip.variants.A).time-.95) : 0
    const source=footwork(clip) ? 'mixed' : recording(clip)
    for (const id of extras)
      times[id]=source!==id ? 0 : footwork(clip) ? lead(clip) : Math.max(0,clip.variants.D.time-.95)
    dialog.showModal()
    show(footwork(clip) && footCut ? 'footwork' : films[source] ? source : mainCut)
    sync()
  }
  dialog.onclose=()=>{
    cancelAnimationFrame(animation)
    setPlaying(false)
    active=[]
  }
  dialog.onkeydown=e=>{
    if (e.target.tagName==='SELECT') return
    if (e.code==='Space') {
      e.preventDefault()
      toggle()
    }
    if (['ArrowLeft','ArrowRight'].includes(e.code)) {
      e.preventDefault()
      setPlaying(false)
      jump(Math.max(0,active[0].currentTime+(e.code==='ArrowLeft' ? -1 : 1)/60))
    }
  }
  $('filmRate').onchange=()=>{
    for (const video of Object.values(videos)) video.playbackRate=+$('filmRate').value
    $('filmRate').blur()
  }
  $('runFilm').onclick=toggle
  $('filmSeek').oninput=()=>{
    setPlaying(false)
    jump(+$('filmSeek').value)
  }
}
