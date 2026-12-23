import assert from 'node:assert/strict'

/** A local roll of the grip bar moves the whole hand, the shield and every
 * attached finger together. Leave all other tracks and shared samplers intact. */
export function fitShield(clips, input) {
  const names=['heavy','heavy_close','thrust_1']
  assert.deepEqual(Object.keys(input.clips).sort(), names, 'Unexpected shield fit actions')
  for(const name of names) {
    const {glb, a, mark}=clips.get(name)
    const {json,views}=glb
    const corrections=input.clips[name]
    assert.equal(corrections.length,1)
    const {joint,path,times,values}=corrections[0]
    assert.equal(joint,'hand_l')
    assert.equal(path,'rotation')
    const [channel,...rest]=a.channels.filter(c=>c.target.path===path && json.nodes[c.target.node].name===joint)
    assert(channel && !rest.length, 'Expected a single shield wrist on '+name)
    assert.equal(times.length,values.length)
    assert.equal(times[0],0)
    assert(Math.abs(times.at(-1)-mark.duration)<1e-5, 'Shield timing mismatch on '+name)
    for(let i=0;i<times.length;i++){
      assert(Number.isFinite(times[i])&&(!i||Math.fround(times[i])>Math.fround(times[i-1])))
      const q=values[i]
      assert(q.length===4 && q.every(Number.isFinite) && Math.abs(Math.hypot(...q)-1)<1e-5)
    }
    function append(raw,type) {
      const bytes=Buffer.alloc(raw.length*4)
      raw.forEach((v,i)=>bytes.writeFloatLE(v,4*i))
      const bufferView=json.bufferViews.push({buffer:0,byteLength:bytes.length})-1
      views[bufferView]=bytes
      return json.accessors.push({bufferView,type,count:times.length,componentType:5126})-1
    }
    channel.sampler=a.samplers.push({
      input:append(times,'SCALAR'),output:append(values.flat(),'VEC4'),interpolation:'LINEAR'
    })-1
  }
}
