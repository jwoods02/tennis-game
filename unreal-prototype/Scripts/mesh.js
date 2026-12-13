function decode(data) {
  const raw = atob(data)
  const bytes = new Uint8Array(raw.length)
  for (let i=0;i<bytes.length;i++) bytes[i] = raw.charCodeAt(i)
  return bytes.buffer
}

export function buildAthlete(THREE, scene) {
  const data = decode(window.catalog.geometry)
  const [count, indexCount, parts] = new Uint32Array(data, 0, 3)
  const coords = new Float32Array(data, 12, count*4)
  const bgra = new Uint8Array(data, 12+count*16, count*4)
  const index = new Uint32Array(data, 12+count*20, indexCount)
  const colors = new Uint8Array(3*count)
  for (let i=0;i<count;i++) {
    for (let j=0;j<3;j++) colors[i*3+j] = bgra[4*i+2-j]
  }
  const geometry = new THREE.BufferGeometry()
  const position = new THREE.BufferAttribute(new Float32Array(count*3), 3)
  position.setUsage(THREE.DynamicDrawUsage)
  geometry.setIndex(new THREE.BufferAttribute(index,1))
  geometry.setAttribute('position', position)
  geometry.setAttribute('color', new THREE.BufferAttribute(colors,3,true))
  const material = new THREE.MeshStandardMaterial({vertexColors:true, roughness:.82})
  const model = new THREE.Mesh(geometry,material)
  model.frustumCulled = false
  model.castShadow = model.receiveShadow = true
  scene.add(model)
  const cache = new Map()
  function setFrame(encoded,frame) {
    if (!cache.has(encoded)) {
      if (cache.size>=4) cache.delete(cache.keys().next().value)
      cache.set(encoded,new Float32Array(decode(encoded)))
    }
    const basis = cache.get(encoded)
    const start = frame*(12*parts+6)
    // Loft position in Unreal is origin + radial axes times the profile + length times t.
    for (let i=0;i<count;i++) {
      const a=i*4, b=start+coords[a+3]*12
      const x=coords[a], y=coords[a+1], t=coords[a+2]
      position.setXYZ(i,
        basis[b+1]+basis[b+4]*x+basis[b+7]*y+basis[b+10]*t,
        basis[b+2]+basis[b+5]*x+basis[b+8]*y+basis[b+11]*t,
        -basis[b]-basis[b+3]*x-basis[b+6]*y-basis[b+9]*t)
    }
    position.needsUpdate = true
    geometry.computeVertexNormals()
    const end=start+12*parts
    const vector = i => new THREE.Vector3(basis[i+1],basis[i+2],-basis[i])
    return {hip:vector(end),ball:vector(end+3)}
  }
  return {setFrame,dispose() {
    scene.remove(model)
    geometry.dispose()
    material.dispose()
    cache.clear()
  }}
}
