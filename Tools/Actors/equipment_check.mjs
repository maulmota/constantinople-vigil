/**
 * Trace a synthetic packaged UI test from the exact fixture to the reloaded
 * equipment, its visibility joints and the triangles bound to those joints.
 * Save access is restricted to the isolated slot named by this QA launch.
 */
import fs from 'node:fs'
import path from 'node:path'
import assert from 'node:assert/strict'
import {createHash} from 'node:crypto'
import {fileURLToPath} from 'node:url'
const here=path.dirname(fileURLToPath(import.meta.url))
const root=path.resolve(here,'../..')
const qa=path.join(root,'Saved/NativeQA/Saved')
const stage=path.join(here,'Import')
const label=process.argv[2]
assert(/^[\w-]{1,52}$/.test(label??''),'Pass the packaged UI review label')
const read=file=>fs.readFileSync(file,'utf8').replace(/^\ufeff/,'')
const json=file=>JSON.parse(read(file))
const log=read(path.join(root,'Saved/BuildLogs',label+'.log'))
const command=log.match(/LogInit: Command Line: (.+)/)?.[1]??''
assert(command.includes('-VigilQA')&&command.includes('-UserDir=')&&command.includes('-VigilUIReview='+label))
const imported=command.match(/-VigilImport=(\S+?gear-(plain|dressed|imperial)\.json)/)
const slot=command.match(/-VigilImportSlot=([\w-]+)/)?.[1]
assert(imported&&slot&&slot.length<=48&&slot.toLowerCase()!=='default','No explicit synthetic import slot')
assert.equal(path.resolve(imported[1]).toLowerCase(),path.resolve(stage,'gear-'+imported[2]+'.json').toLowerCase())
const fixture=json(imported[1])
const save=json(path.join(qa,'SaveGames','Vigil.'+slot+'.json'))
const review=path.join(qa,'UIReview',label)
const report=read(path.join(review,'Report.txt'))
assert(report.includes('VIGIL_UI_REVIEW PASS')&&report.includes('errors=0'))
assert.equal(save.roster.length,7)
const items=new Map(json(path.join(root,'Content/Rules/items.json')).map(i=>[i.id,i]))
const slots=['weapon','head','body','hands','feet','charm']
const tiers=['Plain','Worked','Gilded','Imperial']
const grades={plain:[0,0,0,0,0,0,0],dressed:[3,2,1,3,2,1,3],imperial:[3,3,3,3,3,3,3]}
const output={label,fixture:imported[2],fighters:[]}
function countFaces(id,controls){
  const b=fs.readFileSync(path.join(stage,id+'.vga'))
  let cursor=0
  const int=()=>{cursor+=4;return b.readInt32LE(cursor-4)}
  const skip=()=>{const n=int();cursor+=n}
  skip();skip()
  const N=int()
  for(let n=0;n<N;n++){skip();cursor+=44}
  const counts=new Map(controls.map(p=>[p.index,0]))
  for(let n=int();n>0;n--){
    skip();cursor+=4
    for(let m=0;m<5;m++)skip()
    cursor+=44
    const v=int(),t=int(),base=cursor
    cursor+=96*v
    for(let k=0;k<t;k++){
      const a=base+96*int(),joint=b.readInt32LE(a+64)
      const c=base+96*int(),d=base+96*int()
      if(!counts.has(joint))continue
      assert.equal(b.readInt32LE(c+64),joint,id+' inconsistent rigid piece')
      assert.equal(b.readInt32LE(d+64),joint,id+' inconsistent rigid piece')
      counts.set(joint,counts.get(joint)+1)
    }
  }
  return Object.fromEntries(controls.map(p=>{
    assert(counts.get(p.index)>0,id+' empty '+p.key)
    return [p.key,counts.get(p.index)]
  }))
}
for(const [n,f] of save.roster.entries()){
  const expected=fixture.roster[n],id=expected.hero
  assert.equal(f.hero,id)
  assert.deepEqual(f.equipped,expected.equipped)
  const grade=grades[imported[2]][n],worn=[]
  let bits=0
  for(const [i,key] of slots.entries()){
    const uid=f.equipped[key]
    if(uid==null){assert.equal(grade,0);continue}
    const piece=f.bag.find(b=>b.uid===uid),rule=items.get(piece?.id)
    assert.equal(rule.slot,key)
    if(rule.hero)assert.equal(rule.hero,id)
    assert.equal(rule.grade,tiers[grade])
    bits|=tiers.indexOf(rule.grade)<<(i*2)
    worn.push(rule.name)
  }
  const data=json(path.join(stage,id+'.json'))
  const active=data.controls.filter(p=>{
    if(p.slot<0)return false
    const at=(bits>>(p.slot*2))&3
    return p.atLeast?at>=p.grade:at===p.grade
  })
  const faces=countFaces(id,active)
  const total=Object.values(faces).reduce((a,b)=>a+b,0)
  assert.equal(active.length,[1,9,17,24][grade],id+' visible piece count')
  const shot='0'+(n+2)+'_'+expected.look.face.toLowerCase()
  assert(report.split('\n').some(s=>s.includes(shot)&&s.includes('hero '+id)))
  const image=fs.readFileSync(path.join(review,shot+'.png'))
  assert(image.length>10000&&image.readUInt32BE(0)===0x89504e47)
  console.log(id,tiers[grade],bits,active.length+' attachments',total+' triangles',shot)
  output.fighters.push({id,grade:tiers[grade],gear:bits,worn,attachmentTriangles:faces,total,
    shot,sha256:createHash('sha256').update(image).digest('hex')})
}
console.log('VIGIL_EQUIPMENT_CHECK PASS',label)
if(process.argv.includes('--report')){
  fs.mkdirSync(path.join(here,'Checks'),{recursive:true})
  fs.writeFileSync(path.join(here,'Checks','equipment-'+imported[2]+'.json'),JSON.stringify(output,null,2)+'\n')
}
