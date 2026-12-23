// Forged bronze character seals. Every path describes height, not tint. The
// separate tooling makes class silhouettes as legible at 48px as at 208px.
// The four dies are aligned to the actual axe, sabre, bell and siphon models.
'use strict';
const edge=208, aa=3, n=edge*aa, tau=Math.PI*2, centre=edge/2;
const steps=(count,fn)=>Array.from({length:count},(_,i)=>fn(i)).join('');
const defs='<defs>'+
  '<linearGradient id="haft"><stop stop-color="#4a4a4a"/><stop offset=".5" stop-color="#aaa"/><stop offset="1" stop-color="#525252"/></linearGradient>'+
  '<linearGradient id="edge"><stop stop-color="#393939"/><stop offset=".16" stop-color="#717171"/><stop offset="1" stop-color="#a3a3a3"/></linearGradient>'+
  '<radialGradient id="boss"><stop stop-color="#f3f3f3"/><stop offset=".75" stop-color="#bbb"/><stop offset="1" stop-color="#777"/></radialGradient>'+
  '<linearGradient id="body"><stop stop-color="#404040"/><stop offset=".49" stop-color="#939393"/><stop offset="1" stop-color="#444"/></linearGradient>'+
  '</defs>';
const star=(x,y,r,s=8)=>'<path d="'+steps(2*s,i=>(i?'L':'M')+[x+Math.sin(i*Math.PI/s)*r*(i%2?.41:1),y+Math.cos(i*Math.PI/s)*r*(i%2?.41:1)].join(' '))+'Z"/>';
const studs=(x,y,r,t,count)=>steps(count,i=>'<circle cx="'+(x+r*Math.cos(i/count*tau))+'" cy="'+(y+r*Math.sin(i/count*tau))+'" r="'+t+'" fill="url(#boss)"/>');
const knurl=(x,y,w,count,s=5)=>steps(count,i=>'<path d="M'+x+' '+(y+i*s)+'q'+w/2+' 2 '+w+' -1" fill="none" stroke="#bbb" stroke-width="2.6"/>');
const dies={
  varangian:'<g transform="rotate(25 101 110)">'+
    '<rect x="98" y="29" width="12" height="158" rx="3" fill="url(#haft)"/>'+
    '<path fill="url(#haft)" d="M97 139H111L113 182Q103 185 95 182Z"/>'+
    knurl(97,139,14,4)+knurl(95,178,18,2)+
    '<path fill="url(#edge)" d="M114 47L116 67L105 68Q80 65 71 78Q62 91 67 110Q34 96 34 46Q65 55 83 50L98 45Z"/>'+
    '<path d="M37 47Q38 85 64 105M48 52Q49 77 63 90M55 54Q57 67 65 77" stroke="#aaa" fill="none" stroke-width="2.6"/>'+
    '<path d="M53 55L66 66L69 56L79 62L86 52" stroke="#494949" fill="none" stroke-width="2.8"/>'+
    '<rect x="94" y="40" width="21" height="32" rx="3" fill="url(#haft)" stroke="#bbb" stroke-width="2"/>'+
    '<circle cx="104" cy="55" r="5" fill="url(#boss)"/>'+knurl(96,76,16,3)+
    '<path d="M100 94V131" stroke="#bcbcbc" stroke-width="1.6"/></g>',
  spatharios:'<g>'+
    '<circle cx="131" cy="127" r="43" fill="url(#body)" stroke="#858585" stroke-width="4"/>'+
    '<circle cx="131" cy="127" r="38" fill="none" stroke="#363636" stroke-width="2"/>'+
    '<g fill="#aaa">'+star(131,127,34,10)+'</g>'+studs(131,127,35,2.05,10)+
    '<circle cx="131" cy="127" r="17" fill="url(#boss)" stroke="#c0c0c0" stroke-width="3"/>'+
    '<g transform="rotate(36 101 103)">'+
    '<path d="M91 137Q96 70 119 16Q134 66 108 137Z" fill="url(#body)" stroke="#bbb" stroke-width="2.2"/>'+
    '<path d="M98 137Q108 67 119 24" fill="none" stroke="#ddd" stroke-width="2.8"/>'+
    '<path d="M103 137Q114 67 119 38" fill="none" stroke="#777" stroke-width="1.8"/>'+
    '<rect x="93" y="137" width="13" height="43" rx="4" fill="url(#haft)"/>'+knurl(94,146,11,5)+
    '<path d="M68 131Q78 130 98 134Q113 130 130 132L132 140Q115 136 99 141Q84 137 67 139Z" fill="#b8b8b8"/>'+
    '<circle cx="99" cy="137" r="8" fill="url(#boss)"/>'+
    '<circle cx="100" cy="176" r="9" fill="url(#boss)"/></g></g>',
  melodos:'<ellipse cx="104" cy="157" rx="54" ry="10" fill="#505050"/>'+
    '<circle cx="104" cy="161" r="11" fill="url(#boss)"/>'+
    '<rect x="91" y="29" width="26" height="54" rx="12" fill="url(#haft)"/>'+
    '<rect x="96" y="36" width="16" height="19" rx="8" fill="#111"/>'+knurl(93,59,22,3)+
    '<path d="M49 147C83 117 51 77 104 74C157 77 125 117 159 147L160 155Q104 165 48 155Z" fill="url(#body)" stroke="#818181" stroke-width="2.8"/>'+
    '<path d="M50 149Q104 159 158 149M56 140Q104 148 152 140M70 98Q104 104 138 98M74 90Q104 96 134 90" fill="none" stroke="#bcbcbc" stroke-width="3.6"/>'+
    '<path d="M56 144Q104 152 152 144" fill="none" stroke="#414141" stroke-width="1.6"/>'+
    '<g fill="#ccc">'+star(104,121,17)+star(81,119,8,4)+star(127,119,8,4)+'</g>'+
    '<circle cx="104" cy="121" r="5" fill="url(#boss)"/>',
  alchemist:'<path d="M92 83Q66 65 60 84Q57 99 73 117M116 83Q142 65 148 84Q151 99 135 117" fill="none" stroke="#777" stroke-width="8"/>'+
    '<path d="M96 61L70 40L63 49L90 78M116 62L136 40L144 48L117 78" fill="#707070"/>'+
    '<path d="M87 34H121L118 58Q113 85 128 96Q151 109 148 139Q145 165 122 170H86Q63 165 60 139Q57 109 80 96Q95 85 90 58Z" fill="url(#body)" stroke="#888" stroke-width="2"/>'+
    '<rect x="82" y="36" width="44" height="11" rx="4" fill="url(#haft)" stroke="#bababa" stroke-width="3"/>'+
    '<rect x="90" y="24" width="28" height="11" rx="4" fill="url(#haft)"/>'+knurl(89,66,30,3)+
    '<path d="M84 89Q104 94 124 89M67 111Q104 118 141 111M68 156Q104 163 140 156M77 165Q104 171 131 165" fill="none" stroke="#bcbcbc" stroke-width="4"/>'+
    '<path d="M92 148Q82 137 96 126Q95 135 100 134Q115 123 108 110Q126 124 114 137Q122 135 123 127Q130 148 107 153Q115 141 104 138Q96 140 102 153Z" fill="#ccc"/>'+
    '<path d="M82 118L77 145M126 118L131 145" stroke="#aaa" stroke-width="2.4"/>'
};
function hash(x,y){
  let k=Math.imul(x,0x40e97915)+Math.imul(y,0x36a24929)|0;
  k=Math.imul(k^(k>>>15),0x45d9f3b);
  k=Math.imul(k^(k>>>16),0x45d9f3b);
  return ((k^(k>>>16))>>>0)/2147483648-1;
}
function noise(x,y){
  const i=Math.floor(x), j=Math.floor(y);
  let u=x-i,v=y-j;
  u*=u*(3-2*u); v*=v*(3-2*v);
  return (1-v)*(hash(i,j)*(1-u)+hash(i+1,j)*u)+v*(hash(i,j+1)*(1-u)+hash(i+1,j+1)*u);
}
const inside=t=>Math.max(0,Math.min(1,t));
const smooth=t=>inside(t)**2*(3-2*inside(t));
const gauss=t=>Math.exp(-t*t);
const byte=t=>Math.min(255,Math.max(0,Math.round(t)));
async function mint(sharp,kind){
  const scale={varangian:.93,spatharios:.91,melodos:1,alchemist:.96}[kind];
  const xml='<svg xmlns="http://www.w3.org/2000/svg" width="'+n+'" height="'+n+'" viewBox="0 0 208 208">'+defs+'<rect width="208" height="208" fill="black"/><g transform="translate(104 104) scale('+scale+') translate(-104 -104)">'+dies[kind]+'</g></svg>';
  const die=await sharp(Buffer.from(xml)).removeAlpha().greyscale().blur(.87*aa).raw().toBuffer();
  const h=new Float32Array(n*n), metal=new Float32Array(n*n), tint=new Float32Array(n*n);
  const out=Buffer.alloc(n*n*4), seed=Object.keys(dies).indexOf(kind)*211;
  for(let j=0;j<n;j++) for(let i=0;i<n;i++){
    const k=i+j*n, x=(i+.5)/aa-centre, y=(j+.5)/aa-centre;
    const a=Math.atan2(y,x), d=Math.hypot(x,y);
    const u=x+seed+7.29,v=y+11.75;
    const grain=hash(i+seed,j+12), pits=noise(u/1.15,v/1.15);
    const variation=noise(u/4,v/4), stain=noise(u/19,v/19), scratches=noise(u*.93+v*.69,(v*.93-u*.69)/12);
    const r=d+variation*.38+stain*.32+pits*.21;
    const m=Math.max(0,1-((d-86.4)**2+(Math.sin(a*25+.8)*86.4/25)**2)/8.3);
    const bead=r>81&&r<92?m:0;
    const edgeRise=3.65*gauss((r-96.5)/2.27)+.71*gauss((r-92.5)/.57);
    const rim=smooth((r-91)*.67), cast=smooth((die[k]-6)/33);
    metal[k]=Math.max(rim,smooth(bead*4),cast);
    const hammer=variation*.19+stain*.25+pits*.092+grain*.053+scratches*.049;
    h[k]=.34+hammer+edgeRise+Math.sqrt(bead)*2.87+
         (cast*1.76+die[k]/255*7.25)-4.25*smooth((r-98.05)*.44);
    tint[k]=stain*.38+variation*.42+pits*.41+scratchTint(scratches)+grain*.45;
    out[k*4+3]=byte(smooth((100.35-r)*2.1)*255);
  }
  for(let j=4;j<n-4;j++) for(let i=4;i<n-4;i++){
    const k=i+j*n;
    if (!out[4*k+3])continue;
    const x=(i+.5)/aa-centre,y=(j+.5)/aa-centre,d=Math.hypot(x,y),m=metal[k],g=tint[k];
    const dx=(h[k-1]-h[k+1])*aa*.5,dy=(h[k-n]-h[k+n])*aa*.5;
    const nz=1/Math.sqrt(dx*dx+dy*dy+1),nx=dx*nz,ny=dy*nz;
    const sun=inside(-.55*nx-.7*ny+.56*nz);
    const spec=inside(-.297*nx-.371*ny+.881*nz);
    const bounce=inside(.62*nx+.655*ny+.43*nz);
    let shadow=0, cavity=0;
    for (let s=1;s<=19;s+=s<5?1:3){
      const dx0=Math.floor(aa*s*.67),dy0=Math.floor(aa*s*.74);
      const dh=(i>dx0&&j>dy0?h[k-dx0-n*dy0]:0)-h[k];
      shadow=Math.max(shadow,inside((dh-.52*s)*1.25));
      if (s<=4) {
        const p=aa*s;
        if(i>=p&&i+p<n&&j>=p&&j+p<n)cavity+=inside((h[k+p]+h[k-p]+h[k+n*p]+h[k-n*p]-4*h[k])*.29/s);
      }
    }
    const occ=(1-.52*shadow)*(1-.165*cavity);
    const black=(.83-.19*((x+y)/150)+g*.34+sun*.29)*occ;
    const hot=inside((.08+.84*sun+g*.055+.15*bounce)*occ);
    const shine=(spec**32*141+bounce**33*76)*occ;
    const oldRim=inside((d-80)*.17);
    const base=[66,60,58], gold=[228,198-25*oldRim,152-92*oldRim];
    for(let c=0;c<3;c++) out[k*4+c]=byte(
      (base[c]*black+shine*.12)*(1-m)+(gold[c]*hot+(c===0?16:7)+shine)*m
    );
  }
  return sharp(out,{raw:{width:n,height:n,channels:4}}).resize(edge,edge).sharpen({sigma:.62,m1:.77,m2:1.12}).png().toBuffer();
}
function scratchTint(v){return v<-.64?.57:0;}
module.exports=mint;
