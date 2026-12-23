// A mosaic tile has a dominant mark and a smaller inlaid effect mark. Keep
// the keys coupled to the gameplay JSON so renamed or omitted tiles fail here.
const assert=require('node:assert/strict');
const fs=require('node:fs');
const recipes={
  oak_haft:'axe guard',ballast:'guard steady',iron_grip:'axe stamina',long_oath:'axe_guard watch',hold_fast:'living_gate axe',
  broad_edge:'axe wide',axe_bite:'axe bleed',long_keel:'axe_drive sprint',keel_bell:'axe_drive rung',breaker_wave:'axe_winter shockwave',
  cornered:'might health',oars_rest:'stamina axe',trade_fury:'fervour axe',vengeance:'axe might',blood_price:'axe_winter bleed',
  quick_parry:'guard watch',parry_return:'guard stamina',guard_bite:'guard heavy',mirror_length:'sabre_counter watch',mirror_bloom:'sabre_counter shockwave',
  red_needle:'sabre_cut bleed',long_thread:'bleed watch',seam_rip:'bleed keen',silk_sway:'sabre_dawn wide',scarlet_ribbon:'sabre_dawn bleed',
  light_sandals:'feet dodge',long_needle:'sabre_cut sprint',courier:'sprint sword',quick_return:'sabre_counter sabre_cut',last_word:'sword execute',
  ring_outward:'bell_wave wide',bronze_choir:'bell might',low_note:'rung watch',clear_tone:'guard rung',resonance:'bell_wave shockwave',
  warm_bells:'bell_heal health',wide_vespers:'bell_heal wide',steady_voice:'revive sprint',kind_hands:'revive health',matins:'bell_heal lamp',
  tower_guard:'bell guard',tower_mace:'bell stamina',chime:'rung fervour',broad_bell:'bell_choir wide',fourth_bell:'bell_choir shockwave',
  deep_well:'vial_spray wide',salt_crust:'soaked watch',boiler:'vial_spray heavy',vapour:'soaked fervour',scald:'vial_spray flame',
  long_tube:'vessel wide',quick_pump:'vessel dodge',stout_stock:'vessel heavy',wide_pot:'vial_pool wide',double_nozzle:'vessel vessel',
  smoulder:'burning watch',ash_mark:'burning might',oilskin:'guard flame',spark:'vial_pool sprint',sun_fountain:'vial_fire lamp'
};
module.exports=function tiles(glyphs,rules){
  const symbols={};
  for (const [id,src] of glyphs) {
    const svg=Buffer.isBuffer(src)?src.toString('utf8'):fs.readFileSync(src,'utf8');
    const mark=svg.substring(svg.indexOf('<g fill="none"'),svg.lastIndexOf('</svg>'));
    assert(mark.startsWith('<g '),id);
    symbols[id.slice(2)]=mark.replaceAll('url(#a)','url(#metal)').replace(/#[0-9a-f]{6}/gi,s=>s.toLowerCase()==='#191414'?s:'@inlay');
  }
  let count=0;
  for (const [hero,paths] of Object.entries(rules)) {
    const enamel={varangian:'#7c4632',spatharios:'#22586b',melodos:'#63416a',alchemist:'#216147'}[hero];
    const pigment=['#6fdacb','#e68a55','#d2b4ff'];
    for(const [p,path] of paths.entries())for(const t of path.tiles){
      assert(recipes[t.id],'Missing glyph recipe '+t.id);
      const [main,effect]=recipes[t.id].split(' ');
      assert(symbols[main]&&symbols[effect],t.id);
      const inlay=pigment[p];
      const embed=(key,x,y,s)=>'<g transform="translate('+x+' '+y+') scale('+s+') translate(-16 -16)">'+symbols[key].replaceAll('@inlay',inlay)+'</g>';
      const result='<svg xmlns="http://www.w3.org/2000/svg" width="112" height="112" viewBox="0 0 32 32">'+
        '<defs><linearGradient id="metal" x1=".12" y1=".1" x2=".45" y2=".95"><stop stop-color="#fff3cf"/><stop offset=".33" stop-color="#dfaa5d"/><stop offset=".68" stop-color="#fff1b9"/><stop offset="1" stop-color="#d8a354"/></linearGradient>'+
        '<radialGradient id="field" cx=".37" cy=".2" r=".95"><stop stop-color="'+enamel+'"/><stop offset="1" stop-color="#0d0a0c"/></radialGradient></defs>'+
        '<circle cx="16" cy="16" r="15.25" fill="url(#field)" stroke="#b58955" stroke-width=".73"/>'+
        '<circle cx="16" cy="16" r="13.98" fill="none" stroke="url(#metal)" stroke-width=".57" opacity=".62" stroke-dasharray=".7 1.55"/>'+
        embed(main,13,17.5,.79)+'<circle cx="22.1" cy="10.6" r="6.1" fill="#181011" stroke="'+inlay+'" stroke-width=".57"/>'+
        embed(effect,22.1,10.6,.49)+'</svg>';
      glyphs.push(['i_'+t.id,Buffer.from(result)]);
      count++;
    }
  }
  assert.equal(count,Object.keys(recipes).length,'Stale mosaic definitions');
};
