import { build } from '../../web-prototype/node_modules/vite/dist/node/index.js'
import { fileURLToPath } from 'node:url'
import { copyFile, writeFile } from 'node:fs/promises'

const path = file => fileURLToPath(new URL(file, import.meta.url))
const dest = path('../Saved/Library/')
const result = await build({
  configFile: false,
  resolve: {alias: {three: path('../../web-prototype/node_modules/three/build/three.module.js')}},
  build: {write: false, lib: {entry: path('library.js'), name: 'Library', formats: ['iife']}}
})
const { output } = Array.isArray(result) ? result[0] : result
await writeFile(dest+'library.js', output[0].code)
await copyFile(path('library.css'), dest+'library.css')
await copyFile(path('library.html'), dest+'index.html')
