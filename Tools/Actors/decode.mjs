// Offline interchange only. No JavaScript or glTF code is needed by the game.
import fs from 'node:fs'
import path from 'node:path'
import { fileURLToPath } from 'node:url'
import { MeshoptDecoder } from '../../../Threejs/node_modules/meshoptimizer/meshopt_decoder.mjs'

export const here = path.dirname(fileURLToPath(import.meta.url))
export const models = path.resolve(here, '../../../Threejs/public/models')
const meshopt = 'EXT_meshopt_compression'
await MeshoptDecoder.ready

export function decode(file) {
  const raw = fs.readFileSync(file)
  if (raw.toString('ascii', 0, 4) !== 'glTF' || raw.readUInt32LE(4) !== 2 ||
      raw.readUInt32LE(8) !== raw.length) throw Error('Invalid GLB ' + file)
  const end = 20 + raw.readUInt32LE(12)
  const json = JSON.parse(raw.toString('utf8', 20, end))
  const source = raw.subarray(end + 8)
  const views = json.bufferViews.map(v => {
    const ext = v.extensions?.[meshopt]
    if (!ext) {
      if (v.buffer !== 0) throw Error('Non-embedded buffer ' + file)
      const offset = v.byteOffset ?? 0
      return source.subarray(offset, offset + v.byteLength)
    }
    if (ext.buffer !== 0 || v.byteLength !== ext.count * ext.byteStride)
      throw Error('Unexpected compressed buffer ' + file)
    const bytes = Buffer.alloc(v.byteLength)
    const start = ext.byteOffset ?? 0
    MeshoptDecoder.decodeGltfBuffer(bytes, ext.count, ext.byteStride,
      source.subarray(start, start + ext.byteLength), ext.mode, ext.filter)
    return bytes
  })
  let total = 0
  json.bufferViews.forEach((v, i) => {
    if (views[i].length !== v.byteLength) throw Error('Truncated buffer ' + file)
    if (v.extensions) {
      delete v.extensions[meshopt]
      if (!Object.keys(v.extensions).length) delete v.extensions
    }
    v.buffer = 0
    v.byteOffset = total
    total += (v.byteLength + 3) & ~3
  })
  json.buffers = [{byteLength: total}]
  for (const key of ['extensionsRequired', 'extensionsUsed']) {
    if (!json[key]) continue
    json[key] = json[key].filter(s => s !== meshopt)
    if (!json[key].length) delete json[key]
  }
  return {json, views, file}
}

export function saveGlb({json, views}, file) {
  const meta = Buffer.from(JSON.stringify(json), 'utf8')
  const len = (meta.length + 3) & ~3
  const binarySize = json.buffers[0].byteLength
  const raw = Buffer.alloc(28 + len + binarySize)
  raw.write('glTF')
  raw.writeUInt32LE(2, 4)
  raw.writeUInt32LE(raw.length, 8)
  raw.writeUInt32LE(len, 12)
  raw.write('JSON', 16)
  meta.copy(raw, 20)
  raw.fill(32, 20 + meta.length, 20 + len)
  raw.writeUInt32LE(binarySize, len + 20)
  raw.write('BIN\0', len + 24)
  views.forEach((v,i) => v.copy(raw, len + 28 + json.bufferViews[i].byteOffset))
  fs.mkdirSync(path.dirname(file), {recursive: true})
  fs.writeFileSync(file, raw)
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const ids = process.argv.slice(2)
  for (const id of ids.length ? ids : ['martim','toxotes','kandelaptes']) {
    for (const filename of fs.readdirSync(path.join(models,id))) {
      if (!filename.endsWith('.glb')) continue
      const parsed = decode(path.join(models, id, filename))
      const out = path.join(here, 'Decoded', id, filename)
      saveGlb(parsed, out)
      const verify = decode(out)
      if (!parsed.views.every((v,i) => v.equals(verify.views[i])))
        throw Error('Decoded GLB failed its round-trip test ' + out)
      console.log(id, filename, parsed.json.buffers[0].byteLength)
    }
  }
}
