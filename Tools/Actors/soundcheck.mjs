/** Independent native-centimetre tests for a two-stroke oar warning. */
import assert from 'node:assert/strict'
const round=x=>Math.round(x*1000)/1000
export function checkSounder({get,pose,sockets,motions}){
  const ends=['R','L']
  const markers=['head','chest','keel','bow',...ends.flatMap(k=>
    ['hand','grip','lock','blade','heel','top','ridge','vane'].map(s=>s+k))]
  for(const name of markers)assert(sockets.has(name),'sounder socket '+name)
  const moves={sounder_port:[75,9,6],sounder_starboard:[75,9,6],
    sounder_port_end:[75,9,96],sounder_starboard_end:[75,9,96],
    sounder_scull:[63,30,72],sounder_breaker:[84,9,72]}
  let maxHand=0,keyGrip=0,shaft=0,lock=0,rigid=0,probes=0,worst='',bladeContact=0
  for(const [name,c] of motions){
    const samples=Math.round(c.duration*120)
    for(let i=0;i<=samples;i++){
      const w=pose(c,i*c.duration/samples)
      for(const side of ends){
        const pivot=get(w,'lock'+side),grip=get(w,'grip'+side)
        const tip=get(w,'blade'+side),hand=get(w,'hand'+side)
        const error=hand.distanceTo(grip)
        if(maxHand<error){maxHand=error;worst=name+'@'+i}
        if(!(i&1))keyGrip=Math.max(keyGrip,error)
        lock=Math.max(lock,Math.abs(pivot.distanceTo(grip)-53.5),Math.abs(tip.distanceTo(pivot)-235))
        shaft=Math.max(shaft,Math.abs(tip.distanceTo(grip)-288.5))
        const dist=(name,x,y)=>Math.abs(pivot.distanceTo(get(w,name+side))-Math.hypot(x,y))
        rigid=Math.max(rigid,dist('heel',156.5,-9.2),dist('ridge',159,23.7),dist('top',220.8,31.5))
      }
      probes++
    }
  }
  assert(keyGrip<.02&&maxHand<1.5&&lock<.02&&shaft<.02&&rigid<.02,
    'oar grip or radius in cm '+JSON.stringify({keyGrip,maxHand,worst,lock,shaft,rigid}))
  let arc=0,seam=0,drive=0,warning=Infinity,span=Infinity
  const arcRadius=Math.sqrt(235*235-62*62)
  for(const [name,[windup,active,recovery]] of Object.entries(moves)){
    const c=motions.get(name)
    assert(c && Math.abs(c.duration*60-windup-active-recovery)<.01 &&
      Math.abs(c.contact*60-windup)<.01 && Math.abs(c.activeEnd*60-windup-active)<.01,name+' clock')
    if(name==='sounder_scull'){
      for(let i=0;i<=active;i++){
        const w=pose(c,(windup+i)/60)
        const theta=(15+135*i/active)*Math.PI/180
        for(const side of ends){
          const tip=get(w,'blade'+side),sign=side==='R'?1:-1
          arc=Math.max(arc,Math.hypot(tip.x-18-arcRadius*Math.cos(theta),
            tip.y-sign*(82.5+arcRadius*Math.sin(theta)),tip.z-42))
        }
      }
      continue
    }
    const safe=name.includes('port')?'L':name.includes('starboard')?'R':null
    if(safe) {
      const danger=safe==='L'?'R':'L'
      for(let tick=18;tick<=windup+active;tick++){
        const w=pose(c,tick/60)
        warning=Math.min(warning,get(w,'vane'+safe).z-get(w,'vane'+danger).z)
      }
      const w=pose(c,windup/60)
      span=Math.min(span,get(w,'blade'+safe).z-get(w,'blade'+danger).z)
    }
    for(let i=0;i<=active;i++)for(const side of ends)if(side!==safe){
      const tip=get(pose(c,(windup+i)/60),'blade'+side)
      bladeContact=Math.max(bladeContact,Math.hypot(tip.x-131.59027247,
        tip.y-(side==='R'?260:-260),tip.z))
    }
  }
  for(const [open,close] of [['port','starboard_end'],['starboard','port_end']]){
    const a=motions.get('sounder_'+open),b=motions.get('sounder_'+close)
    const w=pose(a,a.duration),next=pose(b,0)
    for(const key of markers)seam=Math.max(seam,get(w,key).distanceTo(get(next,key)))
  }
  const rowing=motions.get('walk')??motions.get('walk_f')
  assert(rowing&&Math.abs(rowing.duration-1.5)<.0001,'sounder missing rowing cycle')
  for(const side of ends){
    const catchX=get(pose(rowing,11/60),'blade'+side).x
    for(let i=11;i<=67;++i){
      const tip=get(pose(rowing,i/60),'blade'+side)
      drive=Math.max(drive,Math.abs(tip.x+(i-11)*4-catchX),Math.abs(tip.z))
    }
  }
  const report={probes,keyGripMm:round(keyGrip*10),maxGripMm:round(maxHand*10),worst,
    outboardMm:round(lock*10),gripToBladeMm:round(shaft*10),cornerMm:round(rigid*10),
    bladeMm:round(bladeContact*10),scullMm:round(arc*10),seamMm:round(seam*10),
    gateSignalCm:round(warning),raisedBladeCm:round(span),driveDriftMm:round(drive*10)}
  console.log('  sounder',JSON.stringify(report))
  assert(arc<.25&&bladeContact<.25&&seam<.1&&drive<.25,'sounder stroke geometry')
  assert(warning>=50&&span>=100,'sounder safe-side warning')
  return report
}
