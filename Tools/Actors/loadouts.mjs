// Generate clean browser-schema QA profiles. The generator never accesses
// Saved/SaveGames. Use -VigilImport and an unused QA slot in the test client.
import fs from 'node:fs'
import path from 'node:path'
import {fileURLToPath} from 'node:url'
const here=path.dirname(fileURLToPath(import.meta.url))
const fighters=[
  ['martim','weapon','Martim','Stout','Olive','Iron grey','Gravel','Madder'],
  ['toxotes','bow','Eudokia','Lean','Olive','Red headcloth','Clear','Indigo'],
  ['kandelaptes','staff','Thekla','Stout','Bronze','Silver braid','Low','Ochre'],
  ['varangian','axe','Ragna','Tall','Ivory','Auburn','Low','Madder'],
  ['spatharios','sabre','Niketas','Lean','Olive','Black','Clear','Indigo'],
  ['melodos','mace','Irene','Lean','Umber','Black','Clear','Tyrian'],
  ['alchemist','siphon','Yusuf','Tall','Bronze','Shaved','Low','Pine']
]
for(const [key,grades] of Object.entries({plain:[0,0,0,0,0,0,0],dressed:[3,2,1,3,2,1,3],imperial:[3,3,3,3,3,3,3]})){
  let nextId=1
  const roster=fighters.map(([hero,prefix,face,build,skin,hair,voice,dye],i)=>{
    const bag=[],g=grades[i]
    const get=id=>{bag.push({uid:nextId++,id,rank:0});return bag.at(-1).uid}
    const initial={weapon:get(prefix+'0'),body:get('body0')}
    const equipped=g?Object.fromEntries(['weapon','head','body','hands','feet','charm']
      .map(slot=>[slot,get((slot==='weapon'?prefix:slot)+g)])):initial
    const tiles=[0,0,0]
    return {hero,name:i?face:'Martim Anes',look:{face,build,skin,hair,voice,dye},
      level:20,xp:0,bag,equipped,tiles,builds:[{equipped:initial,tiles},{equipped,tiles},null]}
  })
  const profile={version:1,revision:1,active:0,tesserae:100,nextId,
    settings:{quality:'high'},stash:[],dyes:['Madder','Ochre','Pine','Indigo','Tyrian','Peacock'],
    receipts:[],roster}
  const file=path.join(here,'Import','gear-'+key+'.json')
  fs.mkdirSync(path.dirname(file),{recursive:true})
  fs.writeFileSync(file,JSON.stringify(profile)+'\n')
  console.log(file,grades)
}
