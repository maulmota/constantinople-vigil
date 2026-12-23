/** Confirm weapon physics and clip markers after the native-axis conversion. */
import assert from 'node:assert/strict'
const round=x=>Math.round(x*1000)/1000
const coords=p=>[p.x,p.y,p.z].map(round)

// Store each rigid attachment in local centimetres. Reconstruct the exact
// visible tier at contact after any shaft twist, slide or cover movement.
function survey({props,sections,bytes,inverse,size}){
  const parts=new Map()
  for(const p of props)if(p.key!=='flask'&&p.slot<=0)parts.set(p.joint,{...p,vertices:[]})
  for(const {base,V} of sections)for(let v=0;v<V;v++){
    const o=base+v*96,p=parts.get(bytes.readInt32LE(o+64))
    if(!p)continue
    assert(bytes.readFloatLE(o+80)>.9999,'weapon rig must have one parent per rigid vertex')
    const a=bytes.readFloatLE(o),b=bytes.readFloatLE(o+4),c=bytes.readFloatLE(o+8)
    const m=inverse[p.joint].elements
    for(let j=0;j<3;j++)p.vertices.push(m[j]*a+m[4+j]*b+m[8+j]*c+m[12+j])
  }
  for(const p of parts.values())assert(p.vertices.length,p.key+' has no attached vertices')
  const blank=()=>({front:-1e6,back:1e6,left:1e6,right:-1e6,low:1e6,high:-1e6,reach:0})
  const join=(a,b)=>{for(const k in a)a[k]=(['left','back','low'].includes(k)?Math.min:Math.max)(a[k],b[k])}
  return ()=>{
    const sweep=[blank(),blank(),blank(),blank()]
    function take(w){
      for(const {joint,slot,grade,atLeast,vertices:v} of parts.values()){
        if(w[joint].getMaxScaleOnAxis()<.001)continue
        const b=blank(),m=w[joint].elements
        for(let i=0;i<v.length;i+=3){
          const a=v[i],y=v[i+1],z=v[i+2]
          const f=(m[0]*a+m[4]*y+m[8]*z+m[12])*size
          const r=(m[1]*a+m[5]*y+m[9]*z+m[13])*size
          const u=(m[2]*a+m[6]*y+m[10]*z+m[14])*size
          b.reach=Math.max(b.reach,f*f+r*r)
          b.front=Math.max(b.front,f);b.back=Math.min(b.back,f)
          b.left=Math.min(b.left,r);b.right=Math.max(b.right,r)
          b.low=Math.min(b.low,u);b.high=Math.max(b.high,u)
        }
        b.reach=Math.sqrt(b.reach)
        for(let i=0;i<4;i++)if(slot<0||(atLeast?i>=grade:i===grade))join(sweep[i],b)
      }
    }
    function dimensions(){
      return sweep.map(b=>Object.fromEntries(Object.entries(b).map(([key,value])=>[key,round(value)])))
    }
    return {take,dimensions}
  }
}

export function checkWeapon({id,base,kit,get,pose,sockets,motions,bones,props,flex,...mesh}){
  assert.equal(base,kit.base,id+' rig')
  for(const m of ['weaponTip','weaponBase','handL','handR',...kit.markers])
    assert(sockets.has(m),id+' socket '+m)
  for(const k of ['L','R'])
    assert.equal(bones[sockets.get('hand'+k).joint].name,'hand_'+k.toLowerCase(),id+' hand socket must live on its hand')
  const cross=kit.slot==='crossbow',book=kit.slot==='codex'
  const joint=key=>props.find(p=>p.key===key)?.joint
  const prop=(k,parent)=>{
    const j=joint(k)
    assert(Number.isInteger(j)&&Number.isInteger(parent),id+' prop '+k)
    let ancestor=bones[j].parent
    while(ancestor>=0&&ancestor!==parent)ancestor=bones[ancestor].parent
    assert.equal(ancestor,parent,id+' detached child '+k)
    return j
  }
  const primary=joint('primary')
  assert(!flex.length&&!bones.some(b=>b.name==='V_LowerCord'||b.name==='V_UpperCord'),id+' old bow mechanism')
  if(kit.slot==='mattock')assert.equal(joint('secondary'),undefined,id+' old shield attached')
  const bolt=cross?prop('bolt',primary):-1
  if(cross)for(const key of ['lever','serving','claw','cordR','cordL','prodR','prodL'])prop(key,primary)
  if(book)for(const key of ['coverL','coverR','glassL','glassR','folioL','folioR'])prop(key,primary)
  if(book)assert.equal(bones[sockets.get('muzzle').joint].name,'index_03_r',id+' release must follow tracing finger')
  for(let grade=1;grade<=3;grade++){
    const g=props.find(p=>p.key==='arm_'+grade)
    assert(g?.atLeast&&g.slot===0&&g.grade===grade,id+' missing grade '+grade)
  }
  const contacts={},active={}
  const measure=survey({...mesh,props})
  if(kit.slot==='mattock'){
    const normal=motions.get('execute'),tucked=motions.get('execute_close')
    assert(normal&&tucked&&normal.contact>0&&normal.contact===tucked.contact&&
      normal.duration===tucked.duration&&normal.activeEnd===tucked.activeEnd,'mattock execution timing')
    for(const [name,motion] of [['execute',normal],['execute_close',tucked]]){
      const world=pose(motion,motion.contact),tip=get(world,'weaponTip')
      contacts[name]=coords(tip)
      const palm=get(world,'handL'),rear=get(world,'handR'),shaft=get(world,'support').sub(rear).normalize()
      assert(shaft.cross(palm.clone().sub(rear)).length()<.1,name+' gripped shaft drift')
    }
    assert(contacts.execute[0]>144&&contacts.execute_close[0]<144,'mattock reach split')
  }
  let samples=0,key=0,mid=0,minimum=1e8,maximum=-1e8,maxOpen=0,maxString=0,releaseDrift=0
  const local=(w,j,x,y,z)=>sockets.get('handL').offset.clone().set(x,y,z).applyMatrix4(w[j])
  function cordError(w){
    // The tip of the 346 mm steel bow follows an arc about the stock.
    // Compare it to the outer end of the served cord in both armatures.
    const cord=2.7+Math.sqrt(34.6**2-13.3**2)
    for(const side of ['R','L']){
      const j=joint('cord'+side)
      const a=local(w,j,0,0,cord)
      const b=local(w,joint('prod'+side),0,side==='R'?34.6:-34.6,0)
      maxString=Math.max(maxString,a.distanceTo(b),local(w,j,0,0,0).distanceTo(get(w,'boltNock')))
    }
  }
  for(const [name,[W,A,R]] of Object.entries(kit.strikes)){
    const clip=motions.get(name)
    assert(clip&&Math.abs(clip.contact*60-W)<.01&&Math.abs(clip.duration*60-W-A-R)<.01&&
      (clip.activeEnd<0||Math.abs(clip.activeEnd*60-W-A)<.01),name+' contact clock')
    const impact=pose(clip,W/60)
    const probe=(book||cross)&&!name.endsWith('_strike')&&!name.endsWith('_check')?'muzzle':'weaponTip'
    const point=get(impact,probe)
    contacts[name]=coords(point)
    const hull=measure(),ticks=[]
    for(let i=0;i<A;i++){
      const w=pose(clip,(W+i)/60)
      hull.take(w)
      ticks.push({tick:i,point:coords(get(w,probe)),left:coords(get(w,'handL')),right:coords(get(w,'handR'))})
    }
    const charged=['mattock_heavy','quarrel','palimpsest'].includes(name)
    if(charged){
      // Native TimeFor samples Contact at the replicated windup, then
      // retimes the active and recovery spans independently of this value.
      const atSeven=get(pose(clip,clip.contact),probe)
      assert(atSeven.distanceTo(point)<.03,name+' early release misaligned')
    }
    if(name==='mattock_heavy'){
      // Ground the cutting edge through the first two active ticks.
      for(const t of ticks.slice(0,2)){
        const [f,r,u]=t.point
        assert(Math.abs(f-165)<3&&Math.abs(r)<3&&u>-.25&&u<1.5,name+' ground contact '+t.point)
      }
    }
    active[name]={probe,dimensions:hull.dimensions(),ticks,early:charged?7:undefined}
    if(cross&&name!=='stock_strike'){
      const visible=t=>pose(clip,t/60)[bolt].getMaxScaleOnAxis()>.1
      assert(visible(W-1)&&!visible(W+A+Math.round(R*.25))&&visible(W+A+R-1),name+' bolt fails to leave and reseat')
      const reference=get(pose(motions.get('bolt_1'),motions.get('bolt_1').contact),'muzzle')
      releaseDrift=Math.max(releaseDrift,point.distanceTo(reference))
    }
    if(name==='pinning_roll'){
      for(const side of ['l','r','b']){
        const motion=motions.get(name+'_'+side)
        assert(motion&&Math.abs(motion.contact*60-W)<.01,name+' missing roll release for '+side)
        releaseDrift=Math.max(releaseDrift,get(pose(motion,motion.contact),'muzzle').distanceTo(point))
      }
    }
    for(let i=0;i<=2*(W+A+R);i++){
      const w=pose(clip,i/120)
      samples++
      if(cross)cordError(w)
      if(book){
        const opening=get(w,'pageL').distanceTo(get(w,'pageR'))
        assert(isFinite(opening)&&opening<135,name+' broken page hinge')
        maxOpen=Math.max(maxOpen,opening)
        continue
      }
      const rear=get(w,'handR'),palm=get(w,'handL')
      const u=get(w,cross?'leverGrip':'support')
      const error=cross?u.distanceTo(palm):u.clone().sub(rear).normalize().cross(palm.clone().sub(rear)).length()
      if(i%2)mid=Math.max(mid,error)
      else key=Math.max(key,error)
      const distance=rear.distanceTo(palm)
      minimum=Math.min(minimum,distance)
      maximum=Math.max(maximum,distance)
    }
  }
  const out={set:kit.slot,contacts,samples,...(cross?{stringGapMm:round(maxString*10),releaseDriftMm:round(releaseDrift*10)}:{}),
    ...(book?{pageWidthCm:round(maxOpen)}:
    {keyErrorMm:round(key*10),midpointErrorMm:round(mid*10),spanCm:[round(minimum),round(maximum)]})}
  console.log('  weapon set',id,JSON.stringify(out))
  if(book)assert(maxOpen>10,id+' codex never opens')
  else assert(key<.2&&mid<1.5,id+' hand separation '+key+' and '+mid+' cm')
  if(cross)assert(maxString<.10&&releaseDrift<.5,id+' string continuity or release drift')
  return {...out,active}
}
