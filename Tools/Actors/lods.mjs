/**
 * Conservative, section-preserving levels of detail. Every reduced vertex is
 * taken from the source packet, preserving positions, normals, UVs, colours and
 * weights. No rebinding, pruning of isolated parts or UV seam welding.
 */
import fs from 'node:fs'
import path from 'node:path'
import {crc32} from 'node:zlib'
import {MeshoptSimplifier} from '../../../Threejs/node_modules/meshoptimizer/meshopt_simplifier.js'
import {Writer} from './interchange.mjs'
import {Geometry,stage} from './geometry.mjs'
await MeshoptSimplifier.ready

const medium={fraction:.45,error:.4}
const distant={fraction:.22,error:.815}
function recipe(id) {
  // The Hound sheds individually animated mosaic pieces. Even modest edge
  // reduction erases visible tile silhouettes, so retain the original mesh.
  if(id==='gilt_hound')return []
  if(id==='lamp_moth'||id==='cinder_archer')return [medium,{fraction:.34,error:.55}]
  if(id==='drowned_oarsman')return [medium,{fraction:.28,error:.685}]
  // Four metres tall, typically seen with a 2.8 m snuffer extended.
  // Keep the eye glint intact while simplifying the overlapping wick fibres.
  if(id==='keeper')return [{fraction:.43,error:.65},{fraction:.21,error:1.22}]
  // At the first budget the Quadriga keeps 96% of its source triangles.
  // Spend the extra storage on just the useful tier for this boss.
  if(id==='quadriga')return [distant]
  return [medium,distant]
}

function reduceGroup(g,bones,level) {
  const V=g.count,T=g.triangles,src=g.vertices.data(),indices=g.indices.data()
  if(T<160)return g
  const xyz=new Float32Array(V*3),attr=new Float32Array(V*5)
  const lock=new Uint8Array(V),idx=new Uint32Array(T*3)
  // The Sounder's flag and its three folds are a directional combat warning.
  // Thin moving parts like the serving and cord can lose their entire
  // footprint when simplified against the larger metalwork in the atlas.
  const protectedJoints=bones.map(b=>/^(lid_|V_Lid|globe_|vane[RL]$|sail[RL][0-2]$|star[0-2]$|lens$|occultor$|glint$|V_P_(lever|bolt|cord[RL]|serving|claw|folio[LR])$)/.test(b.name))
  for(let i=0;i<idx.length;i++)idx[i]=indices.readUInt32LE(i*4)
  for(let i=0;i<V;i++){
    const p=i*96
    for(let a=0;a<3;a++)xyz[i*3+a]=src.readFloatLE(p+a*4)
    for(let a=0;a<3;a++)attr[i*5+a]=src.readFloatLE(p+12+a*4)
    for(let a=0;a<2;a++)attr[i*5+3+a]=src.readFloatLE(p+40+a*4)
    for(let k=0;k<4;k++){
      if(src.readFloatLE(p+80+4*k)>.01&&protectedJoints[src.readUInt32LE(p+64+4*k)])lock[i]=1
    }
  }
  const [reduced,error]=MeshoptSimplifier.simplifyWithAttributes(idx,xyz,3,attr,5,
    [.12,.12,.12,.04,.04],lock,3*Math.floor(T*level.fraction),level.error,
    ['ErrorAbsolute','RegularizeLight','PreserveFolds'])
  if(reduced.length===idx.length)return g
  if(reduced.length<3 || reduced.length%3 || error>level.error+.001)throw Error('Unusable reduction '+g.mat.name)
  const out={mat:g.mat,count:0,triangles:reduced.length/3,vertices:new Writer(),indices:new Writer()}
  const remap=new Int32Array(V).fill(-1)
  for(const i of reduced){
    if(i>=V)throw Error('Invalid reduced vertex '+g.mat.name)
    if(remap[i]<0){
      remap[i]=out.count++
      out.vertices.bytes(src.subarray(i*96,(i+1)*96))
    }
    out.indices.int(remap[i])
  }
  return out
}

export function writeLods(id,geometry,original,enable=true) {
  const tiers=enable?recipe(id):[],summary=[]
  const w=new Writer()
  w.str('VGL1').str(id).int(original.length).int(crc32(original)|0).int(tiers.length)
  for(const level of tiers) {
    const lod=new Geometry(geometry.rig)
    for(const [key,g] of geometry.groups)lod.groups.set(key,reduceGroup(g,geometry.rig.bones,level))
    const groups=lod.write(w)
    const sum=key=>groups.reduce((n,m)=>n+m[key],0)
    summary.push({triangles:sum('triangles'),vertices:sum('count'),sections:groups.length,errorCm:level.error})
  }
  const file=path.join(stage,id+'.vld')
  fs.writeFileSync(file+'.tmp',w.data())
  fs.renameSync(file+'.tmp',file)
  return summary
}
