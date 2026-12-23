import assert from 'node:assert/strict'
import {readFace} from './lids.mjs'
// Orthographic software depth test for the visible eye opening. The evaluator
// samples side views because a front view alone can miss an exposed iris.
function measure(face,side) {
  const eye=face.find(s=>s.group==='cornea')
  const anchor=eye.vertices.filter(p=>p.y*side>0).reduce((a,b)=>a.x>b.x?a:b)
  function aperture(amount,yaw=0){
    const width=190,height=110,step=42,d=new Float32Array(width*height).fill(-99),g=new Uint8Array(width*height)
    const c=Math.cos(yaw),s=Math.sin(yaw)
    for(const q of face){
      // Empty space in an alpha lash card cannot conceal an open eye.
      if(q.group==='cornea'||q.name==='Eudokia_Lashes')continue
      const k=q.group==='sclera'?1:(q.group==='iris'||q.group==='chestnut')?2:0
      const P=q.vertices.map(p=>{
        const x=p.x+amount*p.dx-anchor.x-(k?.106*amount:0), y=p.y-anchor.y
        return [(y*c-x*s)*step+width/2,(p.z+amount*p.dz-anchor.z)*step+height/2,x*c+y*s]
      })
      for(let tri=0;tri<q.T;tri++){
        const o=q.base+q.V*96+tri*12,bytes=q.data
        const a=P[bytes.readUInt32LE(o)],b=P[bytes.readUInt32LE(o+4)],e=P[bytes.readUInt32LE(o+8)]
        const x0=Math.max(0,Math.ceil(Math.min(a[0],b[0],e[0]))),x1=Math.min(width-1,Math.floor(Math.max(a[0],b[0],e[0])))
        const y0=Math.max(0,Math.ceil(Math.min(a[1],b[1],e[1]))),y1=Math.min(height-1,Math.floor(Math.max(a[1],b[1],e[1])))
        if(x0>x1||y0>y1)continue
        const u=b[0]-a[0],v=b[1]-a[1],f=e[0]-a[0],h=e[1]-a[1],den=u*h-f*v
        if(Math.abs(den)<1e-5)continue
        for(let y=y0;y<=y1;y++)for(let x=x0;x<=x1;x++){
          const h1=((x-a[0])*h-(y-a[1])*f)/den,h2=((y-a[1])*u-(x-a[0])*v)/den
          if(h1<0||h2<0||h1+h2>1.000001)continue
          const z=a[2]+h1*(b[2]-a[2])+h2*(e[2]-a[2]),idx=y*width+x
          if(z>d[idx]){d[idx]=z;g[idx]=k}
        }
      }
    }
    return [g.reduce((a,t)=>a+(t===1),0),g.reduce((a,t)=>a+(t===2),0)]
  }
  return [-.35,0,.35].map(yaw=>[0,.5,1].map(a=>aperture(a,yaw)))
}

export function checkLids(id,bones,sections,bytes) {
  const face=readFace(sections.map(s=>({...s,data:bytes})))
  // Read the packed influences back from the packet and round them to 8 bits.
  // This also catches mistakes in the vertex stride and in the control names.
  let weighted=0
  for(const s of face)for(const p of s.vertices) {
    for(let j=0;j<4;j++) {
      const w=Math.round(255*bytes.readFloatLE(p.o+80+4*j))/255
      const {name}=bones[bytes.readInt32LE(p.o+64+4*j)]
      if(name==='lid_l'||name==='lid_r')p.dz-=2*w
      if(name==='V_LidLower')p.dz+=2*w
      if(name==='V_LidCurve')p.dx+=1.25*w
    }
    if(p.dz||p.dx)weighted++
  }
  assert(weighted>100,id+' no eyelid weights')
  const cards=face.find(s=>s.name==='Eudokia_Lashes')
  let lashCards
  if(cards){
    assert(cards.V===560 && cards.T===280,id+' missing groom strips')
    lashCards={upper:0,lower:0,corner:0}
    for(let q=0;q<140;q++){
      const o=cards.base+cards.V*96+q*24
      const quad=new Set(Array.from({length:6},(_,j)=>bytes.readUInt32LE(o+j*4)))
      assert(quad.size===4 && [...quad].every(n=>Math.floor(n/4)===q),id+' broken groom ordering')
      const strip=cards.vertices.slice(q*4,q*4+4),root=strip[0]
      assert(strip.every(p=>p.dz===root.dz&&p.dx===root.dx),id+' stretched lash card')
      lashCards[root.dz>0?'lower':root.dz<0?'upper':'corner']++
    }
    assert(lashCards.corner<28,id+' missing lash attachment')
  }
  let exposed=0
  for(const side of [-1,1])for(const [open,half,shut] of measure(face,side)){
    const area=open[0]+open[1]
    assert(open[1]>350 && half[1]>0 && half[1]<open[1],id+' eyelid trajectory')
    assert(shut[1]===0,id+' iris visible under closed lid')
    exposed=Math.max(exposed,shut[0]/area)
  }
  assert(exposed<.01,id+' visible sclera at closure '+exposed)
  return {weighted,views:6,maxExposurePct:Math.round(exposed*10000)/100,lashCards}
}
