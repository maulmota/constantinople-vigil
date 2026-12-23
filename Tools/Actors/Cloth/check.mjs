/** QueenLow frame 07, Irene's left dodge at tick 15. Reproject the staged
 * skinned surfaces at the problem camera, with and without the extra folds.
 * The check deliberately uses the native packet, independently of author.py. */
import assert from 'node:assert/strict'
import fs from 'node:fs'
import {Matrix4,Vector3} from '../../../../Threejs/node_modules/three/build/three.module.js'

const degree=Math.PI/180
const angle=-95.277302*degree,pitch=-12.126092*degree
const eye=new Vector3(-8.459,395.304,291.365)
const axis=new Vector3(Math.cos(angle)*Math.cos(pitch),Math.sin(angle)*Math.cos(pitch),Math.sin(pitch))
const right=new Vector3(-Math.sin(angle),Math.cos(angle),0)
const up=axis.clone().cross(right)
const focal=960/Math.tan(86.77*degree*.5)
const width=64,height=72,x0=752,y0=860

function cover(buffer,a,b,c){
  const determinant=(b.x-a.x)*(c.y-a.y)-(c.x-a.x)*(b.y-a.y)
  if(Math.abs(determinant)<1e-8)return
  const left=Math.max(0,Math.ceil(Math.min(a.x,b.x,c.x))),top=Math.max(0,Math.ceil(Math.min(a.y,b.y,c.y)))
  const r=Math.min(width-1,Math.floor(Math.max(a.x,b.x,c.x))),bottom=Math.min(height-1,Math.floor(Math.max(a.y,b.y,c.y)))
  for(let y=top;y<=bottom;y++)for(let x=left;x<=r;x++){
    const u=((x-a.x)*(c.y-a.y)-(c.x-a.x)*(y-a.y))/determinant
    const v=((b.x-a.x)*(y-a.y)-(x-a.x)*(b.y-a.y))/determinant
    if(u<0||v<0||u+v>1)continue
    const i=y*width+x
    buffer[i]=Math.max(buffer[i],a.z*(1-u-v)+b.z*u+c.z*v)
  }
}

export function checkRobe({bytes,bones,sections,pose,inverse,motions,size}){
  const offsets=JSON.parse(fs.readFileSync(new URL('./melodos.json',import.meta.url),'utf8')).offsets.dodge_l??{}
  const surfaces=sections.filter(s=>['Vigil Garment','Hide','Hose','Cobbler'].includes(s.name))
  assert.equal(surfaces.length,4,'required skirt and boot surfaces')
  const view=new Matrix4().makeRotationZ(2.305+Math.PI/2)
  view.scale(new Vector3(size,size,size))
  view.setPosition(-179,-16,0)
  const render=restore=>{
    const world=pose(motions.get('dodge_l'),15/60)
    if(restore)for(const [key,mm] of Object.entries(offsets)){
      const i=bones.findIndex(b=>b.name==='fold_'+key)
      const parent=world[bones[i].parent]
      const move=new Vector3(Math.cos(+key*Math.PI/4),-Math.sin(+key*Math.PI/4),0)
      move.transformDirection(parent).multiplyScalar(-.1*mm[15])
      world[i].setPosition(new Vector3().setFromMatrixPosition(world[i]).add(move))
    }
    const transforms=world.map((w,i)=>view.clone().multiply(w).multiply(inverse[i]))
    const cloth=new Float32Array(width*height),shoe=new Float32Array(width*height)
    const v=new Vector3(),p=new Vector3(),q=new Vector3()
    for(const s of surfaces){
      const image=s.name==='Vigil Garment'?cloth:shoe
      const points=[]
      for(let k=0;k<s.V;k++){
        const o=s.base+96*k
        v.set(bytes.readFloatLE(o),bytes.readFloatLE(o+4),bytes.readFloatLE(o+8))
        p.set(0,0,0)
        for(let j=0;j<4;j++){
          const w=bytes.readFloatLE(o+80+4*j)
          if(w>0)p.addScaledVector(q.copy(v).applyMatrix4(transforms[bytes.readInt32LE(o+64+4*j)]),w)
        }
        p.sub(eye)
        const z=1/p.dot(axis)
        points.push({x:960-x0+focal*p.dot(right)*z,y:540-y0-focal*p.dot(up)*z,z})
      }
      for(let i=0;i<s.T;i++){
        const o=s.base+96*s.V+12*i
        cover(image,points[bytes.readInt32LE(o)],points[bytes.readInt32LE(o+4)],points[bytes.readInt32LE(o+8)])
      }
    }
    return shoe.reduce((n,d,i)=>n+Number(cloth[i]>0&&d>cloth[i]),0)
  }
  const before=render(true),after=render(false)
  assert(after===0,'shoe through dress in left dodge '+before+' to '+after)
  const report={frame:15,pixels:width*height,bootThroughSkirtBefore:before,bootThroughSkirtAfter:after}
  console.log('  dress fit',JSON.stringify(report))
  return report
}
