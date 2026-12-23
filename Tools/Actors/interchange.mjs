// The source of truth for the handedness change and the compact little-endian interchange.
import * as T from '../../../Threejs/node_modules/three/build/three.module.js'
export { T }

export class Writer {
  constructor() { this.buffer = Buffer.allocUnsafe(32*1024); this.offset = 0 }
  ensure(n) {
    if (this.offset + n <= this.buffer.length) return
    const next = Buffer.allocUnsafe(Math.max(this.offset + n, this.buffer.length * 2))
    this.buffer.copy(next,0,0,this.offset)
    this.buffer = next
  }
  bytes(b) { this.ensure(b.length); b.copy(this.buffer, this.offset); this.offset += b.length; return this }
  str(s) { const b=Buffer.from(s, 'utf8'); return this.int(b.length).bytes(b) }
  int(x) { this.ensure(4); this.buffer.writeInt32LE(x, this.offset); this.offset+=4; return this }
  floats(...v) {
    this.ensure(v.length*4)
    for (const x of v) {
      if (!Number.isFinite(x)) throw Error('Invalid float: ' + x)
      this.buffer.writeFloatLE(x,this.offset)
      this.offset+=4
    }
    return this
  }
  pos(x,y,z) { return this.floats(z*100,-x*100,y*100) }
  vec(x,y,z) { return this.floats(z,-x,y) }
  quat(x,y,z,w) {
    const l = Math.hypot(x,y,z,w)
    if (!(l>0.01)) throw Error('Invalid source rotation')
    // A rotation axis is an axial vector. Reflecting it requires the determinant sign.
    return this.floats(-z/l,x/l,-y/l,w/l)
  }
  scale(x,y,z) { return this.floats(z,x,y) }
  trs(m) {
    const t = new T.Vector3(), q = new T.Quaternion(), s = new T.Vector3()
    m.decompose(t,q,s)
    return this.pos(...t).quat(...q).scale(...s)
  }
  data() { return this.buffer.subarray(0,this.offset) }
}

const sizes = {SCALAR:1,VEC2:2,VEC3:3,VEC4:4,MAT4:16}
const componentTypes = {
  5120:[1,'readInt8',127],5121:[1,'readUInt8',255],
  5122:[2,'readInt16LE',32767],5123:[2,'readUInt16LE',65535],
  5125:[4,'readUInt32LE',4294967295],5126:[4,'readFloatLE',1]
}

export function accessor(glb, i) {
  if (i == null) return null
  const {json,views,file}=glb
  glb.data ??= new Map()
  if (glb.data.has(i)) return glb.data.get(i)
  const a=json.accessors[i]
  if (a.sparse || a.bufferView == null) throw Error('Expected a dense accessor in ' + file)
  const [bytes,read,max]=componentTypes[a.componentType]
  const width=sizes[a.type], step=json.bufferViews[a.bufferView].byteStride ?? (width*bytes)
  const b=views[a.bufferView]
  if (!(width && step) || (a.byteOffset??0)+step*(a.count-1)+width*bytes > b.length)
    throw Error('Malformed accessor ' + file + ' ' + i)
  const raw = new Float64Array(a.count*width)
  for(let n=0, k=0; n<a.count; n++) {
    let p=(a.byteOffset??0)+step*n
    for(let c=0;c<width;c++,p+=bytes) {
      const x=b[read](p)
      if (!Number.isFinite(x)) throw Error('Non-finite value: ' + file)
      raw[k++]=a.normalized? Math.max(-1,x/max) : x
    }
  }
  const out={count:a.count,width,raw, get(n) {
    if(n<0||n>=a.count)throw Error('Accessor out of bounds: ' + file + ' ' + n)
    return raw.subarray(n*width,(n+1)*width)
  }}
  glb.data.set(i,out)
  return out
}

export const matrix = n => n.matrix ? new T.Matrix4().fromArray(n.matrix) :
  new T.Matrix4().compose(
    new T.Vector3(...(n.offset??n.translation??[0,0,0])),
    new T.Quaternion(...(n.rotation??[0,0,0,1])).normalize(),
    new T.Vector3(...(n.scale??[1,1,1]))
  )

export function hierarchy(glb) {
  const nodes=glb.json.nodes
  const parents=nodes.map(()=>-1), world=[], order=[]
  for(let i=0;i<nodes.length;i++)for(const child of nodes[i].children??[])parents[child]=i
  function visit(i, parent) {
    if(world[i]) throw Error('Node repeated: ' + nodes[i].name)
    order.push(i)
    world[i]=parent.clone().multiply(matrix(nodes[i]))
    for(const child of nodes[i].children??[])visit(child,world[i])
  }
  for(const i of glb.json.scenes[glb.json.scene??0].nodes)visit(i, new T.Matrix4())
  return {parents,world,order}
}

export class Skeleton {
  bones=[]
  names=new Map()
  constructor(glb) {
    this.add('VigilOrigin',-1,new T.Matrix4())
    const {nodes}=glb.json, skin=glb.json.skins[0]
    const binds=accessor(glb,skin.inverseBindMatrices), {parents,world,order}=hierarchy(glb)
    // The rest pose for the GPU must invert the *bind* matrices. A few particles,
    // arrows and pieces of armour deliberately start at nearly zero scale.
    const required=new Set(), bindWorld=[]
    skin.joints.forEach((node, index)=>{
      bindWorld[node]=binds ? new T.Matrix4().fromArray(binds.get(index)).invert() : world[node]
      for(let p=node;p!==-1;p=parents[p])required.add(p)
    })
    for(const i of order) {
      if (!required.has(i))continue
      const n=nodes[i], p=parents[i]
      bindWorld[i] ??= world[i]
      const bind=(p<0?new T.Matrix4():bindWorld[p].clone().invert()).multiply(bindWorld[i])
      const delta=Math.max(...bind.elements.map((x,k)=>Math.abs(x-matrix(n).elements[k])))
      const id=this.add(n.name, p<0?0:this.index(nodes[p].name),bind)
      if(delta>0.0002) this.bones[id].start=matrix(n)
    }
    for(const i of skin.joints) this.index(nodes[i].name)
  }
  index(name) {
    const n=this.names.get(name?.toLowerCase())
    if (n==null)throw Error('Unknown joint: '+name)
    return n
  }
  add(name,parent,bind) {
    if(!name||this.names.has(name.toLowerCase()))throw Error('Missing or duplicate joint: '+name)
    const world=parent<0 ? bind.clone() : this.bones[parent].world.clone().multiply(bind)
    if(!(Math.abs(world.determinant())>1e-10))throw Error('Singular rest pose: '+name)
    const i=this.bones.length
    this.names.set(name.toLowerCase(),i)
    this.bones.push({name,parent,bind,world})
    return i
  }
  write(w) {
    w.int(this.bones.length)
    for(const b of this.bones) w.str(b.name).int(b.parent).trs(b.bind)
  }
}

export function applyAnimation(clips,glb,marks,overwrite) {
  for(const a of glb.json.animations??[]) {
    if(!overwrite && clips.has(a.name) && !/^(idle$|walk|run|sprint|strafe|start_|stop_|turn_|pivot_)/.test(a.name))continue
    clips.set(a.name,{glb,a,mark:marks?.[a.name]??clips.get(a.name)?.mark??{}})
  }
}

export function writeAnimation(w, clips, rig, flaskGrip={}, actorId='') {
  w.int(clips.size)
  const clipSummary={}
  for(const [id,{glb,a,mark:m}] of clips) {
    const data=new Writer()
    let trackCount=0, maxTime=0
    const overrides=id==='flask' ? flaskGrip : {}
    for(const c of a.channels) {
      const name=glb.json.nodes[c.target.node].name
      // The short spear stroke keys all three source sockets by the same
      // translation. Drive one rigid prop, keeping its butt and tip attached.
      const isSlide=actorId==='martim' && name==='handRSocket' && id.endsWith('_close')
      const bone=rig.names.get(isSlide?'v_p_primary':name.toLowerCase())
      const slot=['translation','rotation','scale'].indexOf(c.target.path)
      if(name.startsWith('V_P_')&&(bone==null||slot<0))
        throw Error('Unknown animated prop '+name+' on '+actorId+' '+id)
      // Some original source-only contacts and cast cues are on non-renderable nodes.
      if(bone==null||slot<0)continue
      if(slot===1 && overrides[name]) continue
      const src=a.samplers[c.sampler], t=accessor(glb,src.input), v=accessor(glb,src.output)
      if(t.count!==v.count || (!['LINEAR','STEP'].includes(src.interpolation??'LINEAR')))
        throw Error('Unsupported keyframes on '+id+' '+name)
      maxTime=Math.max(maxTime,t.raw[t.count-1])
      if(t.count<1 || t.raw.some((x,i)=>i>0 && t.raw[i-1]>=x))throw Error('Non-monotone keys '+id+' '+name)
      let count=t.count
      if(v.raw.every((x,i)=>Math.abs(x-v.raw[i%v.width])<1e-7))count=1
      data.int(bone).int(slot+(src.interpolation==='STEP'?4:0)).int(count)
      for(let i=0;i<count;i++) {
        data.floats(t.raw[i])
        const value=v.get(i)
        if(slot===1) data.quat(...value)
        else if(slot===2) data.scale(...value)
        else data.pos(...value)
      }
      trackCount++
    }
    for(const [joint,q] of Object.entries(overrides)) {
      data.int(rig.index(joint)).int(1).int(1).floats(0).quat(...q)
      trackCount++
    }
    if (!trackCount) throw Error('No skinned tracks for ' + id)
    const duration=m.duration??maxTime
    if(!(duration>0))throw Error('Zero duration '+id)
    w.str(id).floats(duration,m.contact??-1,m.activeEnd??-1,m.speed??0,m.loopStart??0,
      m.nock??-1,m.drawStart??0,m.drawFull??0,m.draw??0,m.startDraw??0,m.release??-1,
      m.footL?.[0]??-1,m.footR?.[0]??-1).int((m.loop?1:0)|(m.upper?2:0))
      .int(trackCount).bytes(data.data())
    clipSummary[id]={duration,tracks:trackCount, ...m}
  }
  return clipSummary
}
