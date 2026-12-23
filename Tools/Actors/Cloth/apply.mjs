import fs from 'node:fs'
import {createHash} from 'node:crypto'
import {accessor} from '../interchange.mjs'

/** Apply the measured radial clearance at the authored keys, before packing.
 * Give each fold its own sampler. Some source tracks share a constant bind. */
export function fitRobe(clips){
  const input=JSON.parse(fs.readFileSync(new URL('./melodos.json',import.meta.url),'utf8'))
  const source=clips.get('dodge_l').glb
  const current=createHash('sha256').update(fs.readFileSync(source.file)).digest('hex')
  if(current!==input.source)throw Error('Irene motion changed. Regenerate Tools/Actors/Cloth/author.py')
  for(const [name,folds] of Object.entries(input.offsets)){
    const {glb,a}=clips.get(name)
    if(glb!==source)throw Error('Irene clip source mismatch '+name)
    const {json,views}=glb
    for(const [number,delta] of Object.entries(folds)){
      const bone='fold_'+number
      const channel=a.channels.find(c=>c.target.path==='translation'&&json.nodes[c.target.node].name===bone)
      if(!channel)throw Error('Missing fold '+name+' '+bone)
      const track=a.samplers[channel.sampler]
      const values=accessor(glb,track.output)
      const samples=delta.length
      if(values.count!==samples && values.count!==1)throw Error('Mismatched fold keys '+name+' '+bone)
      const time=values.count===samples?track.input:a.samplers.find(s=>accessor(glb,s.input).count===samples)?.input
      if(time==null)throw Error('No matching time values for '+name)
      const bytes=Buffer.alloc(12*samples)
      const angle=Number(number)*Math.PI/4
      for(const [i,mm] of delta.entries()){
        if(!(Number.isInteger(mm)&&mm>=0&&mm<=190))throw Error('Excessive clearance '+name+' '+bone)
        const p=values.get(values.count===1?0:i)
        bytes.writeFloatLE(p[0]+.001*mm*Math.sin(angle),12*i)
        bytes.writeFloatLE(p[1],12*i+4)
        bytes.writeFloatLE(p[2]+.001*mm*Math.cos(angle),12*i+8)
      }
      const bufferView=json.bufferViews.push({buffer:0,byteLength:bytes.length})-1
      views[bufferView]=bytes
      const output=json.accessors.push({bufferView,type:'VEC3',count:samples,componentType:5126})-1
      channel.sampler=a.samplers.push({input:time,output,interpolation:'LINEAR'})-1
    }
  }
}
