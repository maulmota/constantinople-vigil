// Derive a stone rest mesh from the project's own released Vigil residents.
// No source textures, costume, hair, joint animation or external assets.
import path from 'node:path'
import {decode, models} from '../Actors/decode.mjs'
import {accessor} from '../Actors/interchange.mjs'

const kind = process.argv[2]
if (!['toxotes','kandelaptes'].includes(kind)) throw Error('No local anatomy for '+kind)
const glb = decode(path.join(models,kind,'model.glb'))
const wanted = ['Skin','Sclera','Lash line','Lower waterline','Caruncle','Mouth']
const out = {}
for (const node of glb.json.nodes) {
  if (node.mesh == null || !wanted.includes(node.name)) continue
  const prim=glb.json.meshes[node.mesh].primitives[0]
  out[node.name] = [
    Array.from(accessor(glb,prim.attributes.POSITION).raw),
    Array.from(accessor(glb,prim.indices).raw)
  ]
}
if(!out.Skin || !out.Sclera) throw Error('Rest mesh changed for '+kind)
process.stdout.write(JSON.stringify(out))
