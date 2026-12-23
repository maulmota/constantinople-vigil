// Capture additional traces from the original first build. The cases issue
// commands and controlled incoming contacts through its exported rules.
// No implementation of damage, kinetics or aim is copied into the oracle.
import { closeSync, openSync, writeSync } from "node:fs";
import { Button as Key, type HeroKind, type NaveState } from "../../../Threejs/src/shared/contracts.ts";
import { LAMPS } from "../../../Threejs/src/shared/arena.ts";
import { range, base } from "../../../Threejs/src/sim/heroes/fixture.ts";
import { Body, enemies, night, ticks, type Attack } from "../../../Threejs/src/sim/body.ts";
import { apply, knockDown } from "../../../Threejs/src/sim/conditions.ts";
import { hit } from "../../../Threejs/src/sim/combat.ts";
import { guarding } from "../../../Threejs/src/sim/player.ts";

const kits = ["martim", "toxotes", "kandelaptes"] as const;
const { Guard: G, Light: L, HeavyHold: H, Dodge: D, Interact: I, Flask: F,
  SkillQ: Q, SkillE: E, SkillR: R, Sprint: Sprint } = Key;
const rad = Math.PI / 180;
type Point = readonly [number,number];
type Contact = "chain_1" | "overhead" | "stomp" | "arrow" | "double" |
  "burning" | "bleeding" | "soaked" | "gilded" | "rung" |
  "wet_enemy" | "fire_enemy" | "steam_enemy" | "stagger" | "soak_fire";
type Command = { key?: number; mx?: number; mz?: number; aim?: number; lock?: number;
  after?: Contact; angle?: number };
interface Schedule {
  frames?: number; nave?: NaveState; from?: Point; enemy?: Point; other?: Point; ally?: Point;
  stamina?: number; fervour?: number; lamps?: number; combo?: number; staggered?: boolean;
  hp?: number; freeze?: number; regenAt?: number; turn?: number; chain?: number; every?: number;
  stationary?: number;
}
interface Trial extends Schedule {
  kind: HeroKind; id: string; step: (tick:number)=>Command;
}
function cases(): Trial[] {
  const trials: Trial[] = [];
  for (const kind of kits) {
    function test(id:string, opts:Schedule, step:Trial["step"]) { trials.push({kind,id,...opts,step}); }
    const { p } = range(kind);
    const steel = kind === "martim";
    const near:Point = [0,1.65], far:Point = [0,8];
    const target = steel ? near : far;
    const light = p.kit.lights[0], heavy = p.kit.heavy;
    const wind = ticks(light.windupMs), heavyWind = ticks(heavy.windupMs);
    const first = (i:number) => ({key:i===1 ? L : 0});
    const heavyAt = (n:number) => (i:number) => ({key:i<=n ? H : 0});
    const aimed = (g:number) => (i:number) => ({key:i===1 ? L|g : g});
    const low = (amount:number) => ({stamina:amount,regenAt:10000});
    // A real 20-damage chain stroke consumes exactly 14 stamina on guard.
    for (const amount of [0,13.99,14,14.01])
      test("guard_cost_"+amount,{...low(amount),enemy:near},i=>({key:i<=42?G:0,after:i===9?"chain_1":undefined}));
    for (const at of [1,8,9]) test("guard_edge_"+at,{enemy:near,...low(0)},
      i=>({key:i<=36?G:0,after:i===at?"chain_1":undefined}));
    for (const side of [74.9,75.1,180,-74.9,-75.1])
      test("guard_bearing_"+side,{enemy:near},i=>({key:i<18?G:0,angle:(side-180)*rad,after:i===1?"overhead":undefined}));
    test("guard_red",{enemy:near},i=>({key:i<35?G:0,after:i===5?"stomp":undefined}));
    test("guard_arrow",{enemy:far},i=>({key:i<=59?G:0,after:[1,37].includes(i)?"arrow":undefined}));
    test("guard_cut",{enemy:near},i=>({key:i===1?G|L:i<19?G:0,after:i===5?"overhead":undefined}));
    for (const lead of [6,7]) {
      const end = 1 + wind + ticks(light.activeMs) + ticks(light.recoveryMs);
      test("guard_buffer_"+lead,{enemy:far},i=>({key:i===1?L:i>=end-lead&&i<end+12?G:0,after:i===end?"overhead":undefined}));
    }
    for(const at of [10,11,17,18])
      test("dodge_edge_"+at,{frames:146,enemy:far},i=>({key:i===1?D:[33,81].includes(i)?L:0,
        mz:i<=29?-1:0,after:i===at?"double":undefined}));
    for(const amount of [21.99,22]) test("dodge_cost_"+amount,{...low(amount)},i=>({key:i===1?D:0,mx:i<30?.6:0,mz:i<30?-.8:0}));
    for(const at of [5,6,19,20]) test("dodge_buffer_"+at,{enemy:far},
      i=>({key:i===1?L:i===at?D:0,mz:i>=at&&i<at+35?-1:0}));
    for (const at of [5,15,34,54,56,61])
      test("charge_struck_"+at,{enemy:target,frames:130},i=>({key:i<=54?H:0,after:i===at?"overhead":undefined}));
    for (const at of [wind,wind+1,wind+2])
      test("mouse_struck_"+at,{enemy:target,frames:118},
        i=>({key:i===1?L|H:i<=37?H:0,after:i===at?"chain_1":undefined}));
    for (const release of [wind,wind+1,wind+2]) test("mouse_wind_"+release,{enemy:target},
      i=>({key:i===1?L|H:i<=release?H:0}));
    for (const amount of [heavy.stamina!-.01,heavy.stamina!,heavy.stamina!+2,31.99,32])
      test("charge_price_"+amount,{...low(amount),enemy:target,frames:155},heavyAt(54));
    for (const release of [10,11,12,heavyWind-7,heavyWind-6,53,54,55]) {
      test("charge_hold_"+release,{enemy:target,frames:151},heavyAt(release));
    }
    test("charge_dodge",{enemy:target},i=>({key:i<21?H:i===21?D:0,mx:i===21?-1:0}));
    for(const every of [2,3]){
      test("cadence_charge_"+every,{enemy:target,every,frames:149},
        i=>({key:i===1?L|H:i<=53?H:0,aim:i<49?-.34:0}));
      test("cadence_recover_"+every,{enemy:target,every,frames:154},
        i=>({key:i===1?L|H:i>=25&&i<52?G:0,after:i===wind?"chain_1":undefined}));
      test("cadence_aim_"+every,{enemy:target,other:[1.1,3],every,frames:144},
        i=>({key:i===1||i===49?L:0,lock:i<35?1:2,aim:i<35?.2:.43,mx:i<=40?-.2:0}));
      test("cadence_revive_"+every,{ally:[0,2],every,frames:256},i=>({key:i===43?0:I}));
    }
    test("charge_yaw",{enemy:target,frames:142},i=>({key:i<=22?H:0,aim:(i<23?87:i<30?-5:i<37?4:20)*rad}));
    for (const n of [0,1,2]) {
      const m=p.kit.lights[n], w=ticks(m.windupMs);
      test("release_"+(n+1),{combo:n,enemy:target,frames:104},i=>({...first(i),mx:i<26?.6:0,
        aim:(i<w+1?-.42:i===w+1?0:.3),lock:i<=w+1?1:0}));
      for (const d of [-1,0,1]) {
        const c=ticks(m.dodgeAfterMs!)+1+d;
        test("roll_light_"+(n+1)+"_"+d,{combo:n,enemy:far},i=>({key:i===1?L:i===c?D:0,mx:i===c?1:0}));
      }
    }
    for (const at of [1,2]) test("chain_deadline_"+at,{combo:2,enemy:target,chain:1},i=>({key:i===at?L:0}));
    for (const distance of [2.99,3,3.01,5]) test("execute_range_"+distance,
      {enemy:[0,distance],staggered:true},heavyAt(1));
    for (const deg of [34.9,35.1,-34.9,-35.1]) test("execute_angle_"+deg,{enemy:near,staggered:true},
      i=>({key:i<=20?H:0,aim:deg*rad}));
    test("execute_full",{staggered:true,enemy:near,frames:168},heavyAt(54));
    const reserve = 1+heavyWind;
    for (const step of [reserve-1,reserve,reserve+6,reserve+7,reserve+8])
      test("execute_pressure_"+step,{staggered:true,enemy:near},
        i=>({key:i===1?H:0,after:i===step?"chain_1":undefined}));
    test("execute_buffer",{staggered:true,enemy:near},i=>({key:i===1?H:[reserve+6,reserve+25].includes(i)?D:0}));
    test("execute_tardy",{enemy:near},i=>({key:i===1?H:0,after:i===reserve?"stagger":undefined}));
    for(const deg of (steel?[34.9,35.1,-34.9,-35.1]:[6.99,7.01,11.99,12.01])) {
      test("aim_"+deg,{enemy:target},i=>({...first(i),aim:deg*rad}));
    }
    test("aim_wrap",{from:[0,3],enemy:[-.045,steel?1: -5],turn:179*rad},i=>({...first(i),aim:179*rad}));
    test("aim_swap",{enemy:target,other:[1.11,steel?2.1:7],frames:102},
      i=>({...first(i),lock:i<=wind?1:2,aim:.04}));
    test("aim_tie",{enemy:[-.65,steel?1.65:7],other:[.65,steel?1.65:7]},first);
    test("aim_lock",{enemy:[-.65,steel?1.65:7],other:[.65,steel?1.65:7]},i=>({...first(i),lock:2}));
    test("aim_unlocked",{enemy:[1,steel?1.1:6]},first);
    for (const deg of [59.95,60.05]) test("close_angle_"+deg,{enemy:near},
      i=>({key:i===1?G|L:G,aim:deg*rad}));
    for (const d of [2.119,2.121]) test("close_reach_"+d,{enemy:[0,d]},aimed(G));
    test("close_strafe",{enemy:near},i=>({key:i===1?G|L:i<45?G:0,mx:i<48?-.9:0,aim:i<3?.2:-.1}));
    for (const index of [0,1,2]) {
      const cost = [25,kind==="toxotes"?30:35,80][index];
      for(const d of [-1,0]) test("skill_price_"+index+"_"+d,{enemy:target,fervour:cost+d},
        i=>({key:i===1?[Q,E,R][index]:0}));
    }
    test("skill_q_flinch",{enemy:near,fervour:25},i=>({key:i===1||i===52?Q:0,after:i===6?"overhead":undefined}));
    test("skill_r_flinch",{enemy:near,fervour:80},i=>({key:i===1?R:0,after:i===6?"overhead":undefined}));
    test("flask_struck",{hp:18},i=>({key:i===1?F:0,after:i===66?"overhead":undefined}));
    test("flask_burning",{hp:32,nave:"burning"},i=>({key:i===1?F:0}));
    test("flask_buffer",{hp:32},i=>({key:i===1?F:i===66?D:0}));
    test("lamp_edge",{from:[3,0],lamps:0},i=>({key:i===1?I:0}));
    test("lamp_beyond",{from:[2.999,0],lamps:0},i=>({key:i===1?I:0}));
    test("lamp_fatigue",{from:[5,0],lamps:0,stamina:2},i=>({key:i===31?I:i>=32?G:0}));
    test("lamp_during_light",{enemy:[5,1.7],from:[5,0],lamps:0},i=>({key:i===1?L:i<=60?I:0}));
    test("revive",{ally:[0,2],frames:200},()=>({key:I}));
    test("revive_beyond",{ally:[0,2.001],frames:200},()=>({key:I}));
    test("revive_lamp",{from:[5,0],ally:[5.9,0],lamps:0,frames:200},()=>({key:I}));
    test("revive_gap",{ally:[0,1.3],frames:247},i=>({key:i===51?0:I}));
    test("revive_under_fire",{ally:[0,1.3],frames:260},i=>({key:I,after:i===31?"overhead":undefined}));
    test("revive_last_instant",{ally:[0,1.3],frames:376},i=>({key:i===180?0:I}));
    for (const status of ["burning","bleeding","soaked"] as const) test("status_"+status,{frames:367},
      i=>({after:i===1?status:undefined,mx:i>=45&&i<=75?.6:0}));
    test("status_wet_fire",{frames:160},i=>({after:i===1?"soaked":i===39?"burning":undefined,key:i<28?H:0}));
    test("status_steam",{enemy:near,frames:167},i=>({after:i===3?"steam_enemy":undefined,key:i===41?L:0}));
    test("status_rung",{enemy:target,frames:323},i=>({after:i===1?"rung":undefined,key:i===2?L:0}));
    test("status_gilded",{enemy:target,other:[1.35,target[1]],frames:121},i=>({key:i<=28?H:0,after:i===1?"gilded":undefined}));
    test("status_burn_spread",{enemy:target,other:[1.31,target[1]],frames:325},i=>({after:i===1?"fire_enemy":undefined}));
    test("status_wet_target",{enemy:target,frames:200},i=>({key:i<=45?H:0,after:i===1?"wet_enemy":undefined}));
    test("status_steam_chain",{enemy:near,frames:130},i=>({after:[1,38].includes(i)?"soak_fire":undefined}));
    test("status_reapply",{enemy:near,frames:319},i=>({after:[1,69].includes(i)?"burning":undefined}));
    test("status_steam_expire",{enemy:near,frames:283},i=>({after:[1,241].includes(i)?"soak_fire":undefined}));
    test("status_grace",{enemy:near,frames:159},i=>({key:i===1?D:0,after:[1,17,18].includes(i)?"burning":undefined}));
    test("status_bleed_idle",{frames:302},i=>({after:i===1?"bleeding":undefined}));
    test("tide_expire",{from:[0,5],enemy:[0,7],nave:"drowned",frames:965},()=>({}));
    test("tide_run",{from:[0,5],nave:"drowned"},i=>({key:i<30?Sprint:0,mz:i<75?1:0}));
    test("tide_close",{from:[0,5],enemy:[0,6.7],nave:"drowned"},aimed(G));
    test("tide_fire",{from:[0,5],enemy:[0,8],nave:"drowned"},i=>({after:i===26?"arrow":undefined}));
    for (const side of [-1,1]) {
      const wall={from:[14.6*side,1.12] as Point,enemy:[14.6*side,3.27] as Point};
      test("pillar_cut_"+side,wall,aimed(G));
      test("pillar_light_"+side,wall,first);
      test("pillar_heavy_"+side,wall,heavyAt(25));
      test("pillar_execute_"+side,{...wall,staggered:true},heavyAt(1));
      test("pillar_dodge_"+side,wall,i=>({key:i===1?D:0,mz:i<=31?1:0}));
      test("pier_run_"+side,{from:[12.2*side,11.5]},i=>({key:i<=44?Sprint:0,mx:i<=44?side:0,aim:side*Math.PI/2}));
      test("endcap_"+side,{from:[0,21.4*side]},i=>({key:i===1?D:0,mz:i<34?side:0}));
      test("arcade_"+side,{from:[15.49*side,0]},i=>({mz:i<=42?1:0,mx:i<=42?.15*side:0}));
    }
    if (steel) {
      // Begin on the first active sample after footwork. This isolates the
      // declared tip from the lunge and includes a stationary Sentinel at 3.4 m.
      for(const [index,reach] of [2.7,2.8,2.7,3.2,2.7].entries()) {
        for(const delta of [-.01,.01]) test("stationary_"+index+"_"+delta,
          {stationary:index+1,enemy:[0,reach+.65+delta]},()=>({}));
      }
      test("stationary_sentinel",{stationary:2,enemy:[0,3.4]},()=>({}));
      test("heavy_execute_tip",{staggered:true,enemy:[0,4.58]},heavyAt(1));
      for(const [n,z] of [[0,3.53],[1,3.62],[2,3.22]]) test("steel_tip_"+n,{combo:n,enemy:[0,z]},first);
      test("steel_heavy",{enemy:[0,4.58]},heavyAt(1));
      test("steel_close",{enemy:[0,3.41]},aimed(G));
    } else {
      // Target boundary and input-lock behaviour use distances that fit the nave.
      const d=kind==="toxotes"?26:20;
      test("aim_limit",{from:[0,-d/2],enemy:[0,d/2]},i=>({...first(i),aim:4*rad}));
      test("aim_limit_lock",{from:[0,-d/2],enemy:[0,d/2]},i=>({...first(i),aim:4*rad,lock:1}));
      test("aim_focus",{from:[0,-6],enemy:[0,9]},i=>({key:i===1?L|G:i<38?G:0,aim:4*rad}));
      const skill=kind==="toxotes"?E:Q, reach=kind==="toxotes"?26:12;
      for (const offset of [-.01,0,.01,.41,.43]) for(const lock of [0,1])
        test("skill_reach_"+offset+"_"+lock,{from:[0,-reach/2],enemy:[0,reach/2+offset],fervour:40},
          i=>({key:i===1?skill:0,aim:4*rad,lock}));
      test("skill_tie",{enemy:[-.65,6],other:[.65,6],fervour:40},i=>({key:i===1?skill:0}));
      test("skill_tie_lock",{enemy:[-.65,6],other:[.65,6],fervour:40},i=>({key:i===1?skill:0,lock:2}));
      test("skill_tie_cast",{enemy:[-.65,6],other:[.65,6],fervour:100},i=>({key:i===1?R:0}));
      if(kind==="toxotes") for(const offset of [-.01,0,.01,.41,.43]) for(const lock of [0,1])
        test("rain_limit_"+offset+"_"+lock,{from:[0,-10],enemy:[0,10+offset],fervour:80},
          i=>({key:i===1?R:0,aim:4*rad,lock}));
      // Identical representable starting coordinates on the two machines.
      // The raw double version is also measured in the contrast report.
      if(kind==="toxotes") for (const lock of [0,1])
        test("rain_float_"+lock,{from:[0,-10],enemy:[0,Math.fround(9.99)],fervour:80},
          i=>({key:i===1?R:0,aim:4*rad,lock}));
      test("aim_nearer",{enemy:[-.65,7],other:[.65,6.99]},first);
      test("aim_farther",{enemy:[-.65,7],other:[.65,7.01]},first);
      test("shot_blocked",{enemy:[-8,2.2],from:[10,2.2]},i=>({key:i<60?H:0,aim:Math.PI/2}));
      test("lock_pier",{from:[12.2,11.5],enemy:[10.1,12.9]},i=>({...first(i),aim:Math.PI/2,lock:1}));
    }
  }
  return trials;
}

function record(trial:Trial) {
  const t=range(trial.kind);
  const {s,p}=t;
  const b=trial.stationary?new Body(t.b.id,"bronze_sentinel"):t.b;
  if(trial.stationary){
    s.enemies[0]=b;
    b.maxHp=b.hp=b.maxStagger=1000;
  }
  const rows:string[]=[];
  const g=trial.from??[0,0], aim=trial.enemy??[0,8];
  p.place(...g); b.place(...aim);
  p.yaw=trial.turn??0;
  p.hp=trial.hp??p.maxHp;
  p.stamina=trial.stamina??p.maxStamina;
  p.fervour=trial.fervour??0;
  p.regen=trial.regenAt??0;
  p.combo=trial.combo??0;
  p.chain=trial.chain??(p.combo?100:0);
  s.freeze=trial.freeze??1;
  s.night.state=trial.nave??"gilded";
  s.night.lamps=trial.lamps??((1<<LAMPS.length)-1);
  const aux=trial.other?t.target(trial.other[1],trial.other[0]):undefined;
  if(trial.ally) {
    s.addPlayer("helper",base("martim"));
    const friend=s.players[1];
    friend.place(...trial.ally); friend.hp=0; friend.downUntil=1800; friend.act(0,"down");
    s.party=2;
  }
  const friend=s.players[1];
  const frames=trial.frames??94;
  rows.push([trial.kind,trial.id,frames,s.night.state,p.x,p.z,p.yaw,p.hp,p.stamina,p.fervour,p.regen,
    b.x,b.z,Number(!!aux),aux?.x??0,aux?.z??0,Number(!!friend),friend?.x??0,friend?.z??0,
    s.night.lamps,p.combo,p.chain,Number(!!trial.staggered),s.freeze,trial.stationary??0].join("\t"));
  b.act(0,"idle",100000);
  if(trial.staggered) knockDown(s,b);
  if(trial.stationary) {
    const attack=[...p.kit.lights,p.kit.heavy,p.kit.close][trial.stationary-1];
    p.swing(1-ticks(attack.windupMs),attack);
  }
  let hits=0;
  for(let i=1;i<=frames;i++){
    s.events.length=0;
    if(!b.executionOwner && b.action!=="staggered" && b.action!=="executed") b.act(s.tick,"idle",100000);
    if(aux) aux.act(s.tick,"idle",100000);
    const {key=0,mx=0,mz=0,aim=0,lock=0,after,angle=Math.PI}=trial.step(i);
    const sample=(i-1)%(trial.every??1)===0;
    if(sample) t.cmd(key,mx,mz,aim,lock===1?b.id:lock===2?aux?.id:0);
    else s.step();
    // Contacts follow a completed tick, just as in the first build's weapon
    // tests. The same hit and status functions run in live attacks.
    const stroke=(m:Attack,ranged=false)=>hit(s,b,p,m,angle,ranged);
    switch(after){
      case "chain_1":stroke(enemies.bronze_sentinel.attacks[0] as Attack);break;
      case "stomp":stroke(enemies.bronze_sentinel.attacks[3] as Attack);break;
      case "arrow":stroke(enemies.cinder_archer.attacks[0],true);break;
      case "double":{
        const m=enemies.drowned_oarsman.attacks[0] as Attack;
        stroke(m);stroke(m);
        break;
      }
      case "overhead":stroke(enemies.drowned_oarsman.attacks[0] as Attack);break;
      case "soaked":case "burning":case "bleeding":apply(s,p,after,b);break;
      case "gilded":case "rung":apply(s,b,after,p);break;
      case "wet_enemy":apply(s,b,"soaked",p);break;
      case "fire_enemy":apply(s,b,"burning",p);break;
      case "steam_enemy":apply(s,b,"soaked",p);apply(s,b,"burning",p);break;
      case "soak_fire":apply(s,p,"soaked",b);apply(s,p,"burning",b);break;
      case "stagger":knockDown(s,b);break;
    }
    const events=s.events;
    const ee=events.filter(e=>e.t==="hit");
    hits+=ee.length;
    const count=(id:string)=>events.reduce((n,e)=>n+Number(e.t===id),0);
    const shot=s.shots[0];
    // Native records the two tide bands as fields, and emits a swing for
    // a field cast on its release tick. Compare those same gameplay events.
    const tides=s.wet<0?0:night.states.drowned.rivers;
    const pages=s.zones.filter(z=>(z.kind==="rain"||z.kind==="oil"||z.kind==="dome")&&z.start===s.tick);
    const placed=s.zones.find(z=>z.kind==="rain"||z.kind==="oil"||z.kind==="dome");
    const values=[p.actionTick,p.windup,p.active,p.recovery,p.x,p.z,p.vx,p.vz,p.yaw,p.stamina,p.charge,
      p.fervour,p.shield,p.flasks,p.combo,p.hp,s.shots.length,b.hp,hits,s.zones.length+tides,
      p.conditions,b.conditions,b.stagger,Number(guarding(p)),p.frozenUntil,b.frozenUntil,p.grace,
      p.cooldowns.q,p.cooldowns.e,p.cooldowns.r,s.night.lamps,b.x,b.z,Number(!!b.executionOwner),
      p.executions,aux?.hp??0,aux?.conditions??0,friend?.hp??0,friend?.reviveProgress??0,count("revived"),
      count("swing")+pages.length,count("loose"),count("land"),ee.reduce((n,e)=>n+e.damage,0),
      ee.filter(e=>e.crit).length,count("guardBreak"),count("perfectDodge"),
      shot?.x??0,shot?.y??0,shot?.z??0,shot?.vx??0,shot?.vy??0,shot?.vz??0,shot?.power??0,p.regen,
      b.active,b.recovery,b.windup,b.actionTick,friend?.grace??0,Number(p.held&&p.spent>0&&!!p.attack&&p.kit.lights.includes(p.attack)),
      ee[0]?.x??0,ee[0]?.z??0,s.night.flood,placed?.x??0,placed?.z??0];
    if(values.some(n=>!Number.isFinite(n))) throw Error("Non-finite value in "+trial.id+" frame "+i);
    rows.push([s.tick,sample?key:-1,mx,mz,aim,lock,after??"-",angle,p.action,b.action,ee[0]?.weight??"-",shot?.kind??"-",...values].join("\t"));
  }
  return rows.join("\n")+"\n";
}

// Changed mechanics and two precision studies have separate comparative
// traces. They never relax a field tolerance in the exact battle replay.
export function writeEdges(output:string, contrasts=false) {
  const study=new Set(["flask_buffer","status_steam_chain","arcade_-1","arcade_1",
    "rain_limit_-0.01_0","rain_limit_-0.01_1"]);
  const tests=cases().filter(t=>study.has(t.id)===contrasts);
  const file=openSync(output,"w");
  const names=new Set<string>();
  let frames=0;
  try{
    writeSync(file,["v1",tests.length].join("\t")+"\n");
    for(const trial of tests){
      const name=trial.kind+"/"+trial.id;
      if(names.has(name))throw Error("Duplicate trial "+name);
      names.add(name);
      const rows=record(trial);
      frames+=trial.frames??94;
      writeSync(file,rows);
    }
  }finally{closeSync(file);}
  console.log(tests.length,"boundary cases,",frames,"frames written to",output);
}
