import {createHash} from 'node:crypto'
import fs from 'node:fs'
import path from 'node:path'
import {T, Writer, accessor, hierarchy} from './interchange.mjs'
import {here} from './decode.mjs'

export const stage = path.join(here,'Import')
fs.mkdirSync(stage,{recursive:true})
const srcImages = new Map()

function texture(glb,ref,kind) {
  if(ref?.index==null)return ''
  const t=glb.json.textures[ref.index]
  const image=glb.json.images[t.extensions?.EXT_texture_webp?.source??t.source]
  if(image.bufferView==null) throw Error('Embed texture in GLB: '+glb.file)
  const data=glb.views[image.bufferView]
  const key='T_'+kind+'_'+createHash('sha256').update(data).digest('hex').slice(0,20)
  if(!srcImages.has(key)) {
    srcImages.set(key,true)
    if(!fs.existsSync(path.join(stage,key+'.bgra')))fs.writeFileSync(path.join(stage,key+'.image'),data)
  }
  return key
}

function material(glb,src,tints) {
  const name=src.name??'Surface'
  const p=src.pbrMetallicRoughness??{}
  const color=p.baseColorFactor?.slice()??[1,1,1,1]
  if(tints[name])for(let i=0;i<3;i++)color[i]*=tints[name][i]
  const emi=src.emissiveFactor?.slice()??[0,0,0]
  const strength=src.extensions?.KHR_materials_emissive_strength?.emissiveStrength??1
  for(let i=0;i<3;i++)emi[i]*=strength
  const base=texture(glb,p.baseColorTexture,'C')
  const orm=texture(glb,p.metallicRoughnessTexture,'M')
  const normal=texture(glb,src.normalTexture,'N')
  const glow=texture(glb,src.emissiveTexture,'C')
  const ao=texture(glb,src.occlusionTexture,'M')
  const metallic=p.metallicFactor??1, roughness=p.roughnessFactor??1
  const aoStrength=name==='Groom'?0:src.occlusionTexture?.strength??(ao?1:0)
  let norm=src.normalTexture?.scale??1
  if(name==='Skin')norm*=0.82
  // Slight iris gloss under a separate transparent cornea. Do not alpha-cut skin vertices:
  // Martim uses the alpha channel for his shaving mask, not physical opacity.
  return {name,base,orm,normal,glow,ao,color,emi,metallic,roughness,aoStrength,norm,
    flags:(src.doubleSided?1:0)|(src.alphaMode==='MASK'?2:0)|(src.alphaMode==='BLEND'?4:0)}
}

function calcNormals(pos,indices){
  const summed=Array.from({length:pos.count},()=>new T.Vector3())
  const a=new T.Vector3(),b=new T.Vector3(),c=new T.Vector3()
  for(let i=0;i<indices.length;i+=3) {
    const x=indices[i],y=indices[i+1],z=indices[i+2]
    a.fromArray(pos.get(x))
    b.fromArray(pos.get(y)).sub(a)
    c.fromArray(pos.get(z)).sub(a)
    b.cross(c)
    summed[x].add(b);summed[y].add(b);summed[z].add(b)
  }
  return {get:i=>summed[i].normalize().toArray()}
}

export class Geometry {
  groups=new Map()
  constructor(rig) { this.rig=rig }
  add(glb,opts={}) {
    const {nodes,skins,meshes,materials}=glb.json
    const {world,order}=hierarchy(glb)
    const rig=this.rig
    const pos=new T.Vector3(), nor=new T.Vector3()
    const fallbackAttr=[0,0,0,0]
    for(const id of order) {
      const n=nodes[id]
      if(n.mesh==null)continue
      const skin=skins?.[n.skin]
      const boneMap=skin?.joints.map(i=>rig.names.get(nodes[i].name.toLowerCase()))
      const attached=opts.attach?.(n)??opts.bone
      if(!skin && attached==null) throw Error('Unbound part '+ n.name + ' in ' + glb.file)
      const matWorld=attached!=null ? rig.bones[attached].world.clone().multiply(world[id]) : new T.Matrix4()
      const matNormal=new T.Matrix3().getNormalMatrix(matWorld)
      for(const part of meshes[n.mesh].primitives) {
        if((part.mode??4)!==4)throw Error('Expected triangle list: ' + glb.file)
        const src=materials?.[part.material]??{}
        if(opts.hide?.includes(src.name))continue
        const mat=material(glb,src,opts.tints??{})
        if(opts.garment && mat.name==='Vigil Armoury')mat.name='Vigil Garment'
        const key=JSON.stringify(mat)
        const group=this.groups.get(key)??{mat,vertices:new Writer(),indices:new Writer(),count:0,triangles:0}
        const a=part.attributes
        const p=accessor(glb,a.POSITION), u=accessor(glb,a.TEXCOORD_0), c=accessor(glb,a.COLOR_0)
        const custom=accessor(glb,a._TILE??a._SHARD)
        const j=accessor(glb,a.JOINTS_0), w=accessor(glb,a.WEIGHTS_0)
        const idx=accessor(glb,part.indices)?.raw??Uint32Array.from({length:p.count},(_,k)=>k)
        const normal=accessor(glb,a.NORMAL)??calcNormals(p,idx)
        const flex=opts.flex&&part.targets?.[0]?.POSITION!=null?accessor(glb,part.targets[0].POSITION):null
        const remap=new Int32Array(p.count).fill(-1)
        for(let i=0;i<idx.length;i+=3) {
          const x=idx[i],y=idx[i+1],z=idx[i+2]
          if(x===y||y===z||z===x)continue
          if(opts.discard) {
            const X=p.get(x),Y=p.get(y),Z=p.get(z)
            const center=k=>(X[k]+Y[k]+Z[k])/3
            if(opts.discard(src.name,center(0),center(1),center(2)))continue
          }
          group.triangles++
          for(let k=i;k<i+3;k++) {
            const v=idx[k]
            if(v>=p.count)throw Error('Invalid mesh index ' + glb.file)
            if(remap[v]===-1) {
              remap[v]=group.count++
              pos.fromArray(p.get(v)).applyMatrix4(matWorld)
              nor.fromArray(normal.get(v)).applyMatrix3(matNormal).normalize()
              if(nor.lengthSq()<1e-8)nor.set(0,1,0)
              const color=c?.get(v)??[1,1,1,1], tex=u?.get(v)??[0,0]
              const attr=custom?.get(v)??fallbackAttr
              group.vertices.pos(...pos).vec(...nor)
                .floats(color[0],color[1],color[2],color[3]??1,tex[0],tex[1],
                  attr[0],attr[1],attr[2],attr[3])
              const weighted=[]
              if(flex) {
                weighted.push(...opts.flex(p.get(v),flex.get(v)))
              } else if (attached!=null) {
                weighted.push([attached,1])
              } else {
                const joints=j.get(v), weights=w.get(v)
                for(let b=0;b<joints.length;b++)if(weights[b]>0) {
                  const bn=boneMap[joints[b]]
                  if(bn==null)throw Error('Unmatched skin joint: '+nodes[skin.joints[joints[b]]]?.name+' in '+glb.file)
                  const same=weighted.find(pair=>pair[0]===bn)
                  if(same)same[1]+=weights[b]; else weighted.push([bn,weights[b]])
                }
              }
              if(weighted.length<1||weighted.length>4)throw Error('Expected 1-4 valid weights per vertex '+glb.file)
              const sum=weighted.reduce((a,b)=>a+b[1],0)
              for(let b=0;b<4;b++)group.vertices.int(weighted[b]?.[0]??0)
              for(let b=0;b<4;b++)group.vertices.floats((weighted[b]?.[1]??0)/sum)
            }
            group.indices.int(remap[v])
          }
        }
        if(group.count>0)this.groups.set(key,group)
      }
    }
  }
  write(w){
    w.int(this.groups.size)
    const summary=[]
    for(const {mat:m,vertices,indices,count,triangles} of this.groups.values()) {
      w.str(m.name).int(m.flags).str(m.base).str(m.orm).str(m.normal).str(m.glow).str(m.ao)
        .floats(...m.color,...m.emi,m.metallic,m.roughness,m.aoStrength,m.norm)
        .int(count).int(triangles).bytes(vertices.data()).bytes(indices.data())
      if(vertices.offset!==count*96||indices.offset!==triangles*12)throw Error('Mesh stride mismatch: '+m.name)
      summary.push({...m,count,triangles})
    }
    return summary
  }
}
