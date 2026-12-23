// Atlas & texture pipeline for Vigil. Source assets are in the original game's public/ui.
// No npm install needed here. See README.md. Rerun after adding character portraits and props.
const fs = require('node:fs');
const path = require('node:path');
const os = require('node:os');
const assert = require('node:assert/strict');
const root = path.resolve(__dirname, '../..');
const ui = path.resolve(root, '../Threejs/public/ui');
const dir = path.resolve(root, 'Content/Interface');
const modules = path.join(os.homedir(), '.cache/codex-runtimes/codex-primary-runtime/dependencies/node/node_modules');
const sharp = require(require.resolve('sharp', {paths:[__dirname,modules]}));
const mint = require('./coins.cjs');
const mosaic = require('./mosaic.cjs');
const roundels = require('./roundels.cjs');
sharp.concurrency(2);
sharp.cache(false);
const xml = s => Buffer.from(s, 'utf8');
const files = (sub, ext) => fs.readdirSync(path.join(ui,sub)).filter(f=>f.endsWith(ext)).sort().map(f=>[path.basename(f,ext),path.join(ui,sub,f)]);
const art = new Map();
const leaf = '#f4c777', light = '#fff2c0';
const rim = (size) => '<circle cx="16" cy="16" r="15.7" fill="#121015" stroke="#8a5f36" stroke-width=".55"/><circle cx="16" cy="16" r="14.8" fill="url(#ground)" stroke="url(#metal)" stroke-width=".6"/><circle cx="16" cy="16" r="13.4" fill="none" stroke="' + leaf + '" stroke-width=".5" stroke-dasharray=".5 1.25" opacity=".65"/>';
const glyph = (name, bg, pathData, accent, size=112) => xml(
    '<svg xmlns="http://www.w3.org/2000/svg" width="'+size+'" height="'+size+'" viewBox="0 0 32 32"><defs>'+
    '<radialGradient id="ground" cx=".34" cy=".32" r=".9"><stop stop-color="'+bg+'"/><stop offset="1" stop-color="#100f10"/></radialGradient>'+
    '<linearGradient id="metal" x1=".1" y1="0" x2=".5" y2="1"><stop stop-color="'+light+'"/><stop offset=".3" stop-color="'+leaf+'"/><stop offset=".5" stop-color="#b98945"/><stop offset=".75" stop-color="'+light+'"/><stop offset="1" stop-color="#bc8844"/></linearGradient>'+
    '</defs>'+rim(size)+'<g fill="none" stroke="url(#metal)" stroke-width="1.6" stroke-linecap="round" stroke-linejoin="round"><path d="'+pathData+'"/><path d="'+accent+'" stroke-width=".7" fill="url(#metal)"/></g></svg>'
);
// Bespoke etched forms for the new kits. Colour and contours read independently.
const axes = '#5c2b20', steel = '#173949', voice = '#452944', brass = '#154534';
const additions = {
    axe:[axes, 'M9 25L21 7M10 26L22 8M6 19L10 22M16 7L24 13','M17 7Q14 12 8 10L7 15Q17 17 20 9ZM21 10L24 11Q23 15 25 19L20 22Q17 17 21 10Z'],
    sword:[steel, 'M8 24L13 19M8 16L16 24M15 14L24 7','M11 17L21 6L26 5L25 10L14 20ZM6 24L8 22L10 24L8 26Z'],
    bell:[voice, 'M7 19Q10 17 10 13A6 6 0 0 1 22 13Q22 17 25 19ZM12 22Q16 25 20 22M16 5V7M6 10L4 13M26 10L28 13','M11 15Q11 9 15 9L14 15ZM13 19H19L16 22Z'],
    vessel:[brass,'M12 6H20M14 7V13L8 23Q8 25 10 25H22Q24 25 24 23L18 13V7M20 12L23 9M11 12L9 9','M10 22L13 17Q17 20 19 17L22 22L22 23H10ZM22 5L23 7L25 8L22 9L21 7Z'],
    axe_drive:[axes,'M5 13H12M4 17H10M6 21H11M13 24L21 7M16 7L25 11','M18 9Q15 11 11 7L9 11Q11 15 17 14ZM21 11L24 11Q23 15 26 18L21 21Q18 17 21 11Z'],
    axe_guard:[axes,'M7 9L16 5L25 9Q25 21 16 27Q7 21 7 9Z M16 9V22M11 13L16 18L21 13','M13 10L16 8L19 10L16 13Z'],
    axe_winter:[axes,'M7 9L23 22M25 9L9 22M5 16C4 25 18 29 25 22M6 19C10 26 22 25 26 15','M5 7L11 8L12 14L7 15ZM27 7L21 8L20 14L25 15Z'],
    sabre_cut:[steel,'M6 20L12 18M5 24L11 22M8 14L14 21','M11 16Q21 12 24 6Q25 15 13 19ZM21 20L23 17L25 20L23 23Z'],
    sabre_counter:[steel,'M6 23L21 7M10 8L23 24M5 16L14 25M19 25L25 19','M21 5L26 5L24 10L14 18L12 15ZM6 7L9 7L15 13L13 15L7 10Z'],
    sabre_dawn:[steel,'M5 23Q22 24 26 8M8 26Q25 25 27 16M6 18L12 12M16 5V9M8 7L11 10','M8 21Q21 13 23 7Q22 17 11 22Z'],
    bell_wave:[voice,'M9 9Q4 16 9 23M6 6Q-1 16 6 26M23 9Q28 16 23 23M26 6Q33 16 26 26M12 18H20M16 9V12','M10 18Q12 17 12 14A4 4 0 0 1 20 14Q20 17 22 18L16 21Z'],
    bell_heal:[voice,'M7 21Q16 27 25 21M10 24Q16 28 22 24M6 13L9 10M23 10L26 13','M14 8H18V12H22V16H18V20H14V16H10V12H14Z'],
    bell_choir:[voice,'M6 19Q16 24 26 19M7 22Q16 28 25 22M16 5V8M10 7L8 10M22 7L24 10','M5 17L8 10L11 17ZM11 18L16 8L21 18ZM21 17L24 10L27 17Z'],
    vial_spray:[brass,'M6 17L12 23M10 13L17 20M8 19L15 12M10 21L17 14M17 8L19 5M20 10L25 7M22 13L27 13','M5 19L10 24L8 26L4 22ZM13 11L15 9L20 14L18 16Z'],
    vial_pool:[brass,'M5 20Q16 27 27 20M7 17Q16 22 25 17M8 9L11 12M21 12L24 9','M16 5Q8 17 16 17Q24 17 16 5ZM20 19L23 14L25 19Z'],
    vial_fire:[brass,'M6 12L9 15M24 13L26 9M7 18H4M25 18H28M8 24Q16 27 24 24','M15 5Q21 9 20 15L23 13Q26 20 17 23Q19 19 15 17Q12 20 14 23Q5 19 11 11L13 14Q16 11 15 5Z']
};
const gradients = {
    side: '<linearGradient id="a"><stop stop-color="white"/><stop offset=".39" stop-color="white" stop-opacity=".86"/><stop offset=".78" stop-color="white" stop-opacity=".23"/><stop offset="1" stop-color="white" stop-opacity="0"/></linearGradient>',
    wash: '<linearGradient id="a" x2="0" y2="1"><stop stop-color="white"/><stop offset=".6" stop-color="white" stop-opacity=".24"/><stop offset="1" stop-color="white" stop-opacity="0"/></linearGradient>',
    halo: '<radialGradient id="a"><stop stop-color="white" stop-opacity=".95"/><stop offset=".55" stop-color="white" stop-opacity=".51"/><stop offset="1" stop-color="white" stop-opacity="0"/></radialGradient>',
    rim: '<radialGradient id="a" r=".7"><stop offset=".46" stop-color="white" stop-opacity="0"/><stop offset=".70" stop-color="white" stop-opacity=".25"/><stop offset="1" stop-color="white"/></radialGradient>'
};
function add(key, file, x, y, w, h) {
    assert(!art.has(key), key);
    art.set(key,[file,x,y,w,h]);
}
function publish(file,data) {
    const target=path.join(dir,file);
    if(fs.existsSync(target) && data.equals(fs.readFileSync(target)))return;
    // A running editor may read any of these pages on demand. Make the
    // replacement visible only after its complete image is on disk.
    const pending=target+'.'+process.pid+'.tmp';
    fs.writeFileSync(pending,data,{flag:'wx'});
    try { fs.renameSync(pending,target); }
    finally { if(fs.existsSync(pending))fs.unlinkSync(pending); }
}
async function atlas(name, entries, edge, columns, round=false) {
    const pad = 2, pitch=edge+pad*2, layers=[];
    const width = columns*pitch, height=Math.ceil(entries.length/columns)*pitch;
    const mask = xml('<svg xmlns="http://www.w3.org/2000/svg" width="'+edge+'" height="'+edge+'"><circle cx="50%" cy="50%" r="'+(edge/2-.7)+'" fill="white"/></svg>');
    for (const [i,[id,src]] of entries.entries()) {
        const input=sharp(src,{density:144});
        if(id==='p_yusuf'){
            // Keep the fullness of the grey beard inside the circular seal.
            const {width:w,height:h}=await input.metadata();
            const top=Math.min(h-w,Math.round(h*.05));
            if(top>0)input.extract({left:0,top,width:w,height:w});
        }
        input.resize(edge,edge,{fit:'cover',position:name==='Portraits'?'north':'centre'}).ensureAlpha();
        if(round) input.composite([{input:mask,blend:'dest-in'}]);
        const data = await input.raw().toBuffer();
        const x=(i%columns)*pitch+pad, y=Math.floor(i/columns)*pitch+pad;
        layers.push({input:data,raw:{width:edge,height:edge,channels:4},left:x,top:y});
        add(id,name+'.png',x,y,edge,edge);
    }
    const {data,info:result}=await sharp({create:{width,height,channels:4,background:'#00000000'}}).composite(layers).png({compressionLevel:7}).toBuffer({resolveWithObject:true});
    publish(name+'.png',data);
    console.log(name, entries.length, result.width+'x'+result.height, Math.round(result.size/1024)+' KiB');
}
async function single(id, input, opts={}) {
    const file=id+(opts.jpeg?'.jpg':'.png');
    let texture=sharp(input,opts.svg?{density:144}:{});
    if (opts.width) texture=texture.resize(opts.width);
    const {data,info:result}=await (opts.jpeg?texture.jpeg({quality:93,chromaSubsampling:'4:4:4'}):texture.png()).toBuffer({resolveWithObject:true});
    publish(file,data);
    add(id,file,0,0,result.width,result.height);
}
(async()=>{
    fs.mkdirSync(dir,{recursive:true});
    const glyphs = files('icons','.svg').map(([id,file])=>['i_'+id,file]);
    glyphs.push(...Object.keys(additions).map(k=>['i_'+k,glyph(k,...additions[k])]));
    require('./tiles.cjs')(glyphs,require(path.join(root,'Content/Rules/more_talents.json')));
    const grounds={water:'#165265',glass:'#45386c',oath:'#502126',bronze:'#553018',flame:'#732413',gold:'#68501b'};
    const rewards=[];
    for(const [id,spec] of Object.entries(roundels)){
        // A simplified gold die stays legible at 32 pixels. Use the full
        // tessellated painting only on cards and their confirmation screen.
        glyphs.push(['i_'+id,glyph(id,grounds[spec.family],...spec.icon)]);
        rewards.push(['m_'+id,await mosaic(sharp,id,spec)]);
    }
    glyphs.push(['i_sounder',glyph('sounder','#163f54',
        'M5 17Q15 21 25 16L21 22H11ZM7 25Q10 23 13 25Q16 27 20 25Q23 23 26 25M9 19L22 6M21 7L18 5M13 15L10 10',
        'M18 10L21 5L25 7L23 10L20 11ZM7 8L10 7L13 11L10 13Z')]);
    // The practice seals identify each boss by its silhouette or implement.
    glyphs.push(['i_trial_guard',glyph('guard_post','#30513a',
        'M14 9V23M18 9V23M11 25H21M6 15H26M7 11Q16 4 25 11',
        'M5 13H9V17H5ZM23 13H27V17H23ZM13 6L16 4L19 6V10H13ZM12 15L16 12L20 15L16 18Z')]);
    glyphs.push(['i_trial_warden',glyph('warden','#2a3d4e',
        'M11 7L7 11A3 3 0 0 0 11 15L15 11A3 3 0 0 0 11 7ZM11 11L18 17M16 13L20 9A3 3 0 0 1 24 13L20 17M20 14L16 18A4 4 0 1 0 22 24L24 22',
        'M20 21L26 18L25 25L23 23Z')]);
    glyphs.push(['i_trial_founder',glyph('founder','#6b341d',
        'M8 20L10 13A6 6 0 0 1 22 13L24 20M16 7V5M7 20H25M10 24H22M6 9L9 12M26 9L23 12',
        'M6 19H26L25 22H7ZM13 10L18 9L15 14H19L14 19L15 15H12Z')]);
    glyphs.push(['i_trial_empress',glyph('empress','#632344',
        'M8 17L6 10L12 13L16 6L20 13L26 10L24 17ZM9 20H23M11 23H16M19 23H22M14 26H18',
        'M13 15L16 10L19 15ZM5 8L7 7L8 9L6 10ZM24 9L25 7L27 8L26 10Z')]);
    glyphs.push(['i_trial_quadriga',glyph('quadriga','#1d4846',
        'M9 25Q17 19 15 14L11 17L6 14L13 8L12 5Q23 6 24 18L25 24H14M6 21H10M6 18H9M18 8Q24 9 26 15',
        'M14 7Q22 8 22 21L16 23Q22 17 14 7ZM10 12L12 11L13 12L11 13Z')]);
    // A white crescent, the winding spindle and the rising sun share one
    // inclined orbit. Keep the sun clear of the rim at 40-pixel scale.
    glyphs.push(['i_trial_hour',glyph('horologist','#283d70',
        'M16 4V7M16 24V27M5.5 19Q2 22 7 22C14 22 28 13 27 10Q27 8 24 9M11 25H21M19 7A9 9 0 0 0 7 16M23 11A9 9 0 0 1 19 24',
        'M15 8A8 8 0 1 0 23 19A8.7 8.7 0 0 1 15 8ZM20.5 6L21.6 10.3L25 11.5L21.6 12.6L20.5 16.6L19.2 12.6L15.8 11.5L19.2 10.3Z')]);
    glyphs.push(['i_trial_echo',glyph('echo','#363053',
        'M11 6Q4 8 7 18Q11 20 11 25M21 6Q28 8 25 18Q21 20 21 25M16 5V27',
        'M11 6L12 12L14 15L12 16L12 20L8 18L7 11ZM21 6L20 12L18 15L20 16L20 20L24 18L25 11Z')]);
    // One alternate Q per returning class. A shoulder burst, a bolt
    // passing through the roll and a page ablaze match the new actions.
    glyphs.push(['i_shoulder_break',glyph('shoulder_break','#6b331e',
        'M5 14L11 13M5 18H9M7 22L11 23M20 21L14 25M21 16L28 14M19 12L23 6M22 19L26 22',
        'M9 20Q10 11 16 11Q20 12 21 18L16 22L13 20ZM10 10A3 3 0 1 1 15 7L13 10Z')]);
    glyphs.push(['i_pinning_roll',glyph('pinning_roll','#17453b',
        'M8 19A8 8 0 1 1 21 10M7 22A11 11 0 0 0 25 17M7 21L22 11M5 21L8 23L9 26M10 18L13 22',
        'M17 11L27 7L21 16V13L17 14ZM4 22L8 22L9 25L5 25Z')]);
    glyphs.push(['i_illuminate',glyph('illuminate','#4e2852',
        'M6 14Q12 14 16 17Q20 14 26 14V23Q20 22 16 25Q12 22 6 23ZM16 17V25M9 18L13 19M19 19L23 18M8 8L10 11M24 8L22 11',
        'M16 4Q22 11 17 14Q18 11 15 10Q16 13 14 14Q10 11 16 4Z')]);
    // The Keeper's iron hood, split coat and one escaping wick.
    glyphs.push(['i_trial_keeper',glyph('keeper','#26515a',
        'M9 12Q9 7 16 4Q23 7 23 12L20 14L25 23L19 25M13 25L7 23L12 14L9 12M12 11Q16 8 20 11M16 11V13',
        'M8 22L12 14L12 18L11 22ZM24 22L20 14L20 18L21 22ZM16 15C18 18 21 21 16 24Q17 22 15 20L15 24C10 21 16 17 16 15Z')]);
    await atlas('Icons',glyphs,112,17);
    await atlas('Items',files('items','.webp').map(([id,p])=>['item_'+id,p]),196,8);
    await atlas('Mosaics',files('large','.webp').map(([id,p])=>['m_'+id,p]),320,4,true);
    await atlas('Rewards',rewards,320,5,true);
    const seals=files('seals','.webp').map(([id,p])=>['s_'+id,p]);
    for(const id of ['varangian','spatharios','melodos','alchemist']) seals.push(['s_'+id,await mint(sharp,id)]);
    await atlas('Seals',seals,208,4,true);
    const faces=files('portraits','.webp').map(([id,p])=>['p_'+id,p]);
    for(const id of ['ragna','niketas','irene','yusuf']){
        const file=path.resolve(root,'Art/Portraits',id+'.png');
        faces.push(['p_'+id,file]);
    }
    await atlas('Portraits',faces,384,4,true);
    const props=[];
    const pieces=path.resolve(root,'Tools/Arsenal/out');
    props.push(['prop_martim',path.resolve(root,'Tools/Arsenal/Fidelity/out/martim/icon.png')]);
    for(const kind of ['toxotes','kandelaptes']) props.push(['prop_'+kind,path.join(pieces,kind,'icon.png')]);
    for(const kind of ['spatharios','melodos']) props.push(['off_'+kind,path.join(pieces,kind,'secondary-icon.png')]);
    props.push(['prop_flask',path.join(pieces,'martim/flask-icon.png')]);
    const families={varangian:'varangian',spatharios:'spatharios',melodos:'melodos',alchemist:'alchemist',
        mattock:'martim_mattock',crossbow:'toxotes_crossbow',codex:'kandelaptes_codex'};
    for(const [family,folder] of Object.entries(families))for(let grade=0;grade<4;grade++)
        props.push(['prop_'+family+'_'+grade,path.join(pieces,folder,'icon_'+grade+'.png')]);
    await atlas('Props',props,256,6);
    for(const [id,p] of files('frames','.svg')) if (!['cursor','stamp','room','focus'].includes(id)) await single('f_'+id,p,{svg:true});
    for(const name of ['narthex','choice','mosaic-talents','key-art']) await single(name,path.join(ui,name+'.webp'),{jpeg:true});
    for(const name of ['gilded','drowned','burning']) await single('nave_'+name,path.resolve(root,'../../Game idea/Art/Arena/'+name+'-nave.png'),{width:864,jpeg:true});
    for(const [id,def] of Object.entries(gradients)) await single('g_'+id,xml('<svg xmlns="http://www.w3.org/2000/svg" width="384" height="384"><defs>'+def+'</defs><rect width="384" height="384" fill="url(#a)"/></svg>'));
    const manifest=Array.from(art).sort(([a],[b])=>a.localeCompare(b)).map(([id,row])=>[id,...row].join('|')).join('\n')+'\n';
    publish('Atlas.txt',Buffer.from(manifest));
    console.log('Indexed', art.size, 'sprites.',faces.length,'portraits.',props.length,'weapon renders.');
})().catch(error=>{ console.error(error); process.exitCode=1; });

