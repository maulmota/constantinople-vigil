import assert from 'node:assert/strict'

// This reader evaluates the converted packet in UE centimetres. Recreate
// authored impact geometry independently of both the rig writer and host.
const clocks={
  keeper_sweep:[72,22,72],keeper_tamp:[78,8,76],keeper_oil:[84,25,84],
  keeper_snuff:[108,1,119],keeper_open:[60,18,36],keeper_loss:[75,6,78]
}
const tags=('head face gaze glint chest slit handR handL cuffR cuffL wristR wristL footR footL '+
  'snuffGrip snuffSupport snuffButt snuffRim snuffTip weaponBase weaponTip').split(' ')
const mm=n=>Math.round(n*10000)/1000
const dist=(p,x,y,z)=>Math.hypot(p.x-x,p.y-y,p.z-z)

export function checkKeeper({get,pose,sockets,motions,bones}){
  for(const key of tags)assert(sockets.has(key),'missing Keeper marker '+key)
  for(const key of 'idle walk_f spawn hit_light hit_heavy executed staggered death keeper_draw'.split(' '))
    assert(motions.has(key),'missing Keeper clip '+key)
  for(const key of 'shutterR shutterL sashR sashL hemR hemL gaze snuffer'.split(' '))
    assert(bones.some(b=>b.name===key),'missing Keeper control '+key)
  const tool=bones.find(b=>b.name==='snuffer')
  assert.equal(bones[tool.parent].name,'handR','snuffer must stay in the right hand')
  const at=(name,tick)=>pose(motions.get(name),tick/60)
  const draw=motions.get('keeper_draw')
  assert((draw.flags&1)&&Math.abs(draw.duration-2)<.0001,'watching must loop every 120 ticks')
  assert(Math.abs(motions.get('staggered').duration-3)<.0001,'jam clock')
  for(const [name,[w,a,r]] of Object.entries(clocks)){
    const c=motions.get(name)
    assert(c&&!(c.flags&1)&&Math.abs(c.duration*60-w-a-r)<.01&&Math.abs(c.contact*60-w)<.01&&
      Math.abs(c.activeEnd*60-w-a)<.01,name+' clock')
  }
  let samples=0,grip=0,cuff=0,spacing=0,contact=0,brace=0,marks=0,steps=0,slide=0,floor=0,seam=0
  for(const [name,c] of motions){
    const frames=Math.round(c.duration*120)
    for(let n=0;n<=frames;n++){
      const world=pose(c,c.duration*n/frames)
      const p=get(world,'snuffGrip'),q=get(world,'snuffTip')
      const d=q.clone().sub(p).normalize()
      grip=Math.max(grip,p.distanceTo(get(world,'handR')),p.distanceTo(get(world,'weaponBase')),q.distanceTo(get(world,'weaponTip')))
      for(const k of ['L','R'])cuff=Math.max(cuff,get(world,'wrist'+k).distanceTo(get(world,'cuff'+k)))
      for(const [socket,cm] of [['snuffSupport',-48],['snuffButt',-76],['snuffTip',280],['snuffRim',242]])
        spacing=Math.max(spacing,get(world,socket).distanceTo(p.clone().addScaledVector(d,cm)))
      samples++
    }
  }
  // The shaft and both hands share the same offset from the stroke tangent.
  for(const tamp of [false,true]){
    const n=tamp?8:22
    for(let k=0;k<=2*(n-1);k++){
      const t=k/2,angle=(tamp?0:-72+144*t/21)*Math.PI/180
      const s=Math.sin(angle),c=Math.cos(angle)
      const world=at(tamp?'keeper_tamp':'keeper_sweep',(tamp?78:72)+t)
      for(const [name,axial] of [['snuffGrip',0],['snuffSupport',-48],['snuffRim',242],['snuffTip',280]]){
        const r=72+Math.sqrt(280**2-(tamp?162:40)**2)*axial/280
        const h=(tamp?165:122)-(tamp?162:40)*axial/280
        contact=Math.max(contact,dist(get(world,name),r*c+25*s,25*c-r*s,h))
      }
      brace=Math.max(brace,get(world,'snuffSupport').distanceTo(get(world,'handL')))
      marks++
    }
  }
  for(const tick of [84,96,108]){
    const world=at('keeper_oil',tick)
    contact=Math.max(contact,dist(get(world,'snuffGrip'),51,92,114),
      dist(get(world,'snuffRim'),99.4,116.2,114+242*Math.sqrt(.95)))
    marks++
  }
  for(let n=216;n<=230;n++){
    const world=at('keeper_snuff',n/2)
    contact=Math.max(contact,dist(get(world,'snuffGrip'),75.0930509322,52.5,398.2),
      dist(get(world,'snuffTip'),160,0,659.8))
    marks++
  }
  // The host, not root motion, translates the body by 460 cm in four steps.
  for(let j=0;j<4;j++){
    const side=j%2?'footL':'footR',begin=132+j*24
    const p=get(at('keeper_snuff',begin),side)
    for(let k=0;k<=48;k++){
      const q=get(at('keeper_snuff',begin+k/2),side)
      q.x-=k*460/192
      slide=Math.max(slide,q.distanceTo(p))
      floor=Math.max(floor,Math.abs(q.z))
      steps++
    }
  }
  const end=at('keeper_snuff',228),start=at('keeper_draw',0),loop=at('keeper_draw',120)
  for(const tag of tags)seam=Math.max(seam,get(end,tag).distanceTo(get(start,tag)),get(loop,tag).distanceTo(get(start,tag)))
  const result={samples,marks,steps,gripMm:mm(grip),braceMm:mm(brace),cuffMm:mm(cuff),lengthErrorMm:mm(spacing),
    contactMm:mm(contact),retreatSlideMm:mm(slide),groundErrorMm:mm(floor),joinMm:mm(seam)}
  console.log('  Keeper checks',JSON.stringify(result))
  assert(grip<.05&&brace<.05&&spacing<.05,'detached snuffer')
  assert(cuff<.5,'Keeper wrist or cuff detached')
  assert(contact<.15,'incorrect snuffer sweep, tamp, oil or pendant contact')
  assert(slide<.15&&floor<.2,'Keeper loses contact with floor during retreat')
  assert(seam<.2,'retreat or draw pose discontinuity')
  return result
}
