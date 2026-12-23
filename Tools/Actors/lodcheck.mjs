/**
 * Compare decoded, skinned levels against their original exported surfaces.
 * Test facing front, three quarters and profile in an idle and a contact pose.
 * The chain and gear hidden at grade zero are validated by binding, separately.
 */
import fs from 'node:fs'
import path from 'node:path'
import {crc32} from 'node:zlib'
import assert from 'node:assert/strict'
import {weapons} from './weapons.mjs'
import {Vector3} from '../../../Threejs/node_modules/three/build/three.module.js'

export function checkLods({root,id,sections,bytes,meshEnd,props,bones,motions,pose,inverse,height,triangles,influenced}) {
  const raw=fs.readFileSync(path.join(root,id+'.vld'))
  let cursor=0
  const int=()=>{cursor+=4;return raw.readInt32LE(cursor-4)}
  const text=()=>{const length=int();assert(length>=0&&length<128);cursor+=length;return raw.toString('utf8',cursor-length,cursor)}
  assert.equal(text(),'VGL1')
  assert.equal(text(),id)
  assert.equal(int(),meshEnd)
  assert.equal(int()>>>0,crc32(bytes.subarray(0,meshEnd)),id+' stale LOD packet')
  const count=int()
  assert(count>=0&&count<=2)
  if(!count){assert.equal(raw.length,cursor);return []}

  for(const s of sections) {
    // A binary string is a lossless key even for seams with coincident positions
    // and different normals. Each vertex includes all four skin weights.
    s.vertices=new Map()
    for(let i=0;i<s.V;i++)s.vertices.set(bytes.toString('latin1',s.base+96*i,s.base+96*(i+1)),i)
    const full=new Uint32Array(s.T*3)
    for(let i=0;i<full.length;i++)full[i]=bytes.readUInt32LE(s.base+s.V*96+i*4)
    s.idx=[full]
  }
  const levels=[]
  for(let level=1;level<=count;level++) {
    const observed=new Set()
    assert.equal(int(),sections.length)
    let vertices=0,faces=0
    for(const s of sections) {
      const material=bytes.subarray(s.materialStart,s.base-8)
      assert(raw.subarray(cursor,cursor+material.length).equals(material),id+' LOD '+level+' material '+s.name)
      cursor+=material.length
      const V=int(),T=int()
      assert(V>=3&&V<=s.V&&T>0&&T<=s.T,id+' invalid LOD size '+s.name)
      vertices+=V
      faces+=T
      const remap=new Uint32Array(V)
      for(let i=0;i<V;i++){
        const key=raw.toString('latin1',cursor,cursor+96)
        assert(s.vertices.has(key),id+' altered LOD vertex or weight '+s.name)
        remap[i]=s.vertices.get(key)
        cursor+=96
      }
      const reduced=new Uint32Array(T*3),seen=new Uint8Array(V)
      for(let i=0;i<reduced.length;i++){
        const k=int()
        assert(k>=0&&k<V,id+' bad LOD index')
        reduced[i]=remap[k]
        if(seen[k])continue
        seen[k]=1
        const off=s.base+96*remap[k]
        for(let j=0;j<4;j++)if(bytes.readFloatLE(off+80+4*j)>0)observed.add(bytes.readInt32LE(off+64+4*j))
      }
      s.idx.push(reduced)
    }
    assert(faces<(levels.at(-1)?.triangles??triangles),id+' LOD progression')
    // Eudokia's primary is a parent of the flex segments and both cords.
    // The same holds for the animated links on the Warden's chain.
    for(const k of influenced){
      if(/^V_(Flex_|UpperCord|LowerCord|Chain_)/.test(bones[k].name))
        assert(observed.has(k),id+' missing '+bones[k].name+' at LOD '+level)
    }
    for(let k=bones.length-1;k>0;k--)if(observed.has(k))observed.add(bones[k].parent)
    for(const p of props)assert(observed.has(p.joint),id+' missing attachment '+p.key+' at LOD '+level)
    levels.push({vertices,triangles:faces,props:props.length})
  }
  assert.equal(cursor,raw.length)
  for(const s of sections)delete s.vertices

  const fight={martim:'sweep_3',toxotes:'shot_2',kandelaptes:'staff_sweep',varangian:'axe_2',spatharios:'sabre_2',melodos:'great_bell',alchemist:'wildfire',drowned_oarsman:'overhead',gilt_hound:'leap',bronze_sentinel:'chain_1',cinder_archer:'arrow',chain_warden:'slam',marble_mourner:'lament',lamp_moth:'singe',quadriga:'chariot_charge',porphyry_empress:'sunder',practice_post:'hit_heavy_f',bellfounder:'foundry_crush'}[id]
  // The snuffer rises to 6.598m, well above the Keeper's hood.
  const xs=levels.map(()=>[]), W=600,H=id==='keeper'?450:360,hide=new Set(props.filter(p=>p.grade>0||p.key==='flask').map(p=>p.joint))
  const probes=id==='practice_post'?[['idle'],['hit_heavy_f'],['post_ready'],['post_sweep',1.20],
    ['post_sweep',80/60],['post_overhead',.9],['post_overhead',1.4]]:
    id==='sounder'?[['idle'],['sounder_port',.30],['sounder_starboard',1.25],
    ['sounder_port_end',1.25],['sounder_breaker'],['sounder_scull',1.30]]:
    id==='horologist'?[['idle'],['hour_sweep',72/60],['hour_sweep_pair',99/60],
    ['hour_return',73/60],['hour_sight',78/60],['hour_noon',48/60],['hour_noon_reverse',128/60],
    ['hour_eclipse',1],['staggered',1.45]]:
    id==='keeper'?[['idle'],['walk_f',.3],['keeper_sweep',72/60],['keeper_sweep',93/60],
    ['keeper_tamp',78/60],['keeper_oil',96/60],['keeper_snuff',108/60],['keeper_snuff',185/60],
    ['keeper_draw',1.4],['keeper_open',1],['keeper_loss',75/60],['staggered',1.4]]:
    weapons[id]?[['idle'],[weapons[id].preview],['guard'],['charge'],['execute']]:[['idle'],[fight]]
  for(const [action,time] of probes){
    const a=motions.get(action),w=pose(a,time??(action==='hit_heavy_f'?4/60:a.contact>0?a.contact:a.duration*.5))
    const matrices=w.map((m,j)=>m.clone().multiply(inverse[j]))
    const p=new Vector3(),src=new Vector3(),tmp=new Vector3()
    for(const section of sections){
      const P=section.P=new Float32Array(section.V*3)
      for(let k=0;k<section.V;k++){
        let o=section.base+k*96
        src.set(bytes.readFloatLE(o),bytes.readFloatLE(o+4),bytes.readFloatLE(o+8))
        p.set(0,0,0)
        for(let m=0;m<4;m++){
          const weight=bytes.readFloatLE(o+80+4*m)
          if(weight<=0)continue
          const j=bytes.readInt32LE(o+64+4*m)
          if(hide.has(j)||bones[j].name.startsWith('V_Chain_')){p.set(0,0,0);break}
          p.addScaledVector(tmp.copy(src).applyMatrix4(matrices[j]),weight)
        }
        p.toArray(P,k*3)
      }
    }
    for(const yaw of [0,.65,1.57]){
      const st=sections[0].idx.map(()=>new Uint8Array(W*H)),sc=183/(height*100),s=Math.sin(yaw)*sc,c=Math.cos(yaw)*sc
      for(const q of sections){
        const P=q.P,xy=new Float32Array(q.V*2)
        for(let k=0;k<q.V;k++){
          xy[k*2]=P[k*3]*s+P[k*3+1]*c+W/2
          xy[k*2+1]=H*.77-P[k*3+2]*sc
        }
        for(let l=0;l<st.length;l++){
          const idx=q.idx[l],pixels=st[l]
          for(let j=0;j<idx.length;j+=3){
            const a=idx[j]*2,b=idx[j+1]*2,d=idx[j+2]*2
            const ax=xy[a],ay=xy[a+1],bx=xy[b],by=xy[b+1],dx=xy[d],dy=xy[d+1]
            const x0=Math.max(0,Math.ceil(Math.min(ax,bx,dx))),x1=Math.min(W-1,Math.floor(Math.max(ax,bx,dx)))
            const y0=Math.max(0,Math.ceil(Math.min(ay,by,dy))),y1=Math.min(H-1,Math.floor(Math.max(ay,by,dy)))
            if(x0>x1||y0>y1)continue
            const u=bx-ax,v=by-ay,f=dx-ax,h=dy-ay,den=u*h-f*v
            if(Math.abs(den)<1e-8)continue
            for(let y=y0;y<=y1;y++)for(let x=x0;x<=x1;x++){
              const h1=((x-ax)*h-(y-ay)*f)/den,h2=((y-ay)*u-(x-ax)*v)/den
              if(h1>=0&&h2>=0&&h1+h2<=1.00001)pixels[y*W+x]=1
            }
          }
        }
      }
      for(let l=1;l<st.length;l++){
        let diff=0,area=0
        for(let p=0;p<W*H;p++){diff+=st[0][p]^st[l][p];area+=st[0][p]|st[l][p]}
        assert(area>1000,id+' '+action+' empty projection')
        const difference=diff/area*100
        assert(difference<=2.6,id+' '+action+' LOD '+l+' silhouette mismatch '+difference+'% at '+yaw+' rad')
        xs[l-1].push(difference)
      }
    }
  }
  const round=n=>Math.round(n*1000)/1000
  levels.forEach((r,i)=>{
    const diff=xs[i]
    r.views=diff.length
    r.meanSilhouetteErrorPct=round(diff.reduce((v,k)=>v+k,0)/diff.length)
    r.peakSilhouetteErrorPct=round(Math.max(...diff))
  })
  console.log('  detail checks',id,levels.map(r=>r.triangles+' tris, peak '+r.peakSilhouetteErrorPct+'%').join(' | '))
  return levels
}
