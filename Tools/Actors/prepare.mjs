import fs from 'node:fs'
import path from 'node:path'
import {pathToFileURL} from 'node:url'
import {spawnSync} from 'node:child_process'
import {here,models,decode} from './decode.mjs'
import {Writer, Skeleton, T, matrix, applyAnimation, writeAnimation} from './interchange.mjs'
import {Geometry,stage} from './geometry.mjs'
import {bindLids} from './lids.mjs'
import {fitRobe} from './Cloth/apply.mjs'
import {fitShield} from './Cloth/shield.mjs'
import {writeLods} from './lods.mjs'
import {weapons,loadout} from './weapons.mjs'

const read=file=>JSON.parse(fs.readFileSync(file,'utf8').replace(/^\uFEFF/,''))
const optional=file=>fs.existsSync(file)?read(file):{}
const original=fs.readdirSync(models).filter(id=>fs.existsSync(path.join(models,id,'model.json')))
const extraRoots={
  practice_post:path.join(here,'Post/Models'),
  sounder:path.resolve(here,'../Foundry/Models'),
  horologist:path.resolve(here,'../Hour/Models'),
  keeper:path.resolve(here,'../Keeper/Models'),
  bellfounder:path.resolve(here,'../Foundry/Models')
}
const added=['porphyry_empress','quadriga','lamp_moth','marble_mourner',...Object.keys(extraRoots)]
const variants={
  varangian:['kandelaptes',1.10],spatharios:['martim',1.01],
  melodos:['toxotes',0.97],alchemist:['martim',1.0]
}
const arsenal=id=>path.resolve(here,'../Arsenal/out',id)
const fidelity=id=>path.resolve(here,'../Arsenal/Fidelity/out',id)
const shieldFit=path.resolve(fidelity('martim'),'../../Fit/martim.json')
const expansion=id=>path.resolve(here,'../Arsenal/Expansion/out',id)
const portrait=id=>path.resolve(here,'../Portraits/out',id)
const monster=id=>path.join(extraRoots[id]??path.resolve(here,'../Monsters/Models'),id)
const {gripPose:grip}=read(path.join(models,'toxotes','model.json'))

function equipment(id, spear=false) {
  const stock=optional(path.join(arsenal(id),'grips.json'))
  if(['martim','toxotes','kandelaptes'].includes(id)||variants[id]){
    for(const side of ['l','r']){
      const part=stock['mercury_'+side]
      if(!part||part.slot!==4||part.grade!==3||part.bone!=='calf_'+side)
        throw Error(id+' missing greave attachment '+side)
      part.file=path.resolve(fidelity(id),'../../Trim/out',id,'mercury_'+side+'.glb')
    }
  }
  if(id==='martim' && spear){
    // Preserve the original outfit, shield and flask. Only the shaft and its
    // three layers of metal fittings slide together in the right hand.
    const folder=fidelity(id), spec=read(path.join(folder,'grips.json'))
    const complete={...stock,sockets:{...stock.sockets,...spec.sockets}}
    for(const key of ['primary','arm_1','arm_2','arm_3']){
      const part=spec[key]
      if(!part||part.bone!=='hand_r')throw Error('Invalid spear attachment '+key)
      complete[key]={...part,file:path.join(folder,part.file??key+'.glb')}
    }
    return complete
  }
  if(id!=='alchemist')return stock
  const folder=expansion(id), add=read(path.join(folder,'grips.json'))
  const complete={...stock,sockets:{...stock.sockets}}
  for(const key of ['two_tanks','tank_fire','tank_brine']){
    if(stock[key]||!add[key]?.bone)throw Error('Invalid siphon attachment '+key)
    complete[key]={...add[key],file:path.join(folder,key+'.glb')}
  }
  for(const marker of ['tankFire','tankBrine']){
    if(stock.sockets?.[marker]||add.sockets?.[marker]?.bone!=='V_P_two_tanks')throw Error('Invalid siphon marker '+marker)
    complete.sockets[marker]=add.sockets[marker]
  }
  return complete
}

function bindProps(id,base,root,rig,geo,manifest,spec) {
  const armory=arsenal(id)
  const sockets={...manifest.sockets,...spec.sockets}
  if(weapons[id]&&!spec.sockets.shield)delete sockets.shield
  const center=b=>new T.Vector3(...sockets[b].offset)
  const props={}, controls=[], flex=[]
  const isHuman=['martim','toxotes','kandelaptes'].includes(base)
  if (isHuman) {
    const axis=center('weaponTip').sub(center('weaponBase')).normalize()
    const rotation=new T.Quaternion().setFromUnitVectors(new T.Vector3(0,1,0),axis).toArray()
    if(id==='martim') {
      props.primary={...sockets.handR,rotation,file:path.join(root,'spear.glb')}
      props.secondary={...sockets.shield,rotation:[0,Math.sin(.575),0,Math.cos(.575)],file:path.join(root,'shield.glb')}
    } else if (id==='kandelaptes') {
      props.primary={...sockets.handR,rotation,file:path.join(root,'staff.glb')}
    } else if (id==='toxotes') {
      const y=new T.Vector3(-.34,.51,.79).normalize()
      const x=new T.Vector3().crossVectors(y,center('handL')).normalize()
      const z=new T.Vector3().crossVectors(x,y)
      props.primary={...sockets.handL,rotation:new T.Quaternion().setFromRotationMatrix(new T.Matrix4().makeBasis(x,y,z)).toArray(),file:path.join(root,'bow.glb')}
    }
    for(const [key,p] of Object.entries(spec)) {
      if(p?.bone)props[key]={...props[key],...p}
    }
    for(const [key,p] of Object.entries(props)) {
      const parent=rig.index(p.bone)
      const index=rig.add('V_P_'+key,parent,matrix(p))
      controls.push({index,key,slot:p.slot??-1,grade:p.grade??0,atLeast:!!p.atLeast})
      const file=path.resolve(p.donor?arsenal(base):armory,p.file??key+'.glb')
      if(id==='toxotes'&&key==='primary') {
        // A section of the bow can bend independently, while its anchored middle
        // and both cord ends follow the original authored flex target.
        const samples=33
        for(let k=0;k<samples;k++) {
          const joint=rig.add('V_Flex_'+k,index,new T.Matrix4())
          flex.push({joint,amount:0,delta:new T.Vector3()})
        }
        const lower=rig.add('V_LowerCord',index,new T.Matrix4())
        const upper=rig.add('V_UpperCord',index,new T.Matrix4())
        geo.add(decode(file),{bone:index,attach:n=>n.name==='UpperCord'?upper:n.name==='LowerCord'?lower:index,
          flex:(pos,diff)=>{
            const x=Math.max(0,Math.min(samples-1,(pos[1]+.675)/1.35*(samples-1)))
            const k=Math.floor(x)
            const weights=[]
            for(const i of [k,k+1]) {
              const wt=1-Math.abs(i-x)
              if(wt<=1e-6||i>=samples)continue
              const b=flex[i]
              b.delta.addScaledVector(new T.Vector3(...diff),wt)
              b.amount+=wt
              weights.push([b.joint,wt])
            }
            return weights
          }})
        for(const b of flex)if(b.amount>0)b.delta.divideScalar(b.amount)
        sockets.weaponTip={bone:'V_P_primary',offset:[0,.675,-.13125]}
        sockets.weaponBase={bone:'V_P_primary',offset:[0,-.675,-.13125]}
        sockets.arrowRest={bone:'V_P_primary',offset:[.022,.062,0]}
        sockets.string={bone:'V_P_primary',offset:[0,.033,-.13125]}
      } else {
        geo.add(decode(file),{bone:index,tints:spec.tints})
        // Store measured points in prop space, so a sliding shaft and its trail stay together.
        if(key==='primary') for(const name of ['weaponTip','weaponBase']) {
          const s=sockets[name]
          if(s && s.bone===p.bone) {
            const loc=new T.Vector3(...s.offset).applyMatrix4(matrix(p).invert())
            sockets[name]={bone:'V_P_primary',offset:loc.toArray()}
          }
        }
      }
    }
  }
  if(id==='chain_warden') {
    const link=decode(path.join(root,'chain_link.glb'))
    const joint={rotation:[0,Math.sin(Math.PI/4),0,Math.cos(Math.PI/4)]}
    // The long axis of the source link is X. Keep it local so the game
    // can parallel-transport it along either the drag or the attack spline.
    for(let i=0;i<44;i++) {
      const index=rig.add('V_Chain_'+i,0,matrix({...joint,translation:[0,.28,-.005*i]}))
      geo.add(link,{bone:index})
    }
  }
  if(id==='cinder_archer') {
    sockets.string=sockets.handR
    sockets.arrowRest=sockets.weaponTip
  }
  return {sockets,controls,flex}
}

async function prepare(id){
  const kit=weapons[id], role=kit?.base??id
  const [base,size]=variants[role]??[role,1]
  const root=added.includes(base)?monster(base):path.join(models,base)
  const armory=arsenal(role), head=portrait(role)
  const man=read(path.join(root,'model.json'))
  const skin=decode(path.join(root,man.model??'model.glb'))
  if(role==='martim') {
    // The production atlas has the same UVs as the 2K browser export (correlation
    // 0.99894 downsampled), retaining fine skin, eyebrows and scars at hub distance.
    const source=path.resolve(models,'../../source/martim/Body04/Textures/Face.png')
    if(fs.existsSync(source)) {
      const paper=skin.json.materials.find(m=>m.name==='Skin').pbrMetallicRoughness.baseColorTexture
      const ref=skin.json.textures[paper.index]
      const tex=skin.json.images[ref.extensions?.EXT_texture_webp?.source??ref.source]
      skin.views[tex.bufferView]=fs.readFileSync(source)
    }
  }
  const rig=new Skeleton(skin)
  const clips=new Map()
  applyAnimation(clips,skin,man.clips,true)
  function bundle(folder,kind,overwrite=true) {
    const file=path.join(folder,kind+'.glb')
    if(!fs.existsSync(file))return
    const marks=optional(path.join(folder,kind+'.json'))
    applyAnimation(clips,decode(file),marks.clips??marks,overwrite)
  }
  bundle(root,base==='martim'?'martim_clips':'clips')
  bundle(root,'moves', !['martim','toxotes','kandelaptes'].includes(base))
  bundle(armory,'clips')
  bundle(armory,'moves')
  if(id==='martim'){
    bundle(fidelity(id),'moves')
    fitShield(clips,read(shieldFit))
  }
  if(kit){
    for(const name of clips.keys())if(kit.omit.test(name))clips.delete(name)
    bundle(arsenal(id),'clips')
    bundle(arsenal(id),'moves')
    for(const name of Object.keys(kit.strikes))
      if(!clips.has(name))throw Error(id+' missing action '+name)
  }
  if(id==='melodos')fitRobe(clips)
  const geo=new Geometry(rig)
  const common=equipment(role,id==='martim'), face=optional(path.join(head,'face.json'))
  const spec=kit?loadout(id,common,read(path.join(arsenal(id),'grips.json'))):common
  const headFile=path.join(head,'face.glb'), clothes=path.join(armory,'dress.glb')
  const filter=path.join(armory,'filter.mjs')
  const discard=fs.existsSync(filter)?(await import(pathToFileURL(filter))).discard:undefined
  const tints={...face.tints,...spec.tints}
  if(!face.whole)geo.add(skin,{tints,discard,hide:[...(face.hide??[]),...(spec.hide??[])]})
  if(fs.existsSync(headFile))geo.add(decode(headFile),{tints,discard:face.whole?discard:undefined,hide:face.whole?spec.hide:[]})
  if(fs.existsSync(clothes))geo.add(decode(clothes),{tints,garment:true})
  const {sockets,controls,flex}=bindProps(id,base,root,rig,geo,man,spec)
  const held=controls.some(p=>p.key==='primary')
  const lidVertices=held?bindLids(geo,rig):0
  const digits={}
  if(held) {
    for(const [key,q] of Object.entries(kit?{}:grip)) {
      if (id==='kandelaptes'&&key.endsWith('_l'))continue
      digits[key]=q
    }
    Object.assign(digits,spec.gripPose)
  }
  const w=new Writer()
  w.str('VGA4').str(id)
  rig.write(w)
  const materials=geo.write(w)
  const bytes=w.offset
  const lods=writeLods(id,geo,w.data(),!args.includes('--full-only'))
  w.str('VGM4').str(base).floats(size,man.height??1.8).int(rig.bones.length)
  const starts=rig.bones.map((b,i)=>[i,b.start]).filter(pair=>pair[1])
  w.int(starts.length)
  for(const [i,m] of starts)w.int(i).trs(m)
  w.int(Object.keys(sockets).length)
  for(const [key,s] of Object.entries(sockets))w.str(key).int(rig.index(s.bone)).pos(...s.offset)
  w.int(controls.length)
  for(const c of controls)w.str(c.key).int(c.index).int(c.slot).int(c.grade).int(c.atLeast?1:0)
  w.int(flex.length)
  for(const f of flex)w.int(f.joint).pos(...f.delta)
  w.int(Object.keys(digits).length)
  for(const [key,q] of Object.entries(digits))w.int(rig.index(key)).quat(...q)
  const clipSummary=writeAnimation(w,clips,rig,spec.flaskGripPose,id)
  if(!clips.size)throw Error('No motion available for '+id)
  const triangles=materials.reduce((n,m)=>n+m.triangles,0)
  const summary={id,base,weaponSet:kit?.slot,size,bones:rig.bones.map(b=>b.name),sockets,controls,
    materials,triangles,lodVertices:lods.map(l=>l.vertices),lods,lidVertices,clips:clipSummary,meshBytes:bytes,motionBytes:w.offset-bytes}
  fs.writeFileSync(path.join(stage,id+'.json'),JSON.stringify(summary,null,2))
  const file=path.join(stage,id+'.vga')
  fs.writeFileSync(file+'.tmp',w.data())
  fs.renameSync(file+'.tmp',file)
  console.log(id,rig.bones.length+' bones',[triangles,...lods.map(l=>l.triangles)].join('/')+' triangles',materials.length+' slots',
    clips.size+' clips',Math.round((w.offset-bytes)/1024)+' KiB motion')
}

const args=process.argv.slice(2)
const ids=args.filter(id=>!id.startsWith('--'))
if(!ids.length) ids.push(...original)
if(args.includes('--all')) {
  // Validate the complete recipe before replacing the first packet. In
  // particular, never silently omit gear or leave a donor head on a new hero.
  const missing=[]
  function expect(folder,...names){
    for(const name of names) {
      const file=path.resolve(folder,name)
      if(!fs.existsSync(file))missing.push(file)
    }
  }
  const humans=['martim','toxotes','kandelaptes',...Object.keys(variants)]
  for(const id of humans) {
    const armory=arsenal(id)
    expect(armory,'clips.glb','clips.json','grips.json','flask.glb')
      if(id==='martim')expect(fidelity(id),'spear.glb','moves.glb','moves.json','grips.json',shieldFit)
    if(id==='martim'||variants[id])expect(armory,'dress.glb')
    if(variants[id])expect(armory,'primary.glb')
    expect(portrait(id),'face.json','face.glb')
    const props=equipment(id,id==='martim')
    for(const [key,part] of Object.entries(props)){
      if(part?.bone)expect(armory,part.file??key+'.glb')
    }
  }
  for(const id of added)expect(monster(id),'model.glb','model.json')
  for(const id of Object.keys(weapons)){
    const folder=arsenal(id)
    expect(folder,'grips.json','clips.json','clips.glb')
    const set=optional(path.join(folder,'grips.json'))
    for(const [key,s] of Object.entries(set))if(s?.bone)expect(folder,s.file??key+'.glb')
  }
  if(missing.length)throw Error('Missing actor inputs\n'+missing.join('\n'))
  ids.push(...Object.keys(variants),...added,...Object.keys(weapons))
}
for(const id of new Set(ids)) {
  if(![...original,...Object.keys(variants),...added,...Object.keys(weapons)].includes(id))throw Error('Unknown actor '+id)
  await prepare(id)
}
if(!args.includes('--no-textures')) {
  const localPython='F:/constantinople/.venv/Scripts/python.exe'
  const executable=process.env.VIGIL_PYTHON??(fs.existsSync(localPython)?localPython:'python')
  const result=spawnSync(executable,['-B',path.join(here,'textures.py')],{stdio:'inherit',windowsHide:true})
  if(result.error)throw result.error
  if(result.status!==0)throw Error('Texture decoding failed')
}
