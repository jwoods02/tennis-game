const $=id=>document.getElementById(id)
const colors={A:'#b4dbff',B:'#70ecd8',C:'#f4bb75',D:'#d4fb68',E:'#ffaaa1',M:'#e29bfd'}
export function elbow([shoulder,joint,wrist]) {
  return shoulder.clone().sub(joint).angleTo(wrist.clone().sub(joint))*180/Math.PI
}
const channels={
  speed:[' m/s',5,p=>p.speed],
  shaft:['°',15,p=>p.arms[1][2].clone().sub(p.arms[1][1]).angleTo(p.shaft)*180/Math.PI],
  face:['°',15,(p,sign)=>Math.asin(sign*p.face.clone().normalize().y)*180/Math.PI],
  left:['°',15,p=>elbow(p.arms[0])], right:['°',15,p=>elbow(p.arms[1])],
  hip:[' cm',10,p=>p.hip.y],
  leftAnkle:[' cm',5,p=>p.legs[0][1].y], rightAnkle:[' cm',5,p=>p.legs[1][1].y]
}

function measure(view,track,frame,read) {
  const t=frame-track.contact
  if (view.version==='M') {
    const pose=view.sample(t)
    if (pose.edge) return null
    const a=view.history(t-1), b=view.history(t+1)
    pose.speed=a && b ? a.distanceTo(b)*.3 : null
    return read(pose)
  }
  return read(view.joints(t===0 ? view.meta.frames : Math.round(view.meta.contact+t)))
}

export function chart(seek,link) {
  const plot=$('plot'), channel=$('signal')
  const canvas=plot.querySelector('canvas')
  const ctx=canvas.getContext('2d')
  let views=[], track, cursor=0, series=[], unit=''
  function move(frame) {
    cursor=frame
    if ($('inspection').hidden || !track) return
    plot.style.setProperty('--cursor',100*frame/(track.frames-1)+'%')
    for (const line of series) {
      const value=frame===track.contact ? line.hit : line.values[frame]
      line.label.textContent=line.name+' '+(value==null ? '—' : value.toFixed(unit==='°' ? 0 : 1)+unit)
    }
  }
  function draw() {
    if ($('inspection').hidden || !views.length) return
    const [suffix,step,read]=channels[channel.value]
    unit=suffix
    $('legend').replaceChildren()
    series=views.map(view=>{
      const label=document.createElement('span')
      const color=colors[view.version]
      label.style.setProperty('--tint',color)
      $('legend').append(label)
      const hit=view.version==='M' ? view.sample(0) : view.joints(view.meta.frames)
      const sign=hit.face.z>0 ? -1 : 1
      const at=i=>measure(view,track,i,p=>read(p,sign))
      const values=Array.from({length:track.frames},(_,i)=>at(i))
      return {values,hit:at(track.contact),label,color,name:view.version==='M' ? 'Source' : view.version}
    })
    const values=series.flatMap(s=>s.values).filter(Number.isFinite)
    const lo=channel.value==='hip' || unit==='°' ? step*Math.floor(Math.min(...values)/step) : 0
    const hi=Math.max(lo+step,step*Math.ceil(Math.max(...values)/step))
    $('range').textContent=lo+' – '+hi+unit
    const width=plot.clientWidth,height=plot.clientHeight, dpr=Math.min(2,devicePixelRatio)
    canvas.width=Math.round(width*dpr)
    canvas.height=Math.round(height*dpr)
    ctx.scale(dpr,dpr)
    const x=i=>width*i/(track.frames-1)
    const y=v=>height-3-(height-6)*(v-lo)/(hi-lo)
    ctx.fillStyle='#25363e'
    for (let i=0;i<=4;i++) ctx.fillRect(0,y(lo+(hi-lo)*i/4),width,1)
    ctx.fillStyle='#aaca56'
    ctx.fillRect(x(track.contact)-1,0,2,height)
    for (const {color,values} of series) {
      ctx.beginPath()
      ctx.strokeStyle=color
      ctx.lineWidth=1.8
      values.forEach((v,i)=>{if (v!==null) ctx.lineTo(x(i),y(v))})
      ctx.stroke()
    }
    move(cursor)
  }
  function scrub(e) {
    if (!track) return
    const rect=plot.getBoundingClientRect()
    const i=(e.clientX-rect.left)/rect.width*(track.frames-1)
    seek(Math.abs(i-track.contact)<.45 ? track.contact : Math.round(i))
  }
  plot.onpointerdown=e=>{
    plot.setPointerCapture(e.pointerId)
    scrub(e)
  }
  plot.onpointermove=e=>{ if (plot.hasPointerCapture(e.pointerId)) scrub(e) }
  channel.onchange=()=>{
    channel.blur()
    draw()
    link()
  }
  new ResizeObserver(draw).observe(plot)
  return {move,load(panels,base) {
    views=panels
    track=base
    draw()
  },show(active,signal) {
    if (Object.hasOwn(channels,signal)) channel.value=signal
    $('inspection').hidden=!active
    $('chart').ariaPressed=active
    draw()
  }}
}
