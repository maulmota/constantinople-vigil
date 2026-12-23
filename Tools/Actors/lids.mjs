/**
 * Fit the eyelids to each face before import. All measurements are from the
 * actor's own lash margins in the unposed skin (UE centimetres). The original
 * head is untouched at rest. Four weights suffice for a two-axis corrective.
 */
import { T } from './interchange.mjs'
const profile=/^(?:[^_]+_)?(Skin|Lash[ _]line|Lower[ _]waterline|Sclera|Chestnut|Iris|Cornea|Lashes)$/i
const fade=t=>{t=Math.max(0,Math.min(1,t));return t*t*(3-2*t)}
const sample=(strip,y)=>{
  let w=0, x=0, z=0
  for(const p of strip) {
    if(Math.abs(p.y-y)>.49)continue
    const a=Math.exp(-((p.y-y)**2)/.017)
    x+=a*p.x;z+=a*p.z;w+=a
  }
  return w<.0001?null:{x:x/w,z:z/w}
}

// Eudokia's original lashes are alpha-tested strips. Their four corners
// must move together, even when the tips extend past the eyelid crease.
function fitCards(s,lash,water,pupils) {
  if(s.vertices.length!==560)throw Error('Expected 140 intact Eudokia lash cards')
  for(let i=0;i<s.vertices.length;i+=4) {
    const card=s.vertices.slice(i,i+4),side=card[0].y>0?1:0
    if(card.some(p=>(p.y>0?1:0)!==side))throw Error('Invalid lash quad order')
    const nearest=strip=>card.map(p=>({p,d:Math.min(...strip.map(t=>(t.x-p.x)**2+(t.y-p.y)**2+(t.z-p.z)**2))}))
      .sort((a,b)=>a.d-b.d).slice(0,2)
    const upper=nearest(lash[side]),lower=nearest(water[side])
    const high=upper[0].d+upper[1].d < lower[0].d+lower[1].d
    const roots=high?upper:lower
    const y=(roots[0].p.y+roots[1].p.y)*.5,hi=sample(lash[side],y),lo=sample(water[side],y)
    if(!hi||!lo)continue
    const gap=Math.max(0,hi.z-lo.z),seal=fade((gap+.01)/.18),pupil=pupils[side]
    const dz=seal*(high?-(gap*.83+.095):gap*.17+.04)
    const bulge=Math.max(0,pupil.x-(high?hi:lo).x+.06)*Math.exp(-((pupil.y-y)**2)/.66)
    const dx=seal*(.085+bulge+(high?Math.max(0,lo.x-hi.x)*.32:0))
    for(const p of card){p.dz=dz;p.dx=dx}
  }
}

export function readFace(sections) {
  const face=[]
  for(const s of sections) {
    const group=s.name.match(profile)?.[1].toLowerCase().replaceAll('_',' ')
    if(!group)continue
    const vertices=[]
    for(let j=0;j<s.V;j++) {
      const o=s.base+j*96
      const p={o,x:s.data.readFloatLE(o),y:s.data.readFloatLE(o+4),z:s.data.readFloatLE(o+8),index:j,dx:0,dz:0}
      vertices.push(p)
    }
    face.push({...s,group,vertices})
  }
  return face
}

export function fitLids(sections) {
  const face=readFace(sections)
  const lash=[[],[]],water=[[],[]],iris=[[],[]]
  for(const s of face)for(const p of s.vertices) {
    const side=p.y>0?1:0
    if(s.group==='lash line')lash[side].push(p)
    if(s.group==='lower waterline')water[side].push(p)
    if(s.group==='cornea')iris[side].push(p)
  }
  for(const strips of [lash,water,iris])if(strips.some(a=>a.length<6))throw Error('Missing eye reference')
  const pupils=iris.map(points=>points.reduce((a,b)=>a.x>b.x?a:b))
  for(const s of face) {
    if(!['skin','lash line','lower waterline','lashes'].includes(s.group))continue
    if(/^Eudokia_Lashes$/i.test(s.name)){fitCards(s,lash,water,pupils);continue}
    for(const p of s.vertices) {
      const side=p.y>0?1:0, pupil=pupils[side]
      if(Math.abs(p.y-pupil.y)>2.35 || Math.abs(p.z-pupil.z)>1.65 || p.x<pupil.x-2.1) continue
      const hi=sample(lash[side],p.y),lo=sample(water[side],p.y)
      if(!hi||!lo)continue
      const gap=Math.max(0,hi.z-lo.z),seal=fade((gap+.01)/.18)
      if(seal<=.001)continue
      // Upper eyelid carries most of the travel, bringing the lashes just
      // over the lower waterline. The crease rolls over the exposed cornea.
      const strand=s.group==='lashes'
      if(strand&&p.index>=886)continue
      const high=s.group==='skin'?p.z>=(hi.z+lo.z)*.5:strand?p.index<682:s.group==='lash line'
      const rim=high?hi:lo
      const d=Math.abs(p.z-rim.z)
      let weight=seal
      if(s.group==='skin') {
        weight*=1-fade((d-.095)/(high?.85:.61))
        weight*=1-fade((Math.abs(p.x-rim.x)-.52)/.31)
      }
      if(weight<.004)continue
      const cover=high?gap*.83+.095:gap*.17+.04
      const irisDelta=Math.max(0,pupil.x-rim.x+.06)*Math.exp(-((pupil.y-p.y)**2)/.66)
      p.dz=(high?-1:1)*weight*cover
      p.dx=weight*(.085+irisDelta+(high?Math.max(0,lo.x-hi.x)*.32:0))
    }
  }
  return face
}

export function bindLids(geometry,rig) {
  const sections=Array.from(geometry.groups.values(),g=>({
    name:g.mat.name,base:0,V:g.count,data:g.vertices.data()
  }))
  const face=fitLids(sections)
  const head=rig.index('head'),upper=[rig.index('lid_l'),rig.index('lid_r')]
  // A pair of short translations forms a corrective over the existing skin.
  // Keep both upper pivots. A shared lower and forward channel need no extra
  // keyframes. Nothing is added or moved on the surface at the open pose.
  const lower=rig.add('V_LidLower',head,new T.Matrix4())
  const front=rig.add('V_LidCurve',head,new T.Matrix4())
  let count=0
  for(const s of face)for(const p of s.vertices) {
    if(!p.dz&&!p.dx)continue
    const {data}=s,{o}=p
    if(data.readInt32LE(o+64)!==head || data.readFloatLE(o+80)<.999)
      throw Error('Unexpected eyelid influence in '+s.name)
    const vertical=Math.abs(p.dz)/2, bulge=p.dx/1.25, stock=1-vertical-bulge
    if(stock<.01 || bulge<0)throw Error('Invalid eyelid span in '+s.name)
    const lid=p.dz>0?lower:upper[p.y>0?1:0]
    data.writeInt32LE(lid,o+68)
    data.writeInt32LE(front,o+72)
    data.writeFloatLE(stock,o+80)
    data.writeFloatLE(vertical,o+84)
    data.writeFloatLE(bulge,o+88)
    count++
  }
  if(count<100) throw Error('Missing mobile eyelid surface')
  return count
}
