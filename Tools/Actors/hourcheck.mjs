import assert from 'node:assert/strict'

// Measurements use centimetres in the converted Unreal frame. A positive
// simulation angle turns the needle toward the keeper's left, negative UE Y.
const clocks={
  hour_sweep:[72,28,78],hour_sweep_pair:[72,28,6],hour_return:[60,28,90],
  hour_sight:[78,6,72],hour_noon:[168,1,81],hour_noon_reverse:[168,1,81],
  hour_eclipse:[48,24,48]
}
const names=('head chest handR handL gripR gripL keyGrip pawlGrip wristR wristL cuffR cuffL '+
  'axis sun moon pivot heel needle lens ratchet tooth caughtTooth kneeR kneeL star0 star1 star2').split(' ')
const mm=n=>Math.round(n*10000)/1000
const diff=(point,x,y,z)=>Math.hypot(point.x-x,point.y-y,point.z-z)
const radius=p=>Math.hypot(p.x,p.y)
const unit=n=>Math.max(0,Math.min(n,1))

export function checkHour({get,pose,sockets,motions,bones}){
  for(const n of names)assert(sockets.has(n),'missing horologist marker '+n)
  for(const n of 'idle walk_f staggered death spawn hit_light hit_heavy executed'.split(' '))
    assert(motions.has(n),'missing horologist motion '+n)
  const at=(name,tick)=>pose(motions.get(name),tick/60)
  const idle=at('idle',0)
  for(const [name,p] of Object.entries({axis:[0,0,315],pivot:[0,0,104],tooth:[98,0,142],ratchet:[0,0,142]}))
    assert(diff(get(idle,name),...p)<.25,'incorrect idle '+name)
  let palm=0,cuff=0,stowed=0,samples=0,blade=0,checks=0,join=0,indexError=0,starError=0
  const stow=new Set(['idle','walk_f','walk','staggered','stagger','hour_noon','hour_noon_reverse'])
  for(const [name,c] of motions) {
    const count=Math.round(c.duration*120)
    for(let n=0;n<=count;n++){
      const world=pose(c,c.duration*n/count)
      for(const side of ['R','L']){
        const hand=get(world,'hand'+side)
        palm=Math.max(palm,hand.distanceTo(get(world,'grip'+side)),
          hand.distanceTo(get(world,side==='R'?'keyGrip':'pawlGrip')))
        cuff=Math.max(cuff,get(world,'wrist'+side).distanceTo(get(world,'cuff'+side)))
      }
      if(stow.has(name))stowed=Math.max(stowed,radius(get(world,'needle')))
      samples++
    }
  }
  assert(palm<.05,'detached winding handle '+mm(palm)+'mm')
  assert(cuff<.35,'floating sleeve '+mm(cuff)+'mm')
  assert(stowed<=116.15,'exposed folded blade '+stowed+'cm')
  const checkBlade=(world,a)=>{
    const angle=a*Math.PI/180,x=Math.cos(angle),y=-Math.sin(angle)
    for(const [n,r] of [['pivot',0],['heel',100],['needle',350],['lens',350]]){
      const error=diff(get(world,n),x*r,y*r,104)
      assert(error<.15,n+' misses contact '+a+' by '+mm(error)+'mm')
      blade=Math.max(blade,error)
    }
    checks++
  }
  // Read the actual local orientation, stripping out the movement of the
  // thorax so its follow-through cannot count as the ratchet or star turn.
  const local=(world,n)=>{
    const j=sockets.get(n).joint
    return world[bones[j].parent].clone().invert().multiply(world[j])
  }
  for(const [name,[w,a,r]] of Object.entries(clocks)){
    const c=motions.get(name)
    assert(c&&Math.abs(c.duration*60-w-a-r)<.01&&Math.abs(c.contact*60-w)<.01&&
      Math.abs(c.activeEnd*60-w-a)<.01,name+' clock')
    if(name.startsWith('hour_noon')){
      const zero=at(name,0),base=local(zero,'ratchet').invert()
      for(let n=0;n<=168;n++){
        const world=at(name,n),m=local(world,'ratchet').multiply(base).elements
        const angle=Math.atan2(-m[1],m[0])*180/Math.PI
        const sign=name.endsWith('reverse')?-1:1
        indexError=Math.max(indexError,Math.abs(angle-sign*30*unit(n/48)))
        for(let k=0;k<3;k++){
          const stop=88+40*k
          if(n>stop-6&&n<stop)continue
          const t='star'+k,rot=local(world,t).multiply(local(zero,t).invert()).elements
          starError=Math.max(starError,Math.abs(rot[0]-(n<stop?1:-1)))
        }
      }
      continue
    }
    if(name==='hour_eclipse')continue
    const back=name==='hour_return',start=back?0:w,last=name==='hour_sweep_pair'?106:w+a-1
    for(let step=2*start;step<=2*last;step++){
      const tick=step*.5,angle=(back?-1:1)*(-78+156*unit((tick-w)/(a-1)))
      checkBlade(at(name,tick),name==='hour_sight'?0:angle)
    }
  }
  assert(indexError<.1,'noon ratchet drift '+indexError+' degrees')
  assert(starError<.01,'a shutter misses its scheduled stop')
  const end=at('hour_sweep_pair',106),start=at('hour_return',0)
  for(const n of names)join=Math.max(join,get(end,n).distanceTo(get(start,n)))
  assert(join<.10,'paired sweep discontinuity '+mm(join)+'mm')
  const kneel=at('staggered',100)
  const chest=get(kneel,'chest').z
  assert(Math.abs(chest-120)<9,'unreachable chest during jam')
  for(const side of ['R','L'])assert(Math.abs(get(kneel,'knee'+side).z)<.5,'unsupported kneeling leg')
  const result={samples,checks,palmMm:mm(palm),wristMm:mm(cuff),needleMm:mm(blade),stopMm:mm(join),
    stowedCm:+stowed.toFixed(3),jamHeightCm:+chest.toFixed(3),indexErrorDegrees:+indexError.toFixed(4)}
  console.log('  hour checks',JSON.stringify(result))
  return result
}
