/**
 * Optional menu composition check. Cast a bundle of rays toward both pupils
 * through all visible rigid equipment over an entire idle cycle. A numeric
 * warning here should be checked in the real preview. Eye saccades, cloth,
 * and post-processing are outside this test. The mattock clearance check
 * also projects the complete pick at all three supported body proportions.
 */
import fs from 'node:fs'
import assert from 'node:assert/strict'
import {Box3, Euler, Matrix4, Ray, Vector3} from '../../../Threejs/node_modules/three/build/three.module.js'

const up=new Vector3(0,0,1)
const deg=Math.PI/180
const clamp=(n,lo,hi)=>Math.max(lo,Math.min(hi,n))
function previewYaw(id,close=false,bundle=id) {
  const override=[bundle,id].map(key=>process.argv.find(a=>a.startsWith((close?'--face-yaw=':'--yaw=')+key+':'))).find(Boolean)
  if(override)return Number(override.split(':')[1])
  const text=fs.readFileSync(new URL('../../Source/Vigil/VigilView.cpp',import.meta.url),'utf8')
  let select=text.match(/const float Pose\s*=\s*Hero\s*==[^;]+;/)?.[0]
  if(close){
    const target=text.match(/FMath::Lerp\(\s*Pose\s*,\s*([^,]+),\s*C\.Camera\.Face\s*\)/)?.[1]
    if(target&&Number.isFinite(Number(target.replace(/f$/,''))))return Number(target.replace(/f$/,''))
    const variable=target?.match(/^\w+$/)?.[0]
    select=variable?text.match(new RegExp('const float '+variable+'\\s*=([^;]+);'))?.[0]:target+';'
  }
  assert(select,'Check the current preview angle table in VigilView.cpp')
  const named=[...select.matchAll(/Hero\s*==\s*TEXT\("(\w+)"\)\s*\?\s*(-?[\d.]+)f/g)]
  const pick=bundle==='martim_mattock'&&!close
  const angle=pick?select.match(/WeaponSet\s*==\s*TEXT\("mattock"\)\s*\?\s*(-?[\d.]+)f/)?.[1]:
    named.find(r=>r[1]===id)?.[2]??select.match(/:\s*(-?[\d.]+)f\s*;/)?.[1]
  assert(angle,'Missing preview yaw for '+id)
  return Number(angle)
}
function spearTableau({props,pose,inverse,motions,size,shapes}) {
  const file=fs.readFileSync(new URL('../../Source/Vigil/VigilDawn.h',import.meta.url),'utf8')
  const marks=[...file.matchAll(/\{(-?[\d.]+)f,(-?[\d.]+)f,(-?[\d.]+)f\}/g)].map(r=>r.slice(1).map(Number))
  assert(marks.length===5,'Read the current VigilDawn crew marks')
  const clip=motions.get('idle')
  const outcome={}
  const build=new Vector3(1,1,1.065)
  const centers=marks.map(([x,z])=>new Vector3(100*z,-100*x,166))
  for(const [label,first,crew] of [['duo',0,[2]],['party',4,[1,2,3]]]){
    const shape=shapes.find(q=>q.item.key==='primary')
    const inHand=[...new Set(shape.tris.flat())].map(p=>p.clone().applyMatrix4(inverse[shape.bone]))
    const root=centers[first].clone().setZ(0)
    const turn=-marks[first][2]
    const span=[Infinity,-Infinity,Infinity,-Infinity]
    let clear=1.e6,surface=1.e6
    const p=new Vector3(),headroom=new Vector3(),d=new Vector3()
    const cameras=[0,.5,1].map(t=>{
      const eye=new Vector3(1045-60*t,348-28*t,135+8*t)
      const f=new Vector3(-1400,-400,600).sub(eye).normalize()
      const r=up.clone().cross(f).normalize(),v=f.clone().cross(r)
      return {eye,f,r,v}
    })
    for(let k=0;k<16;k++){
      const body=pose(clip,clip.duration*k/16)
      for(const vertex of inHand){
        p.copy(vertex).applyMatrix4(body[shape.bone]).multiplyScalar(size).multiply(build).applyAxisAngle(up,turn).add(root)
        for(const i of crew){
          headroom.copy(centers[i]).setZ(clamp(p.z,138,195))
          clear=Math.min(clear,p.distanceToSquared(headroom))
        }
        surface=Math.min(surface,p.z)
        for(const {eye,f,r,v} of cameras){
          d.copy(p).sub(eye)
          const s=960/(Math.tan(29*deg)*(16/9)*d.dot(f))
          const x=960+s*d.dot(r),y=540-s*d.dot(v)
          span[0]=Math.min(span[0],x);span[1]=Math.max(span[1],x)
          span[2]=Math.min(span[2],y);span[3]=Math.max(span[3],y)
        }
      }
    }
    outcome[label]={nextFaceCm:Math.round(Math.sqrt(clear)),floorCm:Math.round(surface),bounds:span.map(Math.round)}
    assert(clear>30*30 && surface>0 && span[0]>=0 && span[1]<1920 && span[2]>=0 && span[3]<1080,
      'Spear crosses a crew mark, the floor or the frame at Dawn')
  }
  return outcome
}

// Mirror the controller's off-axis lens in the same 1920 by 1080 units
// as the menu panels. Smaller aspect ratios retain all 1920 horizontal
// units and add space above and below. Read each pick override from C++.
function pickCamera() {
  const source=fs.readFileSync(new URL('../../Source/Vigil/VigilCamera.cpp',import.meta.url),'utf8').replace(/\s+/g,'')
  const read=re=>{
    const match=source.match(re)
    assert(match,'Review the mattock camera projection in VigilCamera.cpp')
    return match.slice(1).map(Number)
  }
  const [armSide,arm]=read(/floatArm=FMath::Lerp\(Practice\?\(Pick\?([.\d]+)f:[^)]+\):\(Pick\?([.\d]+)f:/)
  const [xRoster,xMirror]=read(/floatFraming=Page==TEXT\("fighters"\)\?\(Pick\?(-?[.\d]+)f:[^)]+\):\(Pick\?(-?[.\d]+)f:/)
  const [numerator,denominator]=read(/floatWideAspect=FMath::Max\(Pick\?FMath::Lerp\(([.\d]+)f\/([.\d]+)f,/)
  const [projection]=read(/ProjectionShift=\(Pick\?([.\d]+)f:/)
  const [fov]=read(/floatFOV=FMath::Lerp\(([.\d]+)f,26\.f,Face\)/)
  const [xSide,reference]=read(/Offset=(-?[.\d]+)f\*Arm\/([.\d]+)f/)
  const [sideZ,z]=read(/Camera=FVector\(3050\+Arm,Offset,FMath::Lerp\(Practice\?([.\d]+)f:([.\d]+)f,/)
  const [sideTarget,target]=read(/View=\(FVector\(3050,Offset,FMath::Lerp\(Practice\?([.\d]+)f:([.\d]+)f,/)
  return {armSide,arm,xRoster,xMirror,aspect:numerator/denominator,projection,fov,offset:xSide*armSide/reference,
    sideZ,z,sideTarget,target}
}

function pickSilhouette({bytes,sections,props,pose,inverse,motions,size},yaw,lens,spear=false) {
  const controlled=new Set(props.filter(p=>p.key==='primary'||p.slot===0).map(p=>p.joint))
  const grip=props.find(p=>p.key==='primary').joint
  const vertices=[]
  for(const s of sections)for(let i=0;i<s.V;i++){
    const o=s.base+i*96,j=bytes.readInt32LE(o+64)
    if(!controlled.has(j))continue
    const p=new Vector3(bytes.readFloatLE(o),bytes.readFloatLE(o+4),bytes.readFloatLE(o+8))
    // The adze and pick occupy the final 33 cm of the haft. Include each
    // cumulative upgrade even if the current save does not yet unlock it.
    const iron=p.clone().applyMatrix4(inverse[grip]).z>(spear?145:95)
    vertices.push({p:p.applyMatrix4(inverse[j]),j,iron})
  }
  assert(vertices.some(v=>v.iron),'Missing weapon head')
  const aspects=[16/9,16/10,4/3],builds=[[1,1,1],[.935,.885,1],[1,.974,1.065]]
  const pages={fighters:[525,1170,110,922],customise:[680,1883,110,922],
    mirror:[700,1883,110,922],refit:[33,734,110,858],practice:[33,734,110,858]}
  const ranges=new Map()
  const span=()=>[Infinity,-Infinity,Infinity,-Infinity]
  const include=(b,x,y)=>{b[0]=Math.min(b[0],x);b[1]=Math.max(b[1],x);b[2]=Math.min(b[2],y);b[3]=Math.max(b[3],y)}
  for(const aspect of aspects)for(const name of Object.keys(pages)){
    const side=name==='refit'||name==='practice'
    const arm=side?lens.armSide:lens.arm,Z=side?lens.sideZ:lens.z
    const offset=side?lens.offset:name==='fighters'?lens.xRoster:lens.xMirror
    const tilt=Math.atan2(Z-(side?lens.sideTarget:lens.target),arm)
    const width=Math.tan(lens.fov*deg/2)*Math.max(lens.aspect,aspect)
    const centre=960*(1-(side?lens.projection*Math.min(1,(16/9)/aspect)+offset/(arm*width):0))
    const key=[arm,offset,Z,tilt,width,centre].join('/')
    if(!ranges.has(key))ranges.set(key,{arm,offset,Z,centre,k:960/width,s:Math.sin(tilt),c:Math.cos(tilt),
      names:new Set(),all:span(),iron:span()})
    ranges.get(key).names.add(name)
  }
  const cameras=[...ranges.values()],clip=motions.get('idle'),co=Math.cos(yaw),si=Math.sin(yaw)
  const point=new Vector3(),steps=48
  for(let i=0;i<steps;i++){
    const frame=pose(clip,i*clip.duration/steps)
    for(const {p,j,iron} of vertices){
      point.copy(p).applyMatrix4(frame[j]).multiplyScalar(size)
      for(const [f,r,h] of builds){
        const x=f*point.x*co+r*point.y*si,y=-f*point.x*si+r*point.y*co,z=h*point.z
        for(const L of cameras){
          const scale=L.k/((L.arm-x)*L.c-(z-L.Z)*L.s)
          const X=L.centre+scale*(L.offset-y),Y=540-scale*((L.arm-x)*L.s+(z-L.Z)*L.c)
          include(L.all,X,Y)
          if(iron)include(L.iron,X,Y)
        }
      }
    }
  }
  const bounds={}
  for(const camera of cameras)for(const page of camera.names){
    const frame=pages[page],b=camera.all
    const inside=b[0]>=frame[0]&&b[1]<=frame[1]&&b[2]>=frame[2]&&b[3]<=frame[3]
    if(!inside&&!process.argv.some(s=>s.startsWith('--yaw=')))assert.fail(page+' covers the '+(spear?'spear ':'mattock ')+JSON.stringify(b))
    if(spear){
      const prior=bounds[page]
      if(prior){
        include(b,prior.weapon[0],prior.weapon[2])
        include(b,prior.weapon[1],prior.weapon[3])
        include(camera.iron,prior.iron[0],prior.iron[2])
        include(camera.iron,prior.iron[1],prior.iron[3])
      }
    }
    bounds[page]={iron:camera.iron.map(Math.round),weapon:b.map(Math.round),inside:inside&&(bounds[page]?.inside??true)}
  }
  return {poses:steps,aspects:aspects.length,builds:builds.length,bounds}
}

function propsInBindSpace(bytes,bones,props,sections) {
  const surfaces=new Map(),pupils=[null,null],byBone=new Map()
  for(const p of props)if(p.key!=='flask')byBone.set(p.joint,p)
  for(let k=0;k<bones.length;k++){
    if(!byBone.has(k)&&byBone.has(bones[k].parent))byBone.set(k,byBone.get(bones[k].parent))
  }
  for(const s of sections) {
    const points=[]
    const cornea=s.name.endsWith('Cornea')
    for(let k=0;k<s.V;k++){
      const o=s.base+96*k
      const bone=bytes.readInt32LE(o+64)
      if(!cornea&&!byBone.has(bone))continue
      const p=new Vector3(bytes.readFloatLE(o),bytes.readFloatLE(o+4),bytes.readFloatLE(o+8))
      if(cornea){
        const side=p.y>0?1:0
        if(!pupils[side]||p.x>pupils[side].x)pupils[side]=p
      } else points[k]={p,bone}
    }
    if(!points.length)continue
    for(let i=0;i<s.T;i++){
      const o=s.base+96*s.V+12*i
      const a=points[bytes.readInt32LE(o)]
      if(!a)continue
      const b=points[bytes.readInt32LE(o+4)],c=points[bytes.readInt32LE(o+8)]
      assert(b&&c)
      // The flexed bow is at rest on this screen. Several flex sub-joints
      // can therefore share one triangle in its neutral shape.
      let shape=surfaces.get(a.bone)
      if(!shape){
        shape={bone:a.bone,item:byBone.get(a.bone),box:new Box3(),tris:[]}
        surfaces.set(a.bone,shape)
      }
      shape.box.expandByPoint(a.p).expandByPoint(b.p).expandByPoint(c.p)
      shape.tris.push([a.p,b.p,c.p])
    }
  }
  assert(pupils.every(Boolean))
  return {pupils,shapes:[...surfaces.values()]}
}

// RestSabre rotates the entire forearm about its own elbow. Express the
// component-space result directly, including every upgrade parented to it.
export function restSabre(bones,joints,blend=1){
  if(!blend)return joints
  const pivot=bones.findIndex(b=>b.name==='lowerarm_r')
  assert(pivot>0,'missing sword elbow')
  const point=new Vector3().setFromMatrixPosition(joints[pivot])
  const u=blend*blend*(3-2*blend)
  const turn=new Matrix4().makeTranslation(point.x,point.y,point.z)
    .multiply(new Matrix4().makeRotationZ(14*u*deg)).multiply(new Matrix4().makeRotationY(44*u*deg))
    .multiply(new Matrix4().makeTranslation(-point.x,-point.y,-point.z))
  const lowered=new Set([pivot])
  return joints.map((pose,i)=>{
    if(lowered.has(bones[i].parent))lowered.add(i)
    return lowered.has(i)?pose.clone().premultiply(turn):pose
  })
}

function staffGreeting({bones,pose,clip,size,inverse,pupils,shapes,head,yaw}){
  const pivot=bones.findIndex(b=>b.name==='lowerarm_r')
  assert(pivot>0,'Missing forearm in the staff greeting')
  const smooth=u=>{u=clamp(u,0,1);return u*u*(3-2*u)}
  const camera=new Vector3(354,-26,122).applyAxisAngle(up,yaw).divideScalar(size)
  const eyes=[[1,1,1],[.935,.885,1],[1,.974,1.065]].map(scale=>camera.clone().divide(new Vector3(...scale)))
  const ray=new Ray(),hit=new Vector3(),end=new Vector3()
  const ranks=new Set([pivot])
  for(let i=0;i<bones.length;i++)if(ranks.has(bones[i].parent))ranks.add(i)
  const crossing=shapes.filter(s=>ranks.has(s.bone))
  let rays=0,obstructed=0
  for(let tick=0;tick<=107;tick++){
    const joints=pose(clip,tick*clip.duration/107)
    const point=new Vector3().setFromMatrixPosition(joints[pivot])
    const open=smooth(tick/12)*smooth((47-tick)/13)
    const turn=new Matrix4().makeTranslation(point.x,point.y,point.z).multiply(new Matrix4().makeRotationZ(17*open*deg))
      .multiply(new Matrix4().makeTranslation(-point.x,-point.y,-point.z))
    const home=joints.map((m,k)=>m.clone().multiply(inverse[k]).premultiply(ranks.has(k)?turn:new Matrix4()).invert())
    const face=joints[head].clone().multiply(inverse[head])
    for(const p of pupils)for(const eye of eyes){
      const target=p.clone().applyMatrix4(face)
      ++rays
      for(const {bone,box,tris} of crossing){
        ray.origin.copy(eye).applyMatrix4(home[bone])
        end.copy(target).applyMatrix4(home[bone])
        ray.direction.subVectors(end,ray.origin).normalize()
        if(!ray.intersectsBox(box))continue
        const distance=ray.origin.distanceToSquared(end)
        if(tris.some(([a,b,c])=>ray.intersectTriangle(a,b,c,false,hit)&&ray.origin.distanceToSquared(hit)<distance)){
          ++obstructed
          break
        }
      }
    }
  }
  assert.equal(obstructed,0,'Staff crosses an eye during character selection')
  return {rays,obstructed}
}

export function checkFraming({id,bundle=id,bytes,bones,props,sections,pose,inverse,motions,size}){
  const {pupils,shapes}=propsInBindSpace(bytes,bones,props,sections)
  if(bundle==='martim'){
    // The point, leather bindings and pennant all translate along the
    // shaft together as it slides through the resting palm.
    const grip=props.find(p=>p.key==='primary').joint
    const parent=bones[grip].parent
    const local=new Vector3().setFromMatrixPosition(inverse[grip].clone().invert()).applyMatrix4(inverse[parent])
    const sample=pose
    pose=(clip,t)=>{
      const frame=sample(clip,t)
      const shift=new Vector3().setFromMatrixPosition(frame[grip]).sub(local.clone().applyMatrix4(frame[parent]))
      const slide=new Matrix4().makeTranslation(shift.x,shift.y,shift.z)
      for(const item of props)if(item.slot===0)frame[item.joint]=frame[item.joint].clone().premultiply(slide)
      return frame
    }
  }
  const head=bones.findIndex(s=>s.name.toLowerCase()==='head')
  const yaw=previewYaw(id,false,bundle),faceYaw=previewYaw(id,true,bundle)
  assert(Number.isFinite(yaw)&&Number.isFinite(faceYaw)&&head>=0)
  const height=id==='varangian'?174:id==='toxotes'||id==='melodos'?154:162
  const pick=bundle==='martim_mattock'?pickCamera():null
  const views=[
    ['roster',new Vector3(pick?.arm??354,pick?.xRoster??-26,pick?.z??122).applyAxisAngle(up,yaw)],
    ['mirror',new Vector3(pick?.arm??354,pick?.xMirror??-16,pick?.z??122).applyAxisAngle(up,yaw)],
    ['face',new Vector3(164,.33*164*Math.tan(13*deg)*16/9,height+3).applyAxisAngle(up,faceYaw)]]
  const result={yaw,faceYaw,idleSamples:24,pupilRays:0,obstructed:0,peakPct:0,blockers:{}}
  assert(motions.has('taunt'),'Missing selection gesture for '+bundle)
  result.greetingTicks=Math.round(motions.get('taunt').duration*60)
  if(bundle==='kandelaptes')
    result.greeting=staffGreeting({bones,pose,clip:motions.get('taunt'),size,inverse,pupils,shapes,head,yaw})
  if(pick){
    views.push(['refit',new Vector3(pick.armSide,pick.offset,pick.sideZ).applyAxisAngle(up,yaw)])
    result.silhouette=pickSilhouette({bytes,sections,props,pose,inverse,motions,size},yaw,pick)
  }
  if(bundle==='martim'){
    const lens={armSide:425,arm:354,xRoster:-26,xMirror:-16,aspect:1.5,projection:.547,
      fov:38,offset:-26*425/354,sideZ:105,z:122,sideTarget:80,target:99}
    result.silhouette=pickSilhouette({bytes,sections,props,pose,inverse,motions,size},yaw,lens,true)
    result.dawn=spearTableau({props,pose,inverse,motions,size,shapes})
  }
  const ray=new Ray(),hit=new Vector3(),end=new Vector3()
  const clip=motions.get('idle')
  for(let i=0;i<result.idleSamples;i++){
    const body=pose(clip,i*clip.duration/result.idleSamples)
    const base=body.map((p,k)=>p.clone().multiply(inverse[k]).invert())
    for(const [view,eye] of views){
      const joints=bundle==='spatharios'&&view==='face'?restSabre(bones,body):body
      const home=joints===body?base:joints.map((p,k)=>p.clone().multiply(inverse[k]).invert())
      const camera=eye.clone().divideScalar(size)
      const fromHead=camera.clone().applyMatrix4(joints[head].clone().invert()).normalize()
      const pitch=fromHead.x>.24?clamp(Math.asin(fromHead.z),-7*deg,7*deg)*.60:0
      const turn=fromHead.x>.24?clamp(Math.atan2(fromHead.y,fromHead.x),-13*deg,13*deg)*.62:0
      const look=new Matrix4().makeRotationFromEuler(new Euler(0,-pitch,turn,'ZYX'))
      const face=joints[head].clone().multiply(look).multiply(inverse[head])
      for(const p of pupils){
        const targets=[[0,0],[-.18,0],[.18,0],[0,-.14],[0,.14]]
          .map(([dy,dz])=>new Vector3(p.x,p.y+dy,p.z+dz).applyMatrix4(face))
        const blocked=[0,0,0,0].map(()=>new Set())
        for(const {bone,item,box,tris} of shapes){
          ray.origin.copy(camera).applyMatrix4(home[bone])
          for(const [n,t] of targets.entries()){
            end.copy(t).applyMatrix4(home[bone])
            ray.direction.subVectors(end,ray.origin).normalize()
            if(!ray.intersectsBox(box))continue
            const distance=ray.origin.distanceToSquared(end)
            if(!tris.some(([a,b,c])=>ray.intersectTriangle(a,b,c,false,hit)&&ray.origin.distanceToSquared(hit)<distance))continue
            for(let g=0;g<4;g++)if(item.slot<0||(item.atLeast?g>=item.grade:g===item.grade)){
              blocked[g].add(n)
              const key=view+'/'+item.key
              result.blockers[key]=(result.blockers[key]??0)+1
            }
          }
        }
        for(const b of blocked){
          result.pupilRays+=targets.length
          result.obstructed+=b.size
          result.peakPct=Math.max(result.peakPct,100*b.size/targets.length)
        }
      }
    }
  }
  console.log('  preview',bundle,JSON.stringify(result))
  return result
}
