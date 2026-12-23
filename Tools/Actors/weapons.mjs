/**
 * Entries in this table are rendered variants only. The matching hero still
 * owns equipment, the original face and outfit, and generic movement.
 */
export const weapons={
  martim_mattock:{
    base:'martim',slot:'mattock',hand:'R',preview:'mattock_2',
    omit:/^(thrust_[12](_close)?|sweep_3|heavy|guard_thrust|execute_close|shield_rush)$/,
    carry:['plant_standard','harvest'],markers:['support'],
    strikes:{mattock_1:[18,9,18],mattock_2:[17,9,18],mattock_3:[22,11,23],
      mattock_heavy:[30,7,31],mattock_check:[12,6,17],shoulder_break:[12,16,20]}
  },
  toxotes_crossbow:{
    base:'toxotes',slot:'crossbow',hand:'R',preview:'quarrel',
    omit:/^(shot_[123]|loose|shove|roll_shot(_[flrb])?)$/,
    carry:['mark','rain'],markers:['support','leverGrip','muzzle','boltNock'],
    strikes:{bolt_1:[12,2,34],bolt_2:[11,2,33],bolt_3:[15,2,36],quarrel:[24,3,42],
      stock_strike:[10,6,18],pinning_roll:[27,2,34]}
  },
  kandelaptes_codex:{
    base:'kandelaptes',slot:'codex',hand:'L',preview:'palimpsest',
    omit:/^(ember_[123]|great_fire|staff_sweep|spill_oil)$/,
    carry:['gold_leaf','raise_dome'],markers:['pageL','pageR','muzzle'],
    strikes:{glyph_1:[13,3,16],glyph_2:[12,3,16],glyph_3:[18,3,20],
      palimpsest:[27,4,30],folio_check:[13,6,17],illuminate:[14,1,23]}
  }
}

/** Reuse parent equipment by path. Weapon upgrades and articulated parts are
 * supplied by the alternate set. The armature is topologically sorted again
 * so a child may precede its parent in JSON without losing its bind frame. */
export function loadout(id,parent,alternate){
  const d=weapons[id]
  if(!d||!alternate.primary||alternate.primary.bone!=='hand_'+d.hand.toLowerCase())
    throw Error(id+' incorrect weapon parent')
  const attached={}
  for(const [key,s] of Object.entries(parent)){
    if(!s?.bone||s.slot===0||key==='primary'||key==='secondary')continue
    attached[key]={...s,donor:true}
  }
  for(const [key,s] of Object.entries(alternate)){
    if(s?.bone)attached[key]=s
  }
  const spec={
    gripPose:alternate.gripPose??{},
    flaskGripPose:alternate.flaskGripPose??parent.flaskGripPose??{},
    tints:{...parent.tints,...alternate.tints},
    hide:[...new Set([...(parent.hide??[]),...(alternate.hide??[])])],
    sockets:{...alternate.sockets}
  }
  for(const m of ['handR','handL','weaponTip','weaponBase',...d.markers]){
    if(!spec.sockets[m]?.bone)throw Error(id+' missing socket '+m)
  }
  for(let grade=1;grade<=3;grade++){
    const part=attached['arm_'+grade]
    if(!part||part.slot!==0||part.grade!==grade||!part.atLeast)
      throw Error(id+' missing weapon upgrade '+grade)
  }
  while(Object.keys(attached).length){
    let progress=0
    for(const [key,s] of Object.entries(attached)){
      if(s.bone.startsWith('V_P_')&&!spec[s.bone.slice(4)])continue
      spec[key]=s;delete attached[key];progress++
    }
    if(!progress)throw Error(id+' unresolved weapon parent or cycle '+Object.keys(attached).join(','))
  }
  return spec
}
