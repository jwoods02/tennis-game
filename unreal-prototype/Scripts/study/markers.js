import * as THREE from 'three'

const { Vector3:V } = THREE
const court = (a,b,c) => new V(b,c,-a)
const dotIds = [0,1,2,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23]
const links = [
  [0,2,4.6],[2,1,3],[9,17,3.5],[4,12,3.1],[22,23,.9],
  ...[4,12].flatMap(i=>[
    [i,i+1,3.8],[i+1,i+2,2.8],[i+2,i+3,1.6],[i+2,i+4,1.6],[i+3,i+4,1.5],
    [i+5,i+6,2.5],[i+6,i+7,2],[i+7,i===4 ? 20 : 21,1.4]
  ])
]

export function track(clip) {
  const xyz = new Float32Array(Uint8Array.from(atob(clip.xyz), c => c.charCodeAt(0)).buffer)
  function sample(offset,anchor) {
    const frame = clip.strike + offset*clip.hz/60
    const pos = THREE.MathUtils.clamp(frame,0,clip.frames-1)
    const i = Math.min(clip.frames-2,Math.floor(pos))
    const points = []
    for (let j=0;j<25;j++) {
      const k = i*75+j*3
      const at = k=>xyz[k]+(pos-i)*(xyz[k+75]-xyz[k])
      const v = court(at(k),at(k+1),at(k+2))
      points.push(j===3 || j===24 ? v.normalize() : v.add(anchor))
    }
    const shaft = points[23].clone().sub(points[22]).normalize()
    const strings = points[22].clone().addScaledVector(shaft,50.74)
    const face = points[24].addScaledVector(shaft,-points[24].dot(shaft)).normalize()
    return {
      points, strings, shaft, face, hip:points[0],
      arms:[[9,10,11,20],[17,18,19,21]].map(row=>row.map(j=>points[j])),
      legs:[[5,6],[13,14]].map(row=>row.map(j=>points[j])),
      edge:frame<0 ? 'First marker sample' : frame>clip.frames-1 ? 'Last marker sample' : '',
      sample:pos
    }
  }
  return {sample}
}

export function rig(scene) {
  const root = new THREE.Group()
  scene.add(root)
  const make = (geometry, color) => {
    const mesh = new THREE.Mesh(geometry, new THREE.MeshStandardMaterial({color,roughness:.78}))
    mesh.castShadow = true
    root.add(mesh)
    return mesh
  }
  const lime = 0xd4ff67
  const dots = dotIds.map(i=>make(new THREE.SphereGeometry(i===1 ? 7 : i>=20 ? 1.65 : 3.3,16,12),
    [10,18,11,19,22,23].includes(i) ? lime : 0xedf4f4))
  const up = new V(0,1,0)
  const rods = links.map(([i,,r])=>make(new THREE.CylinderGeometry(r,r,1,12), i===22 ? 0x233843 : 0x183445))
  const hoop = make(new THREE.TorusGeometry(1,.067,8,48),lime)
  const head = make(new THREE.CylinderGeometry(.68,.68,11,12),0x264256)
  hoop.scale.set(16.8,13.6,13)
  const mount = new THREE.Matrix4()
  function pose({points, shaft, face, strings}) {
    dots.forEach((m,i)=>m.position.copy(points[dotIds[i]]))
    rods.forEach((m,i)=>{
      const [a,b] = links[i]
      const delta = points[b].clone().sub(points[a])
      m.scale.y = delta.length()
      m.position.lerpVectors(points[a],points[b],.5)
      m.quaternion.setFromUnitVectors(up,delta.normalize())
    })
    head.position.copy(points[1]).addScaledVector(points[3],5.5)
    head.quaternion.setFromUnitVectors(up,points[3])
    hoop.position.copy(strings)
    hoop.quaternion.setFromRotationMatrix(mount.makeBasis(shaft,new V().crossVectors(face,shaft),face))
  }
  return {root,pose}
}
