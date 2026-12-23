/**
 * Join the independent offline checks to the successful Unreal import or
 * CheckOnly commandlet. Verify that the editor material references and runtime
 * motion bytes actually reached disk. List obsolete generated files, read-only.
 */
import fs from 'node:fs'
import path from 'node:path'
import assert from 'node:assert/strict'
import {createHash} from 'node:crypto'
import {fileURLToPath} from 'node:url'

const here=path.dirname(fileURLToPath(import.meta.url))
const project=path.resolve(here,'../..')
const stage=path.join(here,'Import')
const content=path.join(project,'Content/Actors')
const readJson=file=>JSON.parse(fs.readFileSync(path.join(stage,file+'.json'),'utf8'))
const proof=readJson('verify')
const hash=b=>createHash('sha256').update(b).digest('hex')
const labels=process.argv.slice(2).filter(s=>!s.startsWith('--'))
if(!labels.length)labels.push('Actors')
const lines=[]
let errors=0
for(const name of labels){
  assert(/^[a-zA-Z0-9_-]+$/.test(name))
  const log=fs.readFileSync(path.join(project,'Saved/BuildLogs',name+'.log'),'utf8')
  assert(/Vigil actor (import|check) complete/.test(log),name+' did not finish')
  assert(!/Fatal error|Ensure condition failed|Assertion failed|Vigil actor (check|import) failed/.test(log),name+' failed')
  errors+=(log.match(/Error:/g)??[]).length
  lines.push(...log.split(/\r?\n/).filter(s=>s.includes('VIGIL_')))
}
const fields=s=>Object.fromEntries([...s.matchAll(/(\w+)=([\d./-]+)/g)].map(m=>[m[1],m[2]]))
const last=text=>fields(lines.findLast(s=>s.includes(text))??'')
const expected={Textures:new Set(['T_C_Neutral','T_N_Neutral','T_M_Neutral']),Surfaces:new Set()}
const parents=['M_VigilActor','M_VigilCornea','M_VigilFragments']
for(const name of parents)expected.Surfaces.add(name)
const asset=(dir,name)=>fs.readFileSync(path.join(content,dir,name+'.uasset'))
const ids=new Set(proof.records.map(r=>r.id))
const packaged=fs.readdirSync(path.join(content,'Data')).filter(name=>name.startsWith('DA_')&&name.endsWith('.uasset')).map(name=>name.slice(3,-7))
assert.deepEqual(ids,new Set(packaged),'Run verify.mjs --report on the entire cast')
let checked=0,nativePoses=0,supportSamples=0
for(const rec of proof.records) {
  const id=rec.id
  const spec=readJson(id)
  const bytes=fs.readFileSync(path.join(stage,id+'.vga'))
  const data=asset('Data','DA_'+id)
  const motion=bytes.subarray(spec.meshBytes)
  assert.equal(spec.motionBytes,motion.length)
  assert(data.includes(motion),id+' serialized motion differs')
  assert(data.includes('SK_'+id),id+' mesh link')
  const mesh=asset('Meshes','SK_'+id)
  assert(mesh.includes('Rig_'+id),id+' skeleton link')
  const check=last('VIGIL_ACTOR_CHECK '+id+' PASS ')
  assert.equal(+check.bones,rec.bones,id+' joint count')
  assert.equal(+check.clips,rec.clips,id+' motion count')
  assert.equal(+check.props,rec.props,id+' prop count')
  assert(+check.poses>0,id+' missing native motion test')
  nativePoses+=+check.poses
  const details=last('VIGIL_ACTOR_LODS '+id+' ')
  const counts=String(details.triangles).split('/').map(Number)
  assert.equal(+details.levels,rec.lods.length+1,id+' level count')
  assert.equal(counts.length,+details.levels,id+' geometry levels')
  assert.equal(+details.materials,rec.materials,id+' slot count')
  for(const [i,requested] of [rec.triangles,...rec.lods.map(r=>r.triangles)].entries()){
    // The Unreal builder may discard degenerate faces.
    assert(counts[i]<=requested&&counts[i]>.99*requested,id+' triangle count at LOD '+i)
  }
  rec.native={poses:+check.poses,contacts:+check.contacts,triangles:counts,
    skeletonSha256:hash(asset('Rigs','Rig_'+id)),skeletalMeshSha256:hash(mesh),motionSha256:hash(motion)}
  if(rec.sounder){
    const oars=last('VIGIL_OAR_CHECK ')
    assert(+oars.samples===+check.poses&&+oars.corrected<=.5,id+' native oar grip')
    rec.native.oars={samples:+oars.samples,rawMm:+oars.raw,correctedMm:+oars.corrected}
  }
  if(rec.hour){
    const clock=last('VIGIL_HOUR_CHECK ')
    assert(+clock.samples===+check.poses&&+clock.needle<=1.5&&+clock.crank<=.5,id+' native clock or crank drift')
    rec.native.hour={samples:+clock.samples,needleMm:+clock.needle,crankMm:+clock.crank}
  }
  if(rec.keeper){
    const keeper=last('VIGIL_KEEPER_CHECK ')
    assert(+keeper.samples===+check.poses&&+keeper.contact<=1.5&&+keeper.grip<=.5,'Keeper contact or hand drift')
    rec.native.keeper={samples:+keeper.samples,contactMm:+keeper.contact,gripMm:+keeper.grip}
  }
  if(id==='drowned_oarsman'){
    const impact=last('VIGIL_DYNAMICS_CHECK ')
    assert(+impact.ticks===12 && +impact.light>21 && +impact.heavy>47 && +impact.guarded<+impact.perfect &&
      +impact.perfect<8 && +impact.spine>15,'oarsman hit during the overhead windup')
    rec.native.reaction=Object.fromEntries(Object.entries(impact).map(([k,v])=>[k,+v]))
    const gait=last('VIGIL_GAIT_CHECK ')
    assert(+gait.walkers===6 && +gait.minstride>=.08 && +gait.contact===45,'native marching phase or overhead contact')
    rec.native.formation={walkers:+gait.walkers,minStride:+gait.minstride,contactTick:+gait.contact}
  }
  if(rec.loadouts || ['drowned_oarsman','cinder_archer','bronze_sentinel','gilt_hound','marble_mourner','lamp_moth'].includes(id)){
    const pose=last('VIGIL_POSE_CHECK '+id+' ')
    assert(+pose.samples>0 && +pose.grip<.1 && +pose.mark<.1 && +pose.ankle<10,id+' impact pose or held socket deviation')
    rec.native.impact={samples:+pose.samples,contacts:+pose.contacts,gripMm:+pose.grip,markMm:+pose.mark,ankleMm:+pose.ankle}
  }
  if(rec.loadouts){
    const test=last('VIGIL_REST_CHECK '+id+' ')
    assert(+test.samples===453 && +test.pair<.1 && +test.ankle<.1 && +test.wrist<78 &&
      +test.floor>0 && +test.facing>.96,id+' Dawn grip, gaze, ankle or weapon height')
    rec.native.rest={samples:+test.samples,gripMm:+test.pair,ankleMm:+test.ankle,
      wristDegrees:+test.wrist,floorCm:+test.floor,facing:+test.facing}
  }
  if(id==='martim'){
    const test=last('VIGIL_SPEAR_CHECK ')
    assert(+test.samples===100 && +test.marker<.5 && +test.radial<.25 && +test.tiers<.1 && +test.close<100,'spear grip and combat arcs')
    rec.native.spear={samples:+test.samples,pointMm:+test.marker,radialMm:+test.radial,tierMm:+test.tiers,closeMm:+test.close}
  }
  if(id==='alchemist'){
    const tanks=last('VIGIL_TANK_CHECK ')
    assert(+tanks.cases===96 && rec.grip.tanks.samples>1000,'native paired reservoir combinations')
    rec.native.tanks={cases:+tanks.cases}
  }
  if(rec.loadouts){
    const grip=last('VIGIL_GRIP_CHECK '+id+' ')
    assert(+grip.primary<=.25,id+' native grip')
    assert(+grip.corrected<=Math.max(.3,+grip.raw),id+' native support IK')
    rec.native.grip={primaryMm:+grip.primary,samples:+grip.support,rawMm:+grip.raw,correctedMm:+grip.corrected}
    supportSamples+=+grip.support
  }
  for(const [i,mat] of spec.materials.entries()){
    const name='MI_'+id+'_'+String(i).padStart(2,'0')
    expected.Surfaces.add(name)
    assert(mesh.includes(name),id+' missing material '+name)
    const mi=asset('Surfaces',name)
    assert(parents.some(s=>mi.includes(s)),name+' unexpected parent')
    for(const key of ['base','orm','normal','glow','ao'])if(mat[key]){
      assert(mi.includes(mat[key]),name+' missing '+key+' texture reference')
      expected.Textures.add(mat[key])
    }
    checked++
  }
}
let bytes=0
const unused=[]
for(const [dir,names] of Object.entries(expected)) {
  const files=fs.readdirSync(path.join(content,dir)).filter(name=>name.endsWith('.uasset')).map(name=>name.slice(0,-7))
  for(const name of names)assert(files.includes(name),dir+' missing '+name)
  for(const name of files)if(!names.has(name)&&/^(T_[CMN]_[0-9a-f]{20}|MI_[a-z_]+_\d+)$/.test(name)){
    const file=path.join(content,dir,name+'.uasset')
    bytes+=fs.statSync(file).size
    unused.push(dir+'/'+name)
  }
}
Object.assign(proof.summary,{nativePoses,supportSamples,materialSlots:checked,textureAssets:expected.Textures.size})
console.log('Verified actor package contents',JSON.stringify(proof.summary))
console.log('Extra generated assets in actor folders',unused.length,'files',bytes,'bytes')
if(process.argv.includes('--list-unused'))for(const name of unused)console.log('  '+name)
assert(!errors,'Commandlet logged '+errors+' errors. Resolve them and rerun the commandlet before issuing a receipt.')
console.log('VIGIL_ACTOR_RECEIPT PASS')
if(process.argv.includes('--report')){
  fs.mkdirSync(path.join(here,'Checks'),{recursive:true})
  fs.writeFileSync(path.join(here,'Checks','actors.json'),JSON.stringify(proof,null,2)+'\n')
}
