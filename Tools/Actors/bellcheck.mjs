/** Independent verification of exported hammer geometry against the attack clocks. */
import assert from 'node:assert/strict'
const round=x=>Math.round(x*1000)/1000

export function checkFoundry({get,pose,sockets,motions}){
  const required=['head','chest','rim','rimFront','rimRight','handR','handL','weaponBase',
    'weaponTip','mallet_head','strike','footL','footR','crack','clapper','furnace']
  for(const name of required)assert(sockets.has(name),'foundry socket '+name)
  const moves={foundry_toll:[90,6,6],foundry_echo:[81,6,57],
    foundry_crush:[75,9,72],foundry_sweep:[60,21,54]}
  let grip=0,bulb=0,probes=0
  for(const [name,clip] of motions) {
    const frames=Math.round(120*clip.duration)
    for(let i=0;i<=frames;i++){
      const p=pose(clip,i*clip.duration/frames)
      const centre=get(p,'mallet_head')
      grip=Math.max(grip,Math.abs(centre.distanceTo(get(p,'handR'))-181))
      for(const key of ['weaponTip','strike'])bulb=Math.max(bulb,Math.abs(centre.distanceTo(get(p,key))-31.5))
      probes++
    }
  }
  assert(grip<.02 && bulb<.02,'foundry moving grip or bulb radius '+[grip,bulb])
  let first,again,lipError=0,crushError=0,reach=0,angle=0
  for(const [name,[windup,active,recovery]] of Object.entries(moves)){
    const c=motions.get(name)
    assert(c && Math.abs(c.duration*60-windup-active-recovery)<.01 &&
      Math.abs(c.contact*60-windup)<.01 && Math.abs(c.activeEnd*60-windup-active)<.01,name+' clock')
    const w=pose(c,windup/60)
    const hit=get(w,'strike')
    if(name==='foundry_crush'){
      crushError=Math.hypot(hit.x-335,hit.y,hit.z)
      assert(crushError<1,'hammer impact misses stone by '+crushError+' cm')
    } else if(name==='foundry_sweep'){
      for(let n=0;n<=active;n++){
        const s=get(pose(c,(windup+n)/60),'strike')
        reach=Math.max(reach,Math.abs(Math.hypot(s.x,s.y)-440))
        angle=Math.max(angle,Math.abs(Math.atan2(-s.y,s.x)*180/Math.PI-(-105+120*n/active)))
      }
      assert(reach<1 && angle<.4,'sweep contact error '+reach+' cm, angle '+angle+' degrees')
    } else {
      const anchor=get(w,'rim')
      const front=get(w,'rimFront').sub(anchor)
      const right=get(w,'rimRight').sub(anchor)
      const normal=front.clone().cross(right).normalize()
      const delta=hit.clone().sub(anchor)
      lipError=Math.max(lipError,Math.abs(delta.length()-110),Math.abs(delta.dot(normal)))
      assert(lipError<.5,name+' impact off bell lip '+lipError+' cm')
      if(name==='foundry_toll')first=pose(c,c.duration)
      else again=pose(c,0)
    }
  }
  const seam=Math.max(...required.map(name=>get(first,name).distanceTo(get(again,name))))
  assert(seam<.5,'toll / echo transition gap '+seam+' cm')
  const result={probes,gripErrorMm:round(grip*10),bulbErrorMm:round(bulb*10),
    lipErrorMm:round(lipError*10),crushErrorMm:round(crushError*10),
    sweepReachErrorMm:round(reach*10),sweepYawErrorDeg:round(angle),pairSeamMm:round(seam*10)}
  console.log('  bellfounder',JSON.stringify(result))
  return result
}
