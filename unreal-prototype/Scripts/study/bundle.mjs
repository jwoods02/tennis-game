import { build } from '../../../web-prototype/node_modules/vite/dist/node/index.js'
import { fileURLToPath } from 'node:url'
import { copyFile, writeFile } from 'node:fs/promises'
import { join } from 'node:path'

const path = file => fileURLToPath(new URL(file, import.meta.url))
const out = process.argv[2]
const result = await build({
  configFile: false,
  resolve: {alias: {three: path('../../../web-prototype/node_modules/three/build/three.module.js')}},
  build: {write:false, lib:{entry:path('study.js'), name:'Study', formats:['iife']}}
})
const { output } = Array.isArray(result) ? result[0] : result
await writeFile(join(out,'study.js'), output[0].code)
for (const asset of ['index.html','study.css']) await copyFile(path(asset), join(out,asset))
