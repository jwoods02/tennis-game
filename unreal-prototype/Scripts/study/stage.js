import * as THREE from 'three'
import { buildAthlete } from '../mesh.js'
import { court } from './court.js'
import { rig, track } from './markers.js'
import { elbow } from './chart.js'

const { Vector3:V, MathUtils:{clamp,degToRad} } = THREE
export const angles = {
  Front:[-14,10], Side:[90,8], Behind:[180,13], Low:[18,-8], Grip:[28,18], Feet:[32,20]
}

function player(data,meta,athlete,version) {
  const values = new Float32Array(Uint8Array.from(atob(data[1]), c=>c.charCodeAt(0)).buffer)
  const at = time => time===0 ? meta.frames : clamp(Math.round(meta.contact+time),0,meta.frames-1)
  const vec = (frame,index) => {
    const i = frame*50+index
    return new V(values[i+1], values[i+2], -values[i])
  }
  function center(frame) {
    const i=Math.floor(frame)
    return vec(i,24).lerp(vec(Math.min(meta.frames-1,i+1),24),frame-i)
  }
  function joints(frame) {
    const list = start => [0,3,6,9].map(j=>vec(frame,start+j))
    const k=frame===meta.frames ? meta.contact : frame
    const a=Math.max(0,k-1), b=Math.min(meta.frames-1,k+1)
    const speed=center(a).distanceTo(center(b))*.6/(b-a)
    return {arms:[list(0),list(12)], strings:vec(frame,24), shaft:vec(frame,27), face:vec(frame,30),
      legs:[[vec(frame,33),vec(frame,36)],[vec(frame,39),vec(frame,42)]],hip:vec(frame,47),
      sample:values[frame*50+45], weight:values[frame*50+46], speed}
  }
  function sample(time) {
    const frame = at(time)
    const pose = athlete.setFrame(data[0],frame)
    if (version === 'B') delete pose.ball
    return {...joints(frame), ...pose}
  }
  return {sample, joints, history:time=>vec(at(time),24)}
}

function bounds({hip,legs,arms,strings,shaft,face}) {
  const head=new V().lerpVectors(arms[0][0],arms[1][0],.5).add(new V(0,30,0))
  const width=new V().crossVectors(shaft,face)
  const extent=(axis,r)=>[strings.clone().addScaledVector(axis,r),strings.clone().addScaledVector(axis,-r)]
  const feet=legs.flatMap(([k,a])=>[k,a,a.clone().add(new V(0,-13,-12))])
  return {hip, feet, body:[head, ...feet, ...arms.flat(), ...extent(shaft,17), ...extent(width,14)]}
}

function framing(frames,anchor,feet,locked,yaw,pitch,camera) {
  const y=Math.tan(degToRad(camera.fov/2)), x=y*camera.aspect
  const eye=new V().setFromSphericalCoords(1,Math.PI/2-pitch,Math.PI-yaw)
  const right=new V(-Math.cos(yaw),0,-Math.sin(yaw))
  const up=new V().crossVectors(eye,right)
  let l=0,r=0,b=0,t=0
  const origin=new V(),delta=new V()
  for (const pose of frames) {
    origin.copy(locked ? anchor : pose.hip)
    origin.y=feet ? 35 : 92
    for (const point of feet ? pose.feet : pose.body) {
      delta.subVectors(point,origin)
      const a=delta.dot(right), u=delta.dot(up), z=delta.dot(eye)
      l=Math.max(l,-a+z*x)
      r=Math.max(r,a+z*x)
      b=Math.max(b,-u+z*y)
      t=Math.max(t,u+z*y)
    }
  }
  // Use one frustum for the entire pair so an arm or foot can never drive a zoom during a swing.
  const dx=(r-l)*.5, dy=clamp((t-b)*.5,-8,8)
  const minSpan=feet ? 114 : 234
  const distance=Math.max(minSpan/(2*y),((r+l)*.5+8)/(.92*x),(Math.max(t-dy,b+dy)+5)/(.88*y))
  return {offset:right.multiplyScalar(dx).addScaledVector(up,dy),distance}
}

function drawOverlay(view,camera,pose,time,settings) {
  const canvas=view.canvas
  const w=canvas.clientWidth, h=canvas.clientHeight
  const dpr=Math.min(2,devicePixelRatio)
  if (canvas.width!==Math.round(w*dpr) || canvas.height!==Math.round(h*dpr)) {
    canvas.width=Math.round(w*dpr)
    canvas.height=Math.round(h*dpr)
  }
  const ctx=canvas.getContext('2d')
  ctx.setTransform(dpr,0,0,dpr,0,0)
  ctx.clearRect(0,0,w,h)
  function point(v) {
    const p=v.clone().project(camera)
    return [(1+p.x)*w/2,(1-p.y)*h/2]
  }
  function line(a,b,color,width=1.8) {
    ctx.beginPath()
    ctx.strokeStyle=color
    ctx.lineCap='round'
    ctx.lineWidth=width
    ctx.moveTo(...point(a))
    ctx.lineTo(...point(b))
    ctx.stroke()
  }
  function dot(v,r,color) {
    ctx.beginPath()
    ctx.fillStyle=color
    ctx.arc(...point(v),r,0,Math.PI*2)
    ctx.fill()
  }
  if (settings.path) {
    let last=pose.strings
    for (let i=1;i<=12;i++) {
      const prev=view.history(time-i)
      if (!prev) break
      ctx.globalAlpha=1-i/14
      line(prev,last,'#132738b0',4)
      line(prev,last,'#e5ff77')
      dot(prev,2.25,'#ffffdf')
      last=prev
    }
    ctx.globalAlpha=1
    dot(pose.strings,4,'#e5ff77')
  }
  if (settings.joints) {
    for (const [i,limb] of [...pose.arms,...pose.legs].entries()) {
      const color=i%2 ? '#d8fc61' : '#8ee9ff'
      for (let j=1;j<limb.length;j++) {
        line(limb[j-1],limb[j],'#16242b9c',4)
        line(limb[j-1],limb[j],color)
      }
      for (const p of limb) {
        dot(p,4.9,'#0d1c27dc')
        dot(p,3.2,color)
      }
    }
    line(pose.arms[0][0],pose.arms[1][0],'#fff9')
  }
}

export function stage(settings) {
  const canvas=document.getElementById('court')
  const renderer=new THREE.WebGLRenderer({canvas,antialias:true})
  renderer.shadowMap.enabled=true
  renderer.shadowMap.type=THREE.PCFShadowMap
  renderer.setScissorTest(true)
  const scene=new THREE.Scene()
  const camera=new THREE.PerspectiveCamera(29,1,1.5,6800)
  const light=court(scene)
  const marker=rig(scene)
  const group=new THREE.Group()
  scene.add(group)
  const athlete=buildAthlete(THREE,group)
  let views=[], anchor, handed=1, time=0, angle='Front', yaw=0, pitch=0, zoom=1, panX=0, panY=0
  let ready=false, frames=[], fitted='', fit
  const panes=document.getElementById('panes')

  function load(panels,wing) {
    views=panels
    const next=wing==='Forehand' ? 1 : -1
    if (next!==handed) yaw=-yaw
    handed=next
    anchor=new V(0,0,1250)
    for (const view of views) {
      if (view.version==='M') continue
      Object.assign(view,player(view.data,view.meta,athlete,view.version))
      anchor=view.joints(view.meta.frames).hip.clone()
      anchor.y=0
    }
    for (const view of views) {
      if (view.version!=='M') continue
      const source=track(view.meta)
      view.sample=t=>source.sample(t,anchor)
      view.joints=i=>view.sample((i-view.meta.strike)*60/view.meta.hz)
      view.history=t=>{
        const p=view.sample(t)
        return p.edge ? null : p.strings
      }
    }
    frames=views.flatMap(v=>Array.from({length:v.meta.frames},(_,i)=>bounds(v.joints(i))))
    fitted=''
    ready=true
  }

  function render(t=time) {
    if (!ready) return
    time=t
    const stacked=views.length===2 && canvas.clientWidth<1.07*canvas.clientHeight
    panes.classList.toggle('stacked',stacked)
    const w=canvas.clientWidth/(stacked ? 1 : views.length)
    const h=canvas.clientHeight/(stacked ? views.length : 1)
    camera.aspect=w/h
    camera.updateProjectionMatrix()
    const feet=angle==='Feet', grip=angle==='Grip'
    const locked=!settings.follow && !grip
    const key=[w,h,yaw,pitch,locked,angle].join('/')
    if (key!==fitted) {
      fit=grip ? {offset:new V(),distance:Math.max(86,112/camera.aspect)/(2*Math.tan(degToRad(camera.fov/2)))}
        : framing(frames,anchor,feet,locked,yaw,pitch,camera)
      fitted=key
    }
    const distance=fit.distance/zoom
    const blends=[]
    for (const [i,view] of views.entries()) {
      const pose=view.sample(time)
      const source=view.version==='M'
      marker.root.visible=source
      group.visible=!source
      if (source) marker.pose(pose)
      const center=locked ? anchor.clone() : pose.hip.clone()
      center.y=feet ? 35 : 92
      center.add(fit.offset)
      if (grip) center.lerpVectors(pose.arms[1][2],pose.strings,.38)
      center.x+=panX*Math.cos(yaw)
      center.z+=panX*Math.sin(yaw)
      center.y+=panY
      camera.position.setFromSphericalCoords(distance,Math.PI/2-pitch,Math.PI-yaw).add(center)
      camera.position.y=Math.max(5,camera.position.y)
      camera.lookAt(center)
      light(camera,pose)
      const x=stacked ? 0 : i*w, y=stacked ? (views.length-i-1)*h : 0
      renderer.setViewport(x,y,w,h)
      renderer.setScissor(x,y,w,h)
      renderer.render(scene,camera)
      view.held.hidden=!pose.edge
      view.held.textContent=pose.edge || ''
      if (view.meta.source) blends.push(view.version+' '+Math.round(100*pose.weight)+'%')
      if (feet) {
        const [l,r]=pose.legs.map(([,ankle])=>Math.round(ankle.y))
        view.metric.textContent='Ankles   L '+l+'   ·   R '+r+' cm'
      } else if (settings.joints) {
        const [l,r]=pose.arms.map(arm=>Math.round(elbow(arm)))
        view.metric.textContent='Elbows   L '+l+'°   ·   R '+r+'°'
      } else if (source) {
        view.metric.textContent=view.id+'   ·   '+Math.round(pose.sample*1000/view.meta.hz)+' ms'
      } else {
        const hips='Hips '+Math.round(pose.hip.y)+' cm'
        const speed='Racket '+pose.speed.toFixed(1)+' m/s'
        view.metric.textContent=w>390 ? hips+'   ·   '+speed : grip ? speed : hips
      }
      view.canvas.hidden=!(settings.path || settings.joints)
      if (!view.canvas.hidden) drawOverlay(view,camera,pose,time,settings)
    }
    const blend=document.querySelector('.blend')
    if (blend) blend.textContent=blends.length ? 'Blend   '+blends.join('   ·   ') : ''
  }
  function preset(name) {
    angle=name
    const [horizontal,vertical]=angles[name]
    yaw=degToRad(horizontal*handed)
    pitch=degToRad(vertical)
    panX=panY=0
    zoom=1
    for (const b of document.querySelectorAll('#views button')) b.ariaPressed=b.textContent===angle
    render()
  }
  function scale(factor) {
    zoom=clamp(zoom*factor,.45,4)
    render()
  }
  document.getElementById('zoomIn').onclick=()=>scale(1.22)
  document.getElementById('zoomOut').onclick=()=>scale(1/1.22)
  document.getElementById('reset').onclick=()=>preset(angle)
  canvas.onwheel=e=>{
    e.preventDefault()
    scale(Math.exp(-e.deltaY*.002))
  }
  let drag
  canvas.onpointerdown=e=>{
    canvas.setPointerCapture(e.pointerId)
    drag={x:e.clientX,y:e.clientY,yaw,pitch,panX,panY,moved:false}
  }
  canvas.onpointermove=e=>{
    if (!drag) return
    const x=e.clientX-drag.x,y=e.clientY-drag.y
    if (!drag.moved && Math.hypot(x,y)<3) return
    drag.moved=true
    if (e.shiftKey) {
      const factor=(angle==='Grip' ? 115 : 245)/canvas.clientHeight/zoom
      panX=drag.panX+x*factor
      panY=drag.panY+y*factor
    } else {
      yaw=drag.yaw+x*.0075
      pitch=clamp(drag.pitch+y*.006,-.32,1.5)
      for (const b of document.querySelectorAll('#views button')) b.ariaPressed=false
    }
    render()
  }
  canvas.onpointerup=()=>{
    if (drag && !drag.moved) document.getElementById('play').click()
    drag=null
  }
  canvas.onpointercancel=()=>drag=null
  new ResizeObserver(()=>{
    renderer.setPixelRatio(Math.min(devicePixelRatio,2))
    renderer.setSize(canvas.clientWidth,canvas.clientHeight,false)
    render()
  }).observe(canvas)
  window.addEventListener('pagehide',e=>{
    if (e.persisted) return
    ready=false
    athlete.dispose()
    renderer.dispose()
  })
  return {load, preset, render, hold:()=>{ ready=false }}
}
