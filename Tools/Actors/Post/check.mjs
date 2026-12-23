/** Check the staged motion bank, in Unreal XYZ centimetres, against rule ticks. */
import assert from 'node:assert/strict'
const round=x=>Math.round(x*100)/100

// Positions here are decoded UE centimetres (+X forward, -Y post left).
function checkDrill({get,pose,sockets,motions}){
  for(const name of ['drillAxle','drillTip'])assert(sockets.has(name),'missing '+name)
  const ready=motions.get('post_ready')
  assert(ready && (ready.flags&1),'guard post needs a looping park')
  const parked=get(pose(ready,0),'drillTip')
  assert(parked.y>45 && parked.z>5 && parked.z<24 && Math.abs(parked.x)<28,'pad must hang clear on the right')
  assert(get(pose(ready,ready.duration),'drillTip').distanceTo(parked)<.01,'ready seam')
  const checks={post_sweep:[72,9,84],post_overhead:[84,1,96]}
  let contacts=0,hidden=0,maxError=0,maxPivot=0
  for(const [name,clip] of motions){
    if(name==='post_ready')continue
    if(!Object.hasOwn(checks,name)){
      for(const phase of [0,.5,1]){
        const at=pose(clip,clip.duration*phase)
        assert(get(at,'drillTip').distanceTo(get(at,'drillAxle'))<.005,name+' deployed arm')
        hidden++
      }
      continue
    }
    const [w,a,r]=checks[name]
    for(const [time,tick] of [[clip.contact,w],[clip.activeEnd,w+a],[clip.duration,w+a+r]])
      assert(Math.abs(time*60-tick)<.001,name+' timing')
    for(let n=0;n<=w+a+r;n++){
      const at=pose(clip,n/60)
      const axle=get(at,'drillAxle'),tip=get(at,'drillTip')
      maxPivot=Math.max(maxPivot,Math.hypot(axle.x,axle.y,axle.z-115))
      assert(tip.z>=5 && tip.distanceTo(axle)<255.01,name+' clearance '+n)
      if(n===0||n===w+a+r)assert(tip.distanceTo(parked)<.01,name+' park at '+n)
      if(n===30)assert(a===1 ? tip.z>295 : Math.abs(tip.z-115)<.01 && tip.y>210,name+' tell')
      if(n<w||n>=w+a)continue
      const angle=(a===1?0:-55+(n-w)*13.75)*Math.PI/180
      maxError=Math.max(maxError,Math.hypot(tip.x-255*Math.cos(angle),tip.y+255*Math.sin(angle),tip.z-115))
      contacts++
    }
  }
  assert(contacts===10 && maxError<.01 && maxPivot<.01,'drill path or axle error in cm '+[contacts,maxError,maxPivot])
  return {contacts,hidden,maxErrorMm:round(10*maxError),maxPivotMm:round(10*maxPivot)}
}

export function checkPost({get,pose,sockets,motions,floor,top}){
  const names=['footL','footR','handL','handR','head','chest','strike']
  for(const name of names)assert(sockets.has(name),'missing post socket '+name)
  assert(Math.abs(floor)<.1 && top>=180 && top<=185,'post must rest on pavement and match the practice capsule')
  const t0=pose(motions.get('idle'),0)
  const origin=get(t0,'strike')
  assert(Math.abs(origin.z-127)<.06 && Math.abs(origin.x-28.2)<.06,'sun centre must follow the struck surface')
  let peakBaseShift=0,probes=0
  const peak={},checks={hit_light:11,hit_heavy:20,staggered:192,executed:20}
  for(const [key,n] of Object.entries(checks)){
    peak[key]={}
    for(const [side,d] of Object.entries({f:[-1,0],b:[1,0],r:[0,-1],l:[0,1]})){
      const name=key+'_'+side,clip=motions.get(name)
      assert(clip && Math.abs(clip.duration*60-n)<.01,name+' rule clock')
      let furthest=0,settle=0,armLag=0,crossed=false
      for(let i=0;i<=n;i++){
        const at=pose(clip,i/60)
        probes++
        for(const foot of ['footL','footR']){
          const p=get(at,foot)
          peakBaseShift=Math.max(peakBaseShift,Math.abs(p.z),p.distanceTo(get(t0,foot)))
        }
        const delta=get(at,'strike').sub(origin)
        const distance=d[0]*delta.x+d[1]*delta.y
        if(i<Math.min(12,n/2))furthest=Math.max(furthest,distance)
        crossed ||= distance<-.5
        armLag=Math.max(armLag,Math.abs(get(at,'handL').distanceTo(get(at,'head'))-get(t0,'handL').distanceTo(get(t0,'head'))))
        settle=delta.length()
      }
      assert(furthest>2 && furthest<30 && armLag>.2,name+' must recoil with delayed arm travel, peak cm '+furthest+', lag '+armLag)
      assert(key==='staggered'||crossed,name+' spring must overshoot')
      assert(settle<.03,name+' must settle by end, residual cm '+settle)
      peak[key][side]=round(furthest)
    }
  }
  for(const d of 'fblr')
    assert(peak.hit_light[d]<peak.hit_heavy[d] && peak.hit_heavy[d]<peak.executed[d],d+' force progression')
  const pinned=motions.get('pin')
  assert(pinned && Math.abs(pinned.duration*60-8)<.01,'execution reservation must last eight ticks')
  for(let n=0;n<=8;n++){
    const p=pose(pinned,n/60)
    probes++
    for(const foot of ['footL','footR'])peakBaseShift=Math.max(peakBaseShift,get(p,foot).distanceTo(get(t0,foot)))
    assert(get(p,'head').x<get(t0,'head').x-5,'head must dip during pin')
  }
  assert(peakBaseShift<.001,'iron footing moved '+peakBaseShift+' cm')
  const drill=checkDrill({get,pose,sockets,motions})
  const result={probes,baseShiftMm:round(peakBaseShift*10),strikeCm:origin.toArray().map(round),recoilCm:peak,drill}
  console.log('  practice post',JSON.stringify(result))
  return result
}
