// Small, deterministic tessera painter. All distances are in pixels on a
// 320-pixel roundel. Each run of stones follows its own curve, so a crest,
// blade or strap can sit at a different angle from the glass beneath it.
'use strict';
const TAU=Math.PI*2, EDGE=320, SCALE=3, SIZE=EDGE*SCALE;
const {sin,cos,hypot,atan2,round,abs,min,max,floor}=Math;
const frac=t=>t-floor(t);
const clamp=t=>min(1,max(0,t));
const RGB=h=>[0,2,4].map(i=>parseInt(h.slice(i,i+2),16));
const oval=(x,y,rx,ry=rx)=>'M'+(x-rx)+' '+y+'a'+rx+' '+ry+' 0 1 1 '+(2*rx)+' 0a'+rx+' '+ry+' 0 1 1 '+(-2*rx)+' 0Z';
const ink='#251514',cold='#10172a';
const tones={
  night:'202642 13182c 222031 0b0e21',
  gold:'fff5be fbc95a eaa432 ca7322 7e3813',
  goldleaf:'c3731e ffd05a ffee96 f4ac33 a15017',
  metal:'823f17 d58a31 ffe393 fbc752 c66e1d 8c3613',
  honey:'fee892 f9b842 cf6718 8a3415',
  red:'ffb943 e26120 a12d18 530e14',
  ruby:'fc6950 c9312b 7d1423 3a0e1c',
  rust:'ed9442 c7531f 752618 46141a',
  dark:'a65b24 6f371b 492118 251117',
  cream:'fffff2 fff2c2 f3ce78 c68330',
  teal:'b4fff0 49d5c5 0da5aa 0b6e83 073754',
  tide:'70eed7 1ba8b6 0c6b8e 17426f',
  wave:'d9fff0 70e6e0 10b8bf 0b8798 0a5978',
  pearl:'ffffec c8fffa 82daeb 658ac2',
  glacier:'e8fffc b4eef6 7dcaef 6686db 3f3995',
  azure:'a4e5ff 6ba3ea 4850a2 292767',
  violet:'f9e9ff c2a7ef 8660ba 473492',
  plum:'d4a8eb 975ebf 693485 411e6e',
  steel:'fff4ca d3c098 969586 53463e',
  bone:'fff9d6 eec88d c39153 6f3519',
};
function gradients(){
  return Object.entries(tones).map(([id,row])=>{
    const colors=row.split(' ');
    const attrs=id==='metal' || id==='goldleaf'?'x2=".95" y2=".12"':id==='wave'?'x2=".28" y2=".88"':'x2=".33" y2=".96"';
    return '<linearGradient id="'+id+'" '+attrs+'>'+colors.map((c,i)=>'<stop offset="'+i/(colors.length-1)+'" stop-color="#'+c+'"/>').join('')+'</linearGradient>';
  }).join('')+
  [['jewel','ffc4a3 f73826 a8101c 3d0b1a'],['boss','fffbd1 ffc953 b16119 482217'],
   ['lapis','efffff 76d5ff 6156b1 282251']].map(([id,row])=>'<radialGradient id="'+id+'" cx=".34" cy=".28" r=".72">'+row.split(' ').map((c,i)=>'<stop offset="'+i/3+'" stop-color="#'+c+'"/>').join('')+'</radialGradient>').join('');
}
function design(art){
  // Gesture and tessera layers are paired by shape. The latter encodes a
  // coordinate field, not a material colour. It never reaches the game.
  const layers=[],flow=[];
  const center=(x=160,y=160,pitch=9,ratio=1)=>{flow.push({x,y,pitch,ratio});return flow.length-1;};
  const grain=(angle=0,bend=0,pitch=8.6)=>{
    const a=angle*TAU/360;
    flow.push({cos:cos(a),sin:sin(a),bend,pitch});return flow.length-1;
  };
  const ground=center(159,161,10.1);
  let mode=grain(0,6);
  const run=i=>{mode=i;};
  const path=(d,fill,width=2.8,edge=ink)=>layers.push({d,fill,width,edge,mode});
  const line=(d,edge=ink,width=2.7)=>path(d,'none',width,edge);
  const bead=(x,y,r=6,fill='boss',w=2)=>path(oval(x,y,r),fill,w);
  const star=(x,y,r,tilt=0,shade='#fffddb')=>{
    let d='';
    for(let i=0;i<16;i++){
      const a=i*TAU/16+tilt, t=r*(i%2?.105:i%4?.45:1);
      d+=(i?'L':'M')+(x+cos(a)*t)+' '+(y+sin(a)*t);
    }
    layers.push({d:d+'Z',fill:shade,width:.7,edge:'#fff0ba',mode:ground,glint:true});
  };
  art({path,line,oval,bead,star,center,grain,run,ink,cold});
  const value=s=>s==='none'||s.startsWith('#')?s:'url(#'+s+')';
  const xml=(mask=false,glints=false)=>Buffer.from('<svg xmlns="http://www.w3.org/2000/svg" width="'+SIZE+'" height="'+SIZE+
    '" viewBox="0 0 320 320" stroke-linejoin="round" stroke-linecap="round">'+
    (mask||glints?'':'<defs>'+gradients()+'</defs>')+
    (glints?'':'<rect width="320" height="320" fill="'+(mask?'#000':'url(#night)')+'"/>')+
    layers.filter(l=>!!l.glint===glints).map(({d,fill,width,edge,mode})=>{
      const id='rgb('+min(255,mode*8)+',0,0)';
      return '<path d="'+d+'" fill="'+(mask?fill==='none'?'none':id:value(fill))+'" stroke="'+(mask?id:value(edge))+'" stroke-width="'+width+'"/>';
    }).join('')+'</svg>');
  if(flow.length>32)throw Error('Mosaic flow table exhausted');
  return {field:xml(true),paint:xml(),glints:layers.some(l=>l.glint)?xml(false,true):null,flow};
}
// Integer coordinates make the variation independent of build order.
function hash(x,y,seed){
  let t=Math.imul(x,17332673)^Math.imul(y,217645177)^seed;
  t=Math.imul(t^(t>>>16),0x7feb352d);
  t=Math.imul(t^(t>>>15),0x846ca68b);
  return ((t^(t>>>16))>>>0)/4294967296;
}
function tessellate(rgba,map,rim,flow,seed){
  const border=['120e18','482211','ffdf83','f7c551','ef9f2b','994212','7e2119','b23421','346b93','66edd9','1ca7b1','ae8acf','6ea4ea','d2f8fc'].map(RGB);
  // Each material has its own cloisonné border. A narrow dark
  // fillet separates the motif from the wire, including at thumbnail size.
  for(let j=0,i=0;j<SIZE;j++)for(let k=0;k<SIZE;k++,i+=4){
    const x=(k+.5)/SCALE, y=(j+.5)/SCALE, dx=x-160,dy=y-160;
    const rr=hypot(dx,dy);
    if(rr>=159.6){rgba[i+3]=0;continue;}
    const grain=hash(k,j,seed+7)-.5;
    const local=hash(k>>2,j>>2,seed+13)-.5;
    const stone=hash(k>>3,j>>3,seed+23)-.5;
    let cr=rgba[i],cg=rgba[i+1],cb=rgba[i+2],mortar=0,shine=0,contrast=0,gild=0;
    if(rr>=143){
      const a=atan2(dy,dx)/TAU+.5, n=rr-144;
      let b=0;
      if(n>13.15) b=n>14.5?4:2;
      else if(n<=.65 || n>12) b=0;
      else if(rim==='water'){
        const h=frac(a*32), t=5.95+3.15*sin(TAU*h);
        b=abs(t-n)<1.5?3:n<t?8:10;
        if(abs(t-n)<2.4&&abs(t-n)>1.5)b=0;
        if(abs(h-.25)<.102&&n<4.3)b=9;
        if(abs(h-.75)<.102&&n>8)b=2;
      }else if(rim==='glass'){
        const h=frac(a*40)-.5, t=abs(h*2)+abs((n-6.5)/5.8);
        b=t<.88?(n<6.5?13:h<0?12:11):t<1.12?0:3;
      }else if(rim==='flame'){
        const h=frac(a*36), fire=abs(h-.5)*21;
        b=n<fire+.9?6:n<fire+2?0:n>8?2:4;
        if(n<2 || n>11)b=3;
      }else if(rim==='bronze'){
        const h=frac(a*50)-.5,t=hypot(h*18,n-6.2);
        b=t<3.9?(t<1.8?2:h<0?3:5):t<5.1?1:0;
        if(n<1.8 || n>11)b=4;
      }else if(rim==='gold'){
        // Meander made from paired turns in the same radial tessera band.
        const u=frac(a*35)*10,v=(n-1)/1.1;
        const key=(u<1.4 && v<8.4)||(u>8.6 && v>1.6)||
          (v<1.8 && u<7.2)||(v>8.2 && u>2.8)||(u>5.6 && u<7.2 && v<6.8)||
          (u>2.8 && u<4.4 && v>3.2)||(v>3.2 && v<5 && u>3 && u<7);
        b=key?(n<6?3:2):0;
      }else{
        const h=frac(a*48)-.5,v=n-6.5;
        b=(floor(a*48)%2)?6:7;
        if(abs(v)<1.4||abs(h)<.11)b=4;
        if(abs(h)<.22&&abs(v)<3.9)b=0;
        if(abs(h)<.17&&abs(v)<2.75)b=(h<0&&v<1)?2:3;
        if(n<2.2 || n>10.5)b=3;
      }
      [cr,cg,cb]=border[b];
      contrast=hash(floor(a*96),floor(rr/6),seed)*.38-.16;
      if(n<12&&n>0&&frac(a*96)<.093)mortar=.45;
      shine=(grain+local)*13;
    }else{
      const id=min(flow.length-1,round(map[i]/8)),f=flow[id];
      // Warp around the painted contours. Straight courses have a gentle
      // deviation, and adjacent rows rarely share a joint.
      const ax=x+1.2*sin(.082*y+.025*x)+.62*cos(.157*x-.073*y);
      const ay=y+1.3*cos(.074*x-.034*y)+.6*sin(.15*y+.102*x);
      let u,v;
      if(f.ratio){
        const rx=ax-f.x, ry=(ay-f.y)*f.ratio, r=hypot(rx,ry);
        v=r/f.pitch;
        const cells=max(1,round((floor(v)+.48)*TAU));
        u=atan2(ry,rx)*cells/TAU;
      }else{
        const xx=(ax-160)*f.cos+(ay-160)*f.sin;
        const yy=(ay-160)*f.cos-(ax-160)*f.sin;
        u=xx/f.pitch;
        v=(yy+f.bend*sin(.027*xx+.011*yy))/f.pitch;
      }
      const row=floor(v);
      u+=hash(row,id,seed)*15;
      const col=floor(u);
      const fu=frac(u), fv=frac(v);
      const wear=hash(row,col,seed), side=hash(row,col,seed+29),slope=hash(row+1,col,seed+71);
      // Ragged edges, worn corners, hairline bevels, bright smalt and the
      // occasional pinhole. Keep dark lapis distinct from brown mortar.
      const gx=min(fu,1-fu),gy=min(fv,1-fv);
      const dist=min(gx,gy,(gx+gy-.047)*.71)+grain*.015+local*.031+stone*.023;
      const width=.046+side*.027;
      const lip=clamp(1-abs(dist-width-.033)*18);
      mortar=clamp(.5+(width-dist)*14);
      contrast=(wear-.48)*.39+(side-.47)*.13+grain*.19+local*.16+stone*.18;
      if(wear>.91&&slope>.7)contrast+=.15;
      const edge=(gx<gy?fu:fv)<.5?1:-1;
      const gold=cr>88&&cr>cb;
      shine=lip*edge*(16+23*slope)+(slope-.5)*10+grain*12+local*11+stone*10;
      if(id===0){
        contrast+=.03;
        shine+=hash(col,row,seed+201)>.95?9:0;
        gild=clamp(lip*edge)*max(0,(side-.43)*90);
      }else if(gold)gild=clamp((side-.7)*5)*clamp((stone-.25)*8)*24;
      if(hash(k>>1,j>>1,seed+56)>.989)contrast-=.33;
    }
    const c=1+contrast;
    const t=mortar*.87;
    const bed=9+grain*7+stone*7;
    rgba[i]=min(255,max(0,(cr*c+shine+gild)*(1-t)+(bed+12)*t));
    rgba[i+1]=min(255,max(0,(cg*c+shine+gild*.59)*(1-t)+(bed+2)*t));
    rgba[i+2]=min(255,max(0,(cb*c+shine+gild*.16)*(1-t)+(bed+3)*t));
  }
}
async function paint(sharp,id,entry){
  const {field,paint,glints,flow}=design(entry.draw);
  const render=v=>sharp(v).ensureAlpha().raw().toBuffer();
  const [pixels,map]=await Promise.all([render(paint),render(field)]);
  const seed=Array.from(id).reduce((v,c)=>Math.imul(v,31)+c.charCodeAt(0)|0,1759);
  tessellate(pixels,map,entry.family,flow,seed);
  let art=sharp(pixels,{raw:{width:SIZE,height:SIZE,channels:4}});
  if(glints){
    art=sharp(await art.composite([{input:glints}]).png({compressionLevel:1}).toBuffer());
  }
  return art.resize(EDGE).png().toBuffer();
}
module.exports=paint;

