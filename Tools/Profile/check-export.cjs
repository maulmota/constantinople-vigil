// Execute the export page against isolated fixtures. No running browser or user storage.
const {readFileSync}=require('node:fs');
const {resolve}=require('node:path');
const {runInNewContext}=require('node:vm');
const assert=require('node:assert/strict');
const {Blob}=require('node:buffer');
const path=resolve(__dirname,'../../../Threejs/public/to-unreal.html');
const code=readFileSync(path,'utf8').match(/<script>([\s\S]*?)<\/script>/)[1];
const first=readFileSync(resolve(__dirname,'browser-v1.json'),'utf8');
const full=readFileSync(resolve(__dirname,'browser-v1-full.json'),'utf8');
const key='vigil.profile.v1';
function page(main,mirror,unavailable=false){
    const downloads=[],items={save:{disabled:true},backup:{hidden:true},who:{},status:{}};
    const sources=new Map([[key,main],[key+'.backup',mirror]]);
    const localStorage={getItem(k){assert(sources.has(k));if(unavailable)throw Error('Storage denied');return sources.get(k)}};
    const document={getElementById:id=>items[id],body:{appendChild(){}},
        createElement:k=>{ assert.equal(k,'a');return {click(){downloads.push({name:this.download,file:this.href})},remove(){}} }};
    const URL={createObjectURL:blob=>blob,revokeObjectURL(){}};
    runInNewContext(code,{document,localStorage,URL,Blob,setTimeout:fn=>fn()});
    return {items,downloads};
}
async function verify(){
    for(const setup of [[null,null],['{',null],[first,full,true],['{"version":2}',null]]){
        const {items,downloads}=page(...setup);
        assert(items.save.disabled && items.backup.hidden && downloads.length===0);
    }
    for (const setup of [[first,first],[full,null],['invalid',full],[null,first],[full,first]]){
        const {items,downloads}=page(...setup);
        assert(!items.save.disabled && downloads.length===0);
        const expected=setup[0]===first||setup[0]===full?setup[0]:setup[1];
        for(const fighter of JSON.parse(expected).roster)assert(items.who.textContent.includes(fighter.name));
        items.save.onclick();
        assert.equal(await downloads[0].file.text(),expected);
        assert.match(downloads[0].name,/^Vigil-(Fighters|Backup)-\d{4}-\d\d-\d\d\.json$/);
        if (setup[0]===full&&setup[1]===first){
            assert(!items.backup.hidden);items.backup.onclick();
            assert.equal(await downloads[1].file.text(),first);
        } else assert(items.backup.hidden);
    }
    console.log("PASS 9 export scenarios. Names, mirror selection, local-only data and byte-exact JSON.");
}
verify().catch(error=>{ console.error(error); process.exitCode=1; });
