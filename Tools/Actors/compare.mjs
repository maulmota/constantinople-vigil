/**
 * Read completed Playtest.ps1 Crowd runs. The code compares the actual mesh
 * levels selected on the game thread. Triangle estimates precede culling,
 * pass multiplication, occlusion and materials. CPU and frame time are separate.
 */
import assert from 'node:assert/strict'
import fs from 'node:fs'
import path from 'node:path'
import {fileURLToPath} from 'node:url'

const here=path.dirname(fileURLToPath(import.meta.url))
const saved=path.resolve(here,'../../Saved')
const logs=path.join(saved,'BuildLogs')
const number=n=>Math.round(n*1000)/1000
const median=a=>{const b=a.slice().sort((x,y)=>x-y);return (b[Math.floor((b.length-1)/2)]+b[Math.floor(b.length/2)])/2}
const read=file=>fs.readFileSync(file,'utf8').replace(/^\ufeff/,'')
const fields=s=>Object.fromEntries([...s.matchAll(/([\w]+)=([\w.-]+)/g)].map(m=>[m[1],m[2]]))

function inspect(label,mode){
  assert(/^[\w-]{1,52}$/.test(label),'Use a Playtest label')
  const log=read(path.join(logs,label+'.log'))
  const line=log.match(/^.*LogInit: Command Line: (.*)$/m)?.[1]??''
  const flags=fields(line)
  assert(line.includes('-VigilActorStats')&&line.includes('-VigilCrowd'),label+' requires -VigilActorStats and -VigilCrowd')
  assert.equal(line.includes('-VigilActorsFull'),mode==='full',label+' incorrect baseline flag')
  assert.equal(flags.VigilLabel,label)
  assert(log.includes('VIGIL_PROOF_COMPLETE '+label),label+' incomplete')
  const source=line.includes('-game')?'Editor':line.includes('-UserDir=')?'Player':'Unknown'
  const play=read(path.join(saved,source==='Player'?'NativeQA/Saved':'','Proof',label,'Play.txt'))
  assert(/VIGIL_PROOF_COMPLETE frames=\d+ captures=0/.test(play),label+' use -NoCaptures for comparable timings')
  const sample=play.match(/Frame sample\s+N=(\d+) median=([\d.]+) ms p95=([\d.]+) ms/)
  assert(sample,label+' missing frame sample')
  const settings={source,muted:line.includes('-nosound')}
  for(const key of ['ResX','ResY','VigilQuality','VigilState','VigilHero','VigilSeed','VigilDifficulty','VigilSeconds'])
    settings[key]=flags[key]??''
  const entries=[...log.matchAll(/VIGIL_ACTOR_PERF (.+)/g)].map(m=>fields(m[1]))
  assert(entries.every(e=>e.mode===mode))
  // Discard startup and any window with a partial cast.
  const warm=entries.slice(1).filter(o=>Number(o.actors)>=21.99)
  assert(warm.length>0,label+' too few full-cast windows')
  const mean=k=>number(warm.reduce((n,e)=>n+Number(e[k]),0)/warm.length)
  const med=k=>number(median(warm.map(e=>Number(e[k]))))
  const levels=['L0','L1','L2'].map(mean)
  const triangles=mean('triangles'),full=mean('full')
  assert(triangles>0&&triangles<=full)
  assert(Math.abs(levels.reduce((a,b)=>a+b,0)-mean('actors'))<.02)
  if(mode==='full')assert(levels[1]===0&&levels[2]===0&&triangles===full)
  else assert(triangles<full&&levels[0]>=1&&levels[1]+levels[2]>0)
  const result=path.join(logs,label+'.result.json')
  const build=fs.existsSync(result)?JSON.parse(read(result)).files:null
  return {settings,build,metrics:{label,mode,frames:+sample[1],frameMedianMs:+sample[2],frameP95Ms:+sample[3],
    warmWindows:warm.length,actors:mean('actors'),levels,triangles,full,
    actorMedianMsAcrossWindows:med('cpuMedianMs'),actorP95MsAcrossWindows:med('cpuP95Ms')}}
}
const args=process.argv.slice(2)
const labels=args.filter(s=>!s.startsWith('--'))
assert.equal(labels.length,2,'Usage: node compare.mjs FULL_LABEL ADAPTIVE_LABEL [--report]')
const full=inspect(labels[0],'full'),adaptive=inspect(labels[1],'adaptive')
assert.deepEqual(full.settings,adaptive.settings,'Different benchmark settings')
assert.deepEqual(full.build,adaptive.build,'Mismatched package receipts')
const report={settings:full.settings,receiptMatched:!!full.build,full:full.metrics,adaptive:adaptive.metrics,
  estimatedTriangleReductionPct:number(100*(1-adaptive.metrics.triangles/adaptive.metrics.full))}
console.log('VIGIL_CROWD_CHECK PASS',JSON.stringify(report))
if(args.includes('--report')){
  fs.mkdirSync(path.join(here,'Checks'),{recursive:true})
  fs.writeFileSync(path.join(here,'Checks','crowd.json'),JSON.stringify(report,null,2)+'\n')
}
