/**
 * Verify prepared binary packets before launching the Unreal commandlet.
 * The reader deliberately does not use the writer's field or axis conversions.
 */
import fs from 'node:fs'
import path from 'node:path'
import assert from 'node:assert/strict'
import {checkLids} from './lidcheck.mjs'
import {checkLods} from './lodcheck.mjs'
import {checkFraming} from './framing.mjs'
import {checkPost} from './Post/check.mjs'
import {checkFoundry} from './bellcheck.mjs'
import {checkSounder} from './soundcheck.mjs'
import {checkHour} from './hourcheck.mjs'
import {checkKeeper} from './keepercheck.mjs'
import {weapons} from './weapons.mjs'
import {checkWeapon} from './weaponcheck.mjs'
import {checkRobe} from './Cloth/check.mjs'
import {fileURLToPath} from 'node:url'
import {Matrix4,Quaternion,Vector3} from '../../../Threejs/node_modules/three/build/three.module.js'

const root=path.join(path.dirname(fileURLToPath(import.meta.url)),'Import')
const round=x=>Math.round(x*100)/100
const cache=new Map()
const moves={
  martim:'thrust_1 thrust_2 sweep_3 heavy guard_thrust shield_rush plant_standard harvest',
  toxotes:'shot_1 shot_2 shot_3 loose shove roll_shot mark rain',
  kandelaptes:'ember_1 ember_2 ember_3 great_fire staff_sweep spill_oil gold_leaf raise_dome',
  varangian:'axe_1 axe_2 axe_3 axe_heavy haft_check keel_splitter iron_oath shipbreaker',
  spatharios:'sabre_1 sabre_2 sabre_3 sabre_heavy buckler_check needle_step mirror_guard silk_cut',
  melodos:'mace_1 mace_2 mace_3 mace_heavy bell_check peal vespers great_bell',
  alchemist:'jet_1 jet_2 jet_3 fire_pot stock_check brine flashpoint wildfire'
}
for(const [id,kit] of Object.entries(weapons))moves[id]=[...Object.keys(kit.strikes),...kit.carry].join(' ')
function checkLoadouts(id,props,influenced) {
  const pieces=props.filter(p=>p.slot>=0)
  if(!pieces.length)return 0
  for(const part of pieces)assert(influenced.has(part.joint),id+' empty equipment '+part.key)
  assert.equal(new Set(pieces.map(p=>p.joint)).size,pieces.length,id+' shared visibility joint')
  const counts=[[0,1,2,3],[0,1,2,2],[0,2,4,6],[0,2,4,6],[0,2,4,6],[1,1,1,1]]
  const quantity=new Uint8Array(6)
  for(let gear=0;gear<4096;gear++) {
    quantity.fill(0)
    for(const p of pieces) {
      const grade=gear>>(2*p.slot)&3
      if(p.atLeast ? grade>=p.grade : grade===p.grade)quantity[p.slot]++
    }
    for(let j=0;j<6;j++){
      const grade=gear>>(2*j)&3
      assert.equal(quantity[j],counts[j][grade],id+' gear '+gear+' slot '+j)
    }
  }
  return 4096
}
function checkMap(id) {
  if(!id||cache.has(id))return
  const file=path.join(root,id+'.bgra')
  const header=Buffer.alloc(8)
  const fd=fs.openSync(file,'r')
  fs.readSync(fd,header,0,8,0)
  fs.closeSync(fd)
  const x=header.readInt32LE(),y=header.readInt32LE(4)
  assert(x>0&&x<=8192&&y>0&&y<=8192,id+' dimensions')
  assert.equal(fs.statSync(file).size,8+x*y*4,id+' texture size')
  cache.set(id,[x,y])
}

function check(id){
  const bytes=fs.readFileSync(path.join(root,id+'.vga'))
  let p=0
  const int=()=>{p+=4;return bytes.readInt32LE(p-4)}
  const float=()=>{p+=4;const x=bytes.readFloatLE(p-4);assert(Number.isFinite(x),id+' non-finite float');return x}
  const str=()=>{const n=int();assert(n>=0&&n<2048);p+=n;return bytes.toString('utf8',p-n,p)}
  const vec=()=>new Vector3(float(),float(),float())
  const quat=()=>{const q=new Quaternion(float(),float(),float(),float());assert(Math.abs(q.length()-1)<.0001);return q}
  const trs=()=>new Matrix4().compose(vec(),quat(),vec())
  assert.equal(str(),'VGA4')
  assert.equal(str(),id)
  const N=int()
  const bones=[],bind=[],rest=[],inverse=[]
  for(let i=0;i<N;i++) {
    const name=str(),parent=int()
    const local=trs()
    assert(i===0?parent===-1:parent>=0&&parent<i,id+' parent order')
    assert(!bones.some(b=>b.name.toLowerCase()===name.toLowerCase()),id+' duplicate joint '+name)
    bones.push({name,parent})
    rest.push(local)
    bind.push(parent<0?local.clone():bind[parent].clone().multiply(local))
    inverse.push(bind[i].clone().invert())
    assert(Math.abs(bind[i].determinant())>1e-10,id+' singular matrix '+name)
  }
  const sections=[],maps=new Set(),influenced=new Set(),joints=new Int32Array(4)
  let vertices=0,triangles=0,degen=0,opposed=0
  const points=[new Vector3(),new Vector3(),new Vector3()]
  const edge=new Vector3(),cross=new Vector3(),normal=new Vector3()
  for(let count=int();count>0;count--) {
    const materialStart=p
    const name=str(),flags=int(),images=[str(),str(),str(),str(),str()]
    for(const m of images)if(m){checkMap(m); maps.add(m)}
    for(let k=0;k<11;k++)float()
    const V=int(),T=int(),base=p
    vertices+=V;triangles+=T
    assert(V>0&&T>0,id+' empty section '+name)
    for(let v=0;v<V;v++) {
      vec()
      const n=vec()
      assert(Math.abs(n.length()-1)<.001,id+' non-unit normal '+name)
      for(let j=0;j<10;j++)float()
      for(let j=0;j<4;j++){const index=int();assert(index>=0&&index<N,id+' invalid influence');joints[j]=index}
      let total=0
      for(let j=0;j<4;j++){const w=float();assert(w>=0&&w<=1);total+=w;if(w>0)influenced.add(joints[j])}
      assert(Math.abs(total-1)<1e-4,id+' invalid total weight '+name)
    }
    assert.equal(p-base,V*96)
    for(let t=0;t<T;t++){
      normal.set(0,0,0)
      for(let j=0;j<3;j++) {
        const v=int()
        assert(v>=0&&v<V,id+' out-of-range triangle '+name)
        const o=base+v*96
        points[j].set(bytes.readFloatLE(o),bytes.readFloatLE(o+4),bytes.readFloatLE(o+8))
        normal.x+=bytes.readFloatLE(o+12);normal.y+=bytes.readFloatLE(o+16);normal.z+=bytes.readFloatLE(o+20)
      }
      edge.subVectors(points[1],points[0])
      cross.subVectors(points[2],points[0]).cross(edge)
      if(cross.lengthSq()<1e-12)degen++
      else if(normal.dot(cross)<0)opposed++
    }
    sections.push({name,flags,images,V,T,base,materialStart})
  }

  const meshEnd=p
  assert.equal(str(),'VGM4')
  const base=str(),size=float(),height=float()
  assert.equal(int(),N)
  for(let n=int();n>0;n--){const k=int();rest[k]=trs()}
  const sockets=new Map(),props=[]
  for(let n=int();n>0;n--){const name=str();sockets.set(name,{joint:int(),offset:vec()})}
  for(let n=int();n>0;n--){const key=str(),joint=int(),slot=int(),grade=int(),atLeast=int()
    assert.ok(bones[joint].name==='V_P_'+key,id+' attachment '+key)
    assert(slot>=-1&&slot<=5&&grade>=0&&grade<4)
    props.push({key,joint,slot,grade,atLeast})
  }
  const flex=[]
  for(let n=int();n>0;n--)flex.push({index:int(),offset:vec()})
  const grips=[]
  for(let n=int();n>0;n--)grips.push([int(),quat()])
  const motions=new Map()
  let keys=0,contacts=0
  for(let n=int();n>0;n--) {
    const name=str(),duration=float(),contact=float(),activeEnd=float()
    assert(duration>0&&contact<=duration+.001,id+' '+name)
    if(contact>0)contacts++
    for(let j=0;j<10;j++)float()
    const flags=int(),tracks=[]
    for(let k=int();k>0;k--){
      const index=int(),tag=int(),kind=tag&3,length=int()
      assert(index>=0&&index<N&&kind<=2&&length>0,id+' bad clip track '+name)
      const values=[]
      for(let m=0;m<length;m++){
        const time=float()
        if(m)assert(values[m-1].time<time,id+' unsorted track '+name)
        values.push({time,value:kind===1?quat():vec()})
      }
      keys+=length
      tracks.push({index,kind,step:!!(tag&4),values})
    }
    motions.set(name,{duration,contact,activeEnd,flags,tracks})
  }
  assert.equal(p,bytes.length,id+' payload shape')
  assert(motions.has('idle')&&sockets.has('chest')&&sockets.has('head'),id+' core cues')
  function pose(clip,time){
    const locals=rest.map(m=>{const parts=[new Vector3(),new Quaternion(),new Vector3()];m.decompose(...parts);return parts})
    for(const {index,kind,step,values:v} of clip.tracks){
      const k=v.findIndex(key=>key.time>time)
      const left=v[k<0?v.length-1:Math.max(0,k-1)]
      const transform=locals[index][kind].copy(left.value)
      if(k>0&&!step){
        const a=(time-left.time)/(v[k].time-left.time)
        if(kind===1)transform.slerp(v[k].value,a)
        else transform.lerp(v[k].value,a)
      }
    }
    if(id!=='toxotes'&&clip!==motions.get('flask'))for(const [j,q] of grips)locals[j][1].copy(q)
    const world=[]
    for(let i=0;i<N;i++) {
      const joint=new Matrix4().compose(...locals[i])
      if(i>0)joint.premultiply(world[bones[i].parent])
      world.push(joint)
    }
    return world
  }
  function get(world,name) {
    const q=sockets.get(name)
    return q.offset.clone().applyMatrix4(world[q.joint]).multiplyScalar(size)
  }
  const idle=pose(motions.get('idle'),0)
  const skin=idle.map((m,i)=>m.clone().multiply(inverse[i]))
  const position=new Vector3(),result=new Vector3(),src=new Vector3()
  const hidden=new Set(props.filter(pr=>pr.key==='flask'||pr.grade>0).map(pr=>pr.joint))
  let floor=Infinity,top=-Infinity
  const at=o=>bytes.readFloatLE(o)
  for(const section of sections)for(let i=0;i<section.V;i++){
    const o=section.base+i*96
    if(hidden.has(bytes.readInt32LE(o+64))) continue
    src.set(at(o),at(o+4),at(o+8))
    result.set(0,0,0)
    for(let j=0;j<4;j++){
      const w=at(o+80+4*j),index=bytes.readInt32LE(o+64+4*j)
      if(w>0)result.addScaledVector(position.copy(src).applyMatrix4(skin[index]),w)
    }
    assert(Number.isFinite(result.length())&&result.length()<6000,id+' invalid idle bounds')
    floor=Math.min(floor,result.z*size);top=Math.max(top,result.z*size)
  }
  const head=get(idle,'head'),chest=get(idle,'chest')
  const hero=props.some(pr=>pr.key==='primary')
  const kit=weapons[id],leftHand=id==='toxotes'||kit?.hand==='L'
  assert.equal(hero,Object.hasOwn(moves,id),id+' weapon presence')
  const loadouts=checkLoadouts(id,props,influenced)
  const blink=hero?checkLids(id,bones,sections,bytes):undefined
  const practice=id==='practice_post'?checkPost({get,pose,sockets,motions,floor,top}):undefined
  const foundry=id==='bellfounder'?checkFoundry({get,pose,sockets,motions}):undefined
  const sounder=id==='sounder'?checkSounder({get,pose,sockets,motions}):undefined
  const hour=id==='horologist'?checkHour({get,pose,sockets,motions,bones}):undefined
  const keeper=id==='keeper'?checkKeeper({get,pose,sockets,motions,bones}):undefined
  const armament=kit?checkWeapon({id,base,kit,get,pose,sockets,motions,bones,props,flex,
    sections,bytes,inverse,size}):undefined
  const robe=id==='melodos'?checkRobe({bytes,bones,sections,pose,inverse,motions,size}):undefined
  const framing=hero&&args.includes('--framing')?
    checkFraming({id:kit?.base??id,bundle:id,bytes,bones,props,sections,pose,inverse,motions,size}):undefined
  const lods=checkLods({root,id,sections,bytes,meshEnd,props,bones,motions,pose,inverse,height,triangles,influenced})
  if(hero){
    for(const name of ('walk_f run_f idle_combat guard charge dodge_f dodge_l dodge_r dodge_b hit_light_f death_front revive flask execute '+moves[id]).split(' '))
      assert(motions.has(name),id+' missing clip '+name)
    assert(hipsOK(id,height,size,head,chest,floor),id+' invalid actor scale or foot placement')
    const primary=props.find(pr=>pr.key==='primary')
    assert.equal(bones[bones[primary.joint].parent].name,leftHand?'hand_l':'hand_r',id+' wrong grip parent')
    assert(props.some(pr=>pr.key==='flask'&&influenced.has(pr.joint)),id+' missing flask')
    if(id==='toxotes')assert(flex.some(f=>f.offset.length()>7),id+' inert bow')
  }
  const overrides=path.join(root,'..','..','Arsenal','out',id,'clips.json')
  const authored=new Set(fs.existsSync(overrides)?Object.keys(JSON.parse(fs.readFileSync(overrides,'utf8')).clips):[])
  const support=[],primary=props.find(pr=>pr.key==='primary')
  let tanks
  if(id==='alchemist'){
    const anchor=key=>{
      const p=props.find(part=>part.key===key)
      assert(p && p.slot===-1 && influenced.has(p.joint),'missing rigid tank part '+key)
      return p.joint
    }
    const pair=anchor('two_tanks')
    assert.equal(bones[pair].parent,primary.joint,'reservoirs must follow the siphon')
    for(const part of ['tank_fire','tank_brine'])assert.equal(bones[anchor(part)].parent,pair)
    for(const port of ['tankFire','tankBrine'])assert.equal(sockets.get(port)?.joint,pair)
    tanks={samples:0,minPalmCm:Infinity,minFaceCm:Infinity,peakSpanErrorMm:0}
  }
  let span=0,samples=0,maxGrip=0,worst=''
  for(const [name,clip] of motions){
    const times=new Set([0,clip.duration*.5,clip.duration,Math.max(0,clip.contact)])
    const coupled=sockets.has('support')&&authored.has(name)&&name!=='flask'
    if(coupled)for(let t=1/120;t<clip.duration;t+=1/60)times.add(t)
    for(const t of times) {
      const w=pose(clip,t)
      samples++
      for(const key of sockets.keys())assert(get(w,key).length()<3000,id+' '+name+' socket '+key)
      if(tanks && coupled){
        const ports=[get(w,'tankFire'),get(w,'tankBrine')]
        const error=Math.abs(ports[0].distanceTo(ports[1])-20.6*size)
        tanks.peakSpanErrorMm=Math.max(tanks.peakSpanErrorMm,error*10)
        for(const port of ports){
          tanks.minPalmCm=Math.min(tanks.minPalmCm,get(w,'handL').distanceTo(port))
          tanks.minFaceCm=Math.min(tanks.minFaceCm,get(w,'head').distanceTo(port))
        }
        tanks.samples++
      }
      if(hero) {
        const d=get(w,'weaponTip').distanceTo(get(w,'weaponBase'))
        if(!span)span=d
        if(kit?.slot==='codex')assert(d>5&&d<105,id+' '+name+' implausible codex span '+d)
        else assert(Math.abs(d-span)<.1,id+' '+name+' rigid weapon span drift '+d+' vs '+span)
        if(id==='martim') {
          const base=get(w,'weaponBase'),tip=get(w,'weaponTip'),hand=get(w,'handR')
          const axis=tip.sub(base).normalize(),offset=hand.sub(base)
          const rear=offset.dot(axis)
          assert(Math.abs(d-260*size)<.05&&rear>=38*size&&d-rear>=63.98*size,id+' '+name+' unsafe grip span '+rear)
          maxGrip=Math.max(maxGrip,offset.cross(axis).length())
        } else {
          const hand=get(w,leftHand?'handL':'handR')
          const origin=new Vector3().setFromMatrixPosition(w[primary.joint]).multiplyScalar(size)
          maxGrip=Math.max(maxGrip,origin.distanceTo(hand))
        }
        if(coupled){
          // The front palm slides along the haft. Test its perpendicular
          // distance to the shaft, not the artist's nominal resting span.
          const rear=get(w,'handR')
          const axis=get(w,'support').sub(rear).normalize()
          const dist=kit?.slot==='crossbow'?get(w,'handL').distanceTo(get(w,'leverGrip')):
            get(w,'handL').sub(rear).cross(axis).length()
          support.push(dist)
          if(dist>(support.peak??0)) {support.peak=dist;worst=name}
        }
      }
    }
  }
  support.sort((a,b)=>a-b)
  assert(maxGrip<.025,id+' primary grip is displaced by '+round(maxGrip*10)+' mm')
  const grip={primaryErrorMm:round(maxGrip*10)}
  if(tanks){
    assert(tanks.samples>1000 && tanks.peakSpanErrorMm<.01,'rigid reservoir separation')
    assert(tanks.minPalmCm>16 && tanks.minFaceCm>22,'reservoir centre crowds forward hand or head')
    for(const key of Object.keys(tanks))tanks[key]=round(tanks[key])
    grip.tanks=tanks
  }
  if(support.length) Object.assign(grip,{supportSamples:support.length,worstDriftClip:worst,
    supportErrorMaxMm:round(support.at(-1)*10),supportErrorP95Mm:round(support[Math.floor((support.length-1)*.95)]*10)})
  const out={id,base,bones:N,vertices,triangles,materials:sections.length,props:props.length,maps:maps.size,
    clips:motions.size,contacts,keys,samples,loadouts,floor:round(floor),top:round(top),head:round(head.z),chest:round(chest.z),
    span:round(span),grip,blink,lods,framing,practice,foundry,sounder,hour,keeper,armament,robe,degenerates:degen,reverseNormals:opposed}
  console.log(id,N+' joints',triangles+' triangles',motions.size+' clips',samples+' sampled poses',
    'floor/head/peak cm',out.floor,out.head,out.top,'weapon cm',out.span,'reverse %',round(opposed/triangles*100))
  if(hero)console.log('  weapon checks',JSON.stringify(grip))
  return out
}

function hipsOK(id,height,size,head,chest,floor){
  const nominal=height*size*100
  if(Math.abs(floor)>12)console.warn(id+' geometry outside idle floor band '+floor+' cm (includes equipment)')
  return head.z>.65*nominal&&head.z<1.2*nominal&&head.z>chest.z&&Math.abs(head.x)<80
}

const args=process.argv.slice(2),ids=args.filter(x=>!x.startsWith('--'))
if(!ids.length)ids.push(...fs.readdirSync(root).filter(f=>f.endsWith('.vga')).map(f=>f.slice(0,-4)))
for(const id of ids)assert(/^[a-z_]+$/.test(id))
const records=ids.map(check)
const total=k=>records.reduce((a,b)=>a+b[k],0)
const summary={actors:records.length,triangles:total('triangles'),motions:total('clips'),poses:total('samples'),
  markers:total('contacts'),props:total('props'),loadouts:total('loadouts'),
  lodViews:records.flatMap(r=>r.lods).reduce((n,r)=>n+r.views,0),
  maxSilhouetteErrorPct:Math.max(0,...records.flatMap(r=>r.lods).map(r=>r.peakSilhouetteErrorPct)),
  distantTriangles:records.reduce((n,r)=>n+(r.lods.at(-1)?.triangles??r.triangles),0),
  blinkViews:records.reduce((n,r)=>n+(r.blink?.views??0),0),maps:cache.size}
if(args.includes('--framing')){
  summary.pupilRays=records.reduce((n,r)=>n+(r.framing?.pupilRays??0),0)
  summary.obstructed=records.reduce((n,r)=>n+(r.framing?.obstructed??0),0)
  if(summary.obstructed)console.warn('Inspect the reported equipment against the live preview.')
}
console.log('VIGIL_PACKET_CHECK PASS',JSON.stringify(summary))
if(args.includes('--report'))fs.writeFileSync(path.join(root,'verify.json'),JSON.stringify({summary,records},null,2)+'\n')
