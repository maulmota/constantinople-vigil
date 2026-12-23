// Offline contract check. Reads the shipped pages, C++ kit declarations and
// gameplay definitions rather than relying on the packer's own bookkeeping.
'use strict';
const fs=require('node:fs'), path=require('node:path'), os=require('node:os');
const assert=require('node:assert/strict');
const base=path.resolve(__dirname,'../..'), dir=path.join(base,'Content/Interface');
const modules=path.join(os.homedir(),'.cache/codex-runtimes/codex-primary-runtime/dependencies/node/node_modules');
const sharp=require(require.resolve('sharp',{paths:[__dirname,modules]}));
const read=p=>fs.readFileSync(path.join(base,p),'utf8');
const lines=s=>s.trim().split(/\r?\n/).filter(line=>line && !line.startsWith('#'));
const atlas=new Map(), pages=new Map();
const roundels=new Map();
let checks=0;
function need(id) {assert(atlas.has(id),'Missing sprite '+id);checks++;}

// A stamp rendered under a second ID is an easy error to miss when several
// cards share a border. Compare the central image after reducing to the
// equivalent of a small icon. The outer ring is deliberately excluded.
function checkRoundel(id,data,stride,x,y,w,h,pixels) {
  assert(w===320 && h===320 && pixels>w*h*.74 && pixels<w*h*.81,'Mosaic mask '+id);
  const signature=[];
  for(let row=48;row<272;row+=16)for(let col=48;col<272;col+=16){
    const means=[0,0,0];
    for(let iy=row;iy<row+16;iy++)for(let ix=col;ix<col+16;ix++){
      const at=4*((y+iy)*stride+x+ix);
      for(let c=0;c<3;c++)means[c]+=data[at+c]/256;
    }
    signature.push(...means);
  }
  for(const [other,reference] of roundels){
    const error=reference.reduce((sum,v,i)=>sum+Math.abs(v-signature[i]),0)/reference.length;
    assert(error>8,id+' resembles '+other+' at icon size');
  }
  roundels.set(id,signature);
}

// A wrapping sampler darkens one entire column at either edge of the
// horizontal washes. Check only low-contrast regions between the menu
// panels, so a vertical spear, a doorway or a dark edge is not a failure.
async function checkFighterWashes(photo,name,width,height){
  const luma=await photo.clone().removeAlpha().greyscale().raw().toBuffer();
  const scale=Math.min(width/1920,height/1080);
  const first=Math.round(height/2-380*scale),last=Math.round(height/2+378*scale);
  const d=Math.max(2,Math.round(2*scale));
  for(const edge of [804,1020]){
    const column=Math.round(width/2+(edge-960)*scale);
    for(let x=column-1;x<=column;x++){
      let smooth=0,darker=0,deficit=0,reference=0;
      for(let y=first;y<last;y++){
        const i=y*width+x,left=luma[i-d],right=luma[i+d],mean=(left+right)*.5;
        if(mean<8||Math.abs(left-right)>.25*mean)continue;
        smooth++;
        if(luma[i]<mean-2 && luma[i]<mean*.91)darker++;
        deficit+=mean-luma[i];
        reference+=mean;
      }
      if(smooth>(last-first)*.20 && darker>smooth*.72 && deficit>reference*.085)
        throw Error(name+' has a vertical wash seam at column '+x);
    }
  }
}
async function main(){
  for(const line of lines(read('Content/Interface/Atlas.txt'))){
    const [id,file,...fields]=line.split('|');
    assert(id && /^[a-z\d_-]+$/.test(id),id);
    assert(!atlas.has(id),'Duplicate '+id);
    assert.equal(path.basename(file),file);
    assert.equal(fields.length,4,id);
    const [x,y,w,h]=fields.map(Number);
    assert([x,y,w,h].every(Number.isInteger) && Math.min(x,y)>=0 && Math.min(w,h)>0,id);
    const cell={id,file,x,y,w,h};
    atlas.set(id,cell);
    if(!pages.has(file))pages.set(file,[]);
    for(const prior of pages.get(file)){
      assert(prior.x+prior.w<=x || x+w<=prior.x || prior.y+prior.h<=y || y+h<=prior.y,id+' overlaps '+prior.id);
    }
    pages.get(file).push(cell);
  }
  for(const [file,cells] of pages){
    const {data,info}=await sharp(path.join(dir,file)).ensureAlpha().raw().toBuffer({resolveWithObject:true});
    assert.equal(info.channels,4,file);
    for (const {id,x,y,w,h} of cells) {
      assert(x+w<=info.width && y+h<=info.height,'Bounds of '+id);
      let pixels=0;
      for(let j=y;j<y+h;j++)for(let i=x;i<x+w;i++)pixels+=data[(i+j*info.width)*4+3]>12;
      assert(pixels>Math.min(20,w*h*.002),'Empty '+id);
      if(id.startsWith('m_'))checkRoundel(id,data,info.width,x,y,w,h,pixels);
    }
  }
  const src=read('Source/Vigil/VigilMenus.cpp'), hud=read('Source/Vigil/VigilHUD.cpp');
  for(const [,id] of (src+hud).matchAll(/TEXT\("((?:i|p|s|m|f|g|nave|prop|off)_[a-z_\d-]+)"\)/g)) need(id);
  const night=read('Source/Vigil/VigilNight.cpp');
  const script=read('Content/Interface/Review.txt');
  const deck=read('Source/Vigil/VigilDeck.h').match(/FBoon Cards\[\]\s*=\s*\{([\s\S]*?)\};/);
  const terms=night.match(/FOath Terms\[\]\s*=\s*\{([\s\S]*?)\};/);
  assert(deck && terms,'Missing draft catalogues');
  const pool=Array.from(deck[1].matchAll(/\{TEXT\("(\w+)"\),\s*TEXT\("(\w+)"\)(?:,\s*TEXT\("(\w+)"\))?\}/g),
    ([,id,group,hero])=>({id,group,hero}));
  const stakes=Array.from(terms[1].matchAll(/\{TEXT\("(\w+)"\),\s*(Host|Gift|Burden),\s*(\d+)\}/g),
    ([,id,group,percent])=>({id,group,bonus:+percent}));
  const fallback=night.match(/Id\s*==\s*TEXT\("keep_vigil"\)\s*\?\s*([\d.]+)f/);
  assert(fallback,'Missing fallback rate');
  stakes.push({id:'keep_vigil',group:'Vigil',bonus:Math.round(100*Number(fallback[1]))});
  const boons=pool.map(o=>o.id), oaths=stakes.map(o=>o.id);
  const offers=src.match(/FOffer OffersById\[\]\s*=\s*\{([\s\S]*?)\};/);
  assert(offers,'Missing upgrade descriptions');
  const cards=Array.from(offers[1].matchAll(/\{TEXT\("(\w+)"\),TEXT\("(\w+)"\),TEXT\("([^"]+)"\),TEXT\("([^"]+)"\)(?:,(\d+))?\}/g),
    ([,id,group,title,detail,bonus])=>({id,group,title,detail,bonus:Number(bonus||0)}));
  assert.deepEqual(cards.map(o=>o.id).sort(),[...boons,...oaths].sort(),'Reward card IDs must match the simulated choices');
  assert.equal(boons.length,27);assert.equal(oaths.length,17);
  assert.equal(new Set([...boons,...oaths]).size,44,'Every boon and oath must be distinct');
  assert.equal(pool.filter(c=>!c.hero).length,20);
  for(const {id,group} of pool) {
    const card=cards.find(c=>c.id===id);
    assert.equal(card.group.toLowerCase(),group,id+' material');
    assert(!card.bonus && card.detail.length<=104,id+' description');
  }
  assert.equal(roundels.size,cards.length,'Require one mosaic per choice');
  for(const {id} of cards){need('m_'+id);need('i_'+id);}
  const chordBlock=src.match(/FChordText Chords\[\]\s*=\s*\{([\s\S]*?)\};/);
  assert(chordBlock,'Missing chord descriptions');
  const groups=Array.from(chordBlock[1].matchAll(/\{TEXT\("(\w+)"\)/g),m=>m[1]);
  assert.deepEqual(groups.sort(),['Bronze','Flame','Glass','Gold','Water']);
  for(const g of groups){
    assert.equal(pool.filter(o=>o.group===g.toLowerCase() && !o.hero).length,4,g+' common choices');
    need('i_chord_'+g.toLowerCase());
  }
  // Compare the percentage printed on each card to the simulation branch
  // which awards it, including the fallback after all terms are taken.
  for(const {id,group,bonus} of stakes){
    const card=cards.find(c=>c.id===id);
    assert.equal(card.bonus,bonus,id+' loot');
    assert.equal(card.group,group,id+' family');
    assert(card.detail.length<=88,id+' description');
  }
  for(const name of ['miriam','basil','theodote','zoe'])need('p_'+name);
  const heroNames={martim:'martim',toxotes:'eudokia',kandelaptes:'thekla',varangian:'ragna',spatharios:'niketas',melodos:'irene',alchemist:'yusuf'};
  for(const [id,face] of Object.entries(heroNames)){
    const special=pool.filter(c=>c.hero===id);
    assert.equal(special.length,1,id+' signature');
    assert(script.includes('#rewards sample seal_'+id+'|boon/boon '+special[0].id+'|'),id+' signature missing from review');
    need('s_'+(id==='martim'?'kontaratos':id));need('p_'+face);
    if(['martim','toxotes','kandelaptes'].includes(id))need('prop_'+id);
  }
  for(const key of ['off_melodos','off_spatharios','prop_flask','narthex','mosaic-talents','choice','key-art','nave_gilded','nave_drowned','nave_burning']) need(key);
  const refits=JSON.parse(read('Content/Rules/refits.json'));
  const items=[...JSON.parse(read('Content/Rules/items.json')),...refits];
  assert.equal(refits.length,12,'Returning weapon grade count');
  assert.equal(new Set(items.map(x=>x.id)).size,60,'Every grade must retain a unique rule identifier');
  for(const [set,owner] of Object.entries({mattock:'martim',crossbow:'toxotes',codex:'kandelaptes'})){
    const baseItems=items.filter(x=>x.hero===owner && x.slot==='weapon' && !x.weaponSet);
    const alternates=refits.filter(x=>x.hero===owner && x.weaponSet===set);
    assert.equal(baseItems.length,4); assert.equal(alternates.length,4);
    for(const item of baseItems){
      const paired=alternates.find(x=>x.grade===item.grade);
      assert(paired,set+' missing '+item.grade);
      assert.equal(paired.price,item.price);assert.deepEqual(paired.stats,item.stats);
      assert.equal(paired.trait,item.trait);
    }
  }
  const variants=new Map();
  for(const item of items) {
    const prop=item.slot==='weapon' && ['varangian','spatharios','melodos','alchemist'].includes(item.hero);
    const family=item.weaponSet||(prop?item.hero:'');
    if(family){
      const grade=['Plain','Worked','Gilded','Imperial'].indexOf(item.grade);
      assert(grade>=0,'Unknown grade '+item.grade);
      const key='prop_'+family+'_'+grade;
      need(key);
      const {file,x,y,w,h}=atlas.get(key);
      assert.equal(file,'Props.png');
      const pixels=await sharp(path.join(dir,file)).extract({left:x,top:y,width:w,height:h})
        .resize(80,80).flatten({background:'#201917'}).raw().toBuffer();
      if(!variants.has(family))variants.set(family,new Map());
      const versions=variants.get(family);
      for(const [prior,other] of versions){
        let changed=0;
        for(let i=0;i<pixels.length;i+=3){
          const delta=Math.max(...[i,i+1,i+2].map(j=>Math.abs(pixels[j]-other[j])));
          if(delta>8)changed++;
        }
        assert(changed>44,'Nearly identical 80px stock art for '+prior+' and '+key);
      }
      versions.set(key,pixels);
    }else need('item_'+item.id);
    need('f_'+item.grade.toLowerCase());
  }
  assert.equal(variants.size,7,'Seven rendered weapon families');
  for(const [family,versions] of variants)assert.equal(versions.size,4,family+' needs four grades');
  const paths=Object.assign(...['talents','more_talents'].map(p=>JSON.parse(read('Content/Rules/'+p+'.json'))));
  let tiles=0;
  for(const hero of Object.keys(heroNames))for(const p of paths[hero==='martim'?'kontaratos':hero]){
    assert.equal(p.tiles.length,5,p.name);
    for(const t of p.tiles){ need('i_'+t.id);tiles++; }
  }
  assert.equal(tiles,105);
  const aliases=new Map(Array.from(src.matchAll(/\{TEXT\("(\w+)"\),TEXT\("(\w+)"\)\}/g),m=>[m[1],m[2]]));
  let count=0;
  for(const [,id] of read('Source/Vigil/VigilSkills.cpp').matchAll(/\{TEXT\("(\w+)"\),\s*TEXT\("[^"]+"\),\s*TEXT\("[^"]+"\),\s*\d+,\s*\d+\}/g)){
    need('i_'+(aliases.get(id)||id)); count++;
  }
  assert.equal(count,24,'Skill contract');
  const args=process.argv.slice(2);
  const trials=src.match(/FTrialText Trials\[\]\s*=\s*\{([\s\S]*?)\};/);
  assert(trials,'Practice gallery is missing');
  const exercise=Array.from(trials[1].matchAll(/\{TEXT\("(\w+)"\),TEXT\("([^"]+)"\),TEXT\("(\w+)"\),TEXT\("([^"]+)"\),\s*TEXT\("([^"]+)"\)/g),
    ([,id,title,icon,watch,help])=>({id,title,icon,watch,help}));
  const order=['practice_post','guard_post','chain_warden','bellfounder','porphyry_empress','sounder','quadriga','horologist','echo','keeper'];
  assert.deepEqual(exercise.map(x=>x.id),order,'Watch order and drill identifiers');
  assert.deepEqual(exercise.map(x=>x.watch),['Untimed','Untimed','Watch III','Watch III','Watch VI','Watch VI','Watch IX','Watch IX','Watch XII','Watch XII']);
  assert.equal(new Set(exercise.map(x=>x.icon)).size,exercise.length,'Each trial needs a distinct seal');
  for(const {id,icon,help} of exercise) {
    need(icon);
    assert(help.length>=30 && help.length<=140,'Missing or long help for '+id);
    assert(script.includes('trial '+id+'|practice/trial '+id+'|'),'Practice selection is untested for '+id);
  }
  for (const verb of ['guarded','perfect','dodge','clear'])
    assert(hud.includes('Result==TEXT("'+verb+'")'),'Missing guard drill response '+verb);
  assert(hud.includes('VigilCombat::CanExecute') && hud.includes('StaggerLevel('),'Execution opening is untested');
  assert(script.includes('#recovery savecopy|') && script.includes('#recovery no|narthex/savecopy|'),'Safe save copy cancel path');
  const recovery=script.split(/\r?\n/).filter(line=>line.startsWith('#recovery ')).map(line=>line.slice(10));
  const rewards=script.split(/\r?\n/).filter(line=>line.startsWith('#rewards ')).map(line=>line.slice(9));
  assert(rewards.some(r=>r.startsWith('sample full|pause/')) && rewards.some(r=>r.startsWith('sample new_terms|choice/')),
    'Missing complete chord or oath hand');
  for(const field of ['OilCharges','OilRecharge','bBrine','PaidUntil','BorrowedUntil'])assert(hud.includes(field),'Missing status '+field);
  const refit=script.split(/\r?\n/).filter(line=>line.startsWith('#refit ')).map(line=>line.slice(7));
  const dawn=script.split(/\r?\n/).filter(line=>line.startsWith('#dawn ')).map(line=>line.slice(6));
  const access=script.split(/\r?\n/).filter(line=>line.startsWith('#access ')).map(line=>line.slice(8));
  const origin=script.split(/\r?\n/).filter(line=>line.startsWith('#origin ')).map(line=>line.slice(8));
  assert.deepEqual(origin.map(x=>x.split('|')[0]),[
    'begin','keyboard','gamepad','mouse','restore','blocked','guide','roster','guest','waiting',
    'boon','confirm','terms','last','vote','pause','dawn','done'].map(x=>'sample '+x),
    'Original review must use only the isolated scenarios');
  assert.deepEqual(boons.slice(0,9),['ember_step','lit_edge','kindling','gold_answer','last_leaf',
    'gilders_hand','toll','deep_voice','aftersound'],'Original boon deck');
  assert.deepEqual(oaths.slice(0,6),['full_benches','two_captains','oil_on_water',
    'second_breath','dry_throat','heavy_hands'],'Original oath deck');
  assert.deepEqual(access.filter(line=>line.startsWith('padbind ')).map(line=>line.split('|')[0]),
    ['padbind Gamepad_RightShoulder','padbind Gamepad_FaceButton_Top','padbind Gamepad_FaceButton_Left','padbind Gamepad_LeftTrigger']);
  assert(access.some(x=>x.startsWith('sample flank|fight|')) && access.some(x=>x.startsWith('sample help|fight|')));
  assert(access.includes('sample flight|fight|132_flight'),'Missing airborne and ally cue fixture');
  assert(access.includes('sample jam|fight|156_clock_jam'),'Missing stale-dial clock check');
  assert(rewards.includes('sample premium|choice/oath heavy_hands|155_boss_premium'),'Missing signed boss-bonus comparison');
  assert(!access.some(x=>x.startsWith('yes|')),'Settings review must not save');
  assert.deepEqual(dawn.filter(line=>line.startsWith('skip ')).map(line=>line.split('|')[0]),['skip enter','skip pad','skip click']);
  assert(dawn.some(line=>line.startsWith('sample settled|result/return|')) &&
    dawn.some(line=>line.startsWith('sample ring|result/return|')),'Missing immediate and earlier result checks');
  assert(dawn.includes('sample continue|result/watch|148_party_continues') &&
    dawn.includes('sample ten|result/return|149_watch_ten') && dawn.includes('sample eleven|result/return|150_watch_eleven') &&
    dawn.includes('next|result/next|152_purse_repeat') && dawn.includes('next|result/prev|153_last_loss') &&
    dawn.includes('sample bank|result/return|154_ring_gear'),'Missing receipt or ring-out examples');
  assert.equal(refit.filter(row=>row.startsWith('refit|')).length,6,'Refit and restore every bound weapon');
  assert.deepEqual(refit.filter(row=>row.startsWith('sample fighter ')).map(x=>x.split('|')[0]),
    ['sample fighter 1','sample fighter 2','sample fighter 0']);
  let route=script;
  if(args.includes('--faces')){
    route=route.replace(/^#faces /gm,'');
    if(args.includes('--study'))route=route.replace(/^#study /gm,'');
  }
  const review=args.includes('--origin')?origin:args.includes('--access')?access:args.includes('--dawn')?dawn:args.includes('--refit')?refit:args.includes('--rewards')?rewards:args.includes('--recovery')?recovery:lines(route), captures=new Set();
  assert(review.length,'Empty review fixture');
  for(const row of review){
    const cells=row.split('|');
    assert.equal(cells.length,3,row);
    if(!cells[2])continue;
    assert(/^[a-z\d_-]+$/i.test(cells[2]),row);
    assert(!captures.has(cells[2]),row);
    captures.add(cells[2]);
  }
  const targetFolder=args.find(a=>a!=='--faces' && a!=='--study' && a!=='--recovery' && a!=='--rewards' && a!=='--refit' && a!=='--dawn' && a!=='--access' && a!=='--origin');
  if(targetFolder){
    const folder=path.resolve(targetFolder);
    const report=fs.readFileSync(path.join(folder,'Report.txt'),'utf8');
    const [status,...rows]=lines(report);
    assert(status.startsWith('VIGIL_UI_REVIEW PASS steps='+review.length+'/'+review.length+
      ' captures='+captures.size+' errors=0 '),'Review is stale or incomplete. '+status);
    assert.equal(rows.length,review.length,'One receipt per navigation step');
    for(const [i,row] of rows.entries()){
      const [n,shot,page,focused,buttons,ready,eyes]=row.split('|').map(x=>x.trim());
      const [,wanted,capture]=review[i].split('|');
      const [target,focus]=wanted.split('/');
      assert.equal(+n,i+1,row);
      assert.equal(shot,capture,row);
      assert.equal(page.toLowerCase(),target.toLowerCase(),row);
      if(args.includes('--access') && target==='fight') assert.equal(Number.parseInt(buttons,10),0,'Combat must not expose menu actions');
      else assert(focused && Number.parseInt(buttons,10)>0,'No accessible control in '+row);
      if(focus)assert.equal(focused,focus,row);
      if(args.includes('--dawn') && focus==='skipdawn')assert.equal(Number.parseInt(buttons,10),1,'Only skip is available during dawn');
      const close=/^4[0-8]_face_/.test(shot);
      if(close || /^0[2-8]_/.test(shot)){
        const [tag,seconds]=(ready||'').split(' ');
        assert(tag==='ready' && Number.isFinite(+seconds) && +seconds>=(close?1:.08),
          'Preview was not resident long enough in '+row);
      }
      if(close){
        const [tag,x,y,yaw]=(eyes||'').split(' ');
        const wantedYaw=shot.startsWith('47_')?30:shot.startsWith('48_')?-30:0;
        assert(tag==='eyes' && +x>=.58 && +x<=.75 && +y>=.33 && +y<=.53 && Math.abs(+yaw-wantedYaw)<=4.5,
          'Missing or misplaced portrait anchor in '+row);
      }
    }
    let width=0,height=0;
    for(const name of captures){
      const photo=sharp(path.join(folder,name+'.png'));
      const meta=await photo.metadata();
      width||=meta.width;height||=meta.height;
      assert.equal(meta.width,width);assert.equal(meta.height,height);
      if(/^(0[2-8]_|4[0-8]_face_)/.test(name))await checkFighterWashes(photo,name,width,height);
      const stats=await photo.removeAlpha().stats();
      assert(stats.channels.some(c=>c.stdev>10 && c.max>150),'Blank capture '+name);
    }
    console.log('Validated '+captures.size+' live screenshots at '+width+' × '+height+'.');
  }
  console.log('PASS  '+pages.size+' textures, '+atlas.size+' regions, '+checks+' references.');
  console.log('Seven heroes, '+count+' skills, '+tiles+' tiles, '+items.length+' equipment entries, '+boons.length+' boons, '+oaths.length+' oaths, '+review.length+' UI steps, '+captures.size+' shots.');
}
main().catch(err=>{console.error(err);process.exitCode=1;});
