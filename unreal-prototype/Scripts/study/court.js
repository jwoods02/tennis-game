import * as THREE from 'three'

function texture(size, paint) {
  const canvas = document.createElement('canvas')
  canvas.width = canvas.height = size
  paint(canvas.getContext('2d'),size)
  const map = new THREE.CanvasTexture(canvas)
  map.colorSpace = THREE.SRGBColorSpace
  map.wrapS = map.wrapT = THREE.RepeatWrapping
  map.anisotropy = 4
  return map
}

export function court(scene) {
  scene.background = new THREE.Color(0xdcebef)
  scene.fog = new THREE.FogExp2(0xd6e9ec, .00039)
  scene.add(new THREE.HemisphereLight(0xfffbfa, 0xb6d4ef, 1.8))
  const sun = new THREE.DirectionalLight(0xfff1da, 2.24)
  sun.castShadow = true
  sun.shadow.mapSize.set(1536,1536)
  Object.assign(sun.shadow.camera, {left:-255, right:255, top:255, bottom:-255, far:1600})
  sun.shadow.bias = -.00015
  sun.shadow.normalBias = .23
  scene.add(sun,sun.target)

  const cube = new THREE.BoxGeometry()
  function box(color,x,y,z,w,h,d,map) {
    const model = new THREE.Mesh(cube,new THREE.MeshStandardMaterial({color,map:map || null}))
    model.position.set(x,y,z)
    model.scale.set(w,h,d)
    model.receiveShadow = true
    scene.add(model)
    return model
  }
  const grit = texture(256,(c,n)=>{
    c.fillStyle = '#fff'
    c.fillRect(0,0,n,n)
    c.fillStyle = '#0001'
    for (let i=0;i<22000;i++) c.fillRect(Math.random()*n,Math.random()*n,1,1)
  })
  for (const [color,y,w,d] of [[0x347b73,-1.3,2800,4200],[0x336fa8,-1,1097,2377]]) {
    const map = grit.clone()
    map.repeat.set(w/175,d/175)
    box(color,0,y,0,w,2,d,map)
  }
  const white = 0xf9f8ef
  const screens = []
  const fence = texture(512,(c,n)=>{
    const gradient = c.createLinearGradient(0,0,0,n)
    gradient.addColorStop(0,'#b7bec3')
    gradient.addColorStop(.025,'#f9fbff')
    gradient.addColorStop(.73,'#f1f3f5')
    gradient.addColorStop(1,'#c7ccd1')
    c.fillStyle = gradient
    c.fillRect(0,0,n,n)
    c.fillStyle = '#0002'
    for (let i=0;i<n;i+=3) c.fillRect(i,0,1,n)
  })
  const edge = new THREE.PlaneGeometry()
  for (const s of [-1,1]) {
    box(white,0,.07,s*1188.5,1102,.17,9)
    box(white,0,.07,s*1175,5,.17,27)
    box(white,0,.07,s*640,823,.17,5)
    for (const x of [411.5,548.5]) box(white,x*s,.07,0,5,.17,2377)
    for (const horizontal of [true,false]) {
      const boundary = new THREE.Group()
      scene.add(boundary)
      boundary.position.set(horizontal ? 0 : s*1250,0,horizontal ? s*1990 : 0)
      boundary.rotation.y = horizontal ? 0 : Math.PI/2
      const width = horizontal ? 2500 : 3980
      const count = horizontal ? 8 : 12
      const map = fence.clone()
      map.repeat.set(count,1)
      const screen = new THREE.Mesh(edge,new THREE.MeshStandardMaterial({color:0x143b3b,map,side:THREE.DoubleSide}))
      screen.scale.set(width,346,1)
      screen.position.y = 173
      boundary.add(screen)
      for (let i=0;i<=count;i++) {
        const post = box(0x133331,width*(i/count-.5),181,0,7,362,11)
        boundary.add(post)
      }
      screens.push({boundary,s,horizontal})
    }
    box(0x142f36,s*503,55,0,9,110,9)
  }
  box(white,0,.07,0,5,.17,1280)
  const mesh = texture(24,c=>{
    c.fillStyle = '#fff'
    c.fillRect(0,0,5,24)
    c.fillRect(0,0,24,5)
  })
  mesh.repeat.set(201,18)
  const net = box(0x263740,0,46,0,1006,92,1,mesh)
  net.material.transparent = true
  net.material.opacity = .72
  box(white,0,92,0,1006,5,1.5)
  const ball = new THREE.Mesh(new THREE.SphereGeometry(3.35,32,16),
    new THREE.MeshStandardMaterial({color:0xe4ff22,emissive:0x383500}))
  ball.castShadow = true
  scene.add(ball)
  const shade = texture(128,(c,n)=>{
    const r=n/2
    const g=c.createRadialGradient(r,r,0,r,r,r)
    g.addColorStop(0,'#000d')
    g.addColorStop(.45,'#0009')
    g.addColorStop(1,'#0000')
    c.fillStyle = g
    c.fillRect(0,0,n,n)
  })
  const contact = [0,1].map(()=>{
    const o=new THREE.Mesh(edge, new THREE.MeshBasicMaterial({map:shade,transparent:true,depthWrite:false}))
    o.rotation.x = -Math.PI/2
    o.scale.set(33,50,1)
    scene.add(o)
    return o
  })
  return (camera,pose)=>{
    ball.visible = !!pose.ball
    if (pose.ball) ball.position.copy(pose.ball)
    const {x,z} = pose.hip
    sun.target.position.set(x,0,z)
    sun.position.set(x-325,680,z-240)
    for (const {boundary,s,horizontal} of screens)
      boundary.visible = horizontal ? camera.position.z*s < 1980 : camera.position.x*s < 1240
    contact.forEach((o,i)=>{
      const [,ankle] = pose.legs[i]
      o.position.set(ankle.x,.22,ankle.z-4)
      o.material.opacity = .38*THREE.MathUtils.clamp(1-(ankle.y-13)/11,0,1)
    })
  }
}
