// The rite is staged during the between-Watch cut. These are actual meshes:
// a lashed oak semantron with its beater, and a lamp of pierced bronze and ruby.
// We use the front of the west doors, with the two options in UI reading order.
import { surface } from './surface.mjs';

export function choice(T, material) {
  const {PI, sin, cos, pow} = Math;
  const tau = 2*PI;
  const wood = [0x995c2f,25], board = [0xc98948,25], brass = [0xf1b448,4],
    bronze = [0x9f6427,4], iron = [0x645648,4], hemp = [0xc39156,27],
    ruby = [0xdc311b,26], pale = [0xe2d2b5,2], vine = [0x4d8268,1], jet = [0xffc984,28];
  const {grid: patch, positions: p, mesh} = surface(T, material);
  const vec = a => new T.Vector3(...a);
  function axis(a,b) {
    const origin=vec(a), tangent=vec(b).sub(origin);
    const guide = Math.abs(tangent.z) < .93*tangent.length() ? vec([0,0,1]) : vec([0,1,0]);
    const across = guide.cross(tangent).normalize();
    const up = tangent.clone().cross(across).normalize();
    return {len:tangent.length(),pt:(v,r,s)=>[
      origin.x+tangent.x*v+across.x*r+up.x*s,
      origin.y+tangent.y*v+across.y*r+up.y*s,
      origin.z+tangent.z*v+across.z*r+up.z*s
    ]};
  }
  function beam(tone,a,b,width,depth) {
    const rod=axis(a,b), w=width/2, d=depth/2;
    const e=Math.min(w,d)*.18;
    const ring=[[-w+e,-d],[w-e,-d],[w,-d+e],[w,d-e],[w-e,d],[-w+e,d],[-w,d-e],[-w,-d+e]];
    ring.forEach(([x,y],i)=>{
      const [x1,y1]=ring[(i+1)%8];
      patch(tone,1,1,(u,v)=>rod.pt(v,x+u*(x1-x),y+u*(y1-y)),Math.hypot(x1-x,y1-y)*1.7,rod.len);
      for (const h of [0,1]) patch(tone,1,1,(u,v)=>rod.pt(h,(x+u*(x1-x))*v,(y+u*(y1-y))*v));
    });
  }
  function rod(tone,a,b,r,sides=10) {
    const frame=axis(a,b);
    patch(tone,sides,1,(u,v)=>frame.pt(v,r*cos(u*tau),r*sin(u*tau)),1,frame.len);
    for (const h of [0,1]) patch(tone,sides,1,(u,v)=>frame.pt(h,r*v*cos(u*tau),r*v*sin(u*tau)));
  }
  function torus(tone,centre,r,thick,horizontal=true,n=32,k=7) {
    patch(tone,n,k,(u,v)=>{
      const rr=r+thick*cos(v*tau), z=thick*sin(v*tau);
      return [centre[0]+rr*cos(u*tau),centre[1]+(horizontal?z:rr*sin(u*tau)),centre[2]+(horizontal?rr*sin(u*tau):z)];
    },3,1);
  }
  function sphere(tone,x,y,z,r,h,d) {
    patch(tone,12,7,(u,v)=>[x+r*cos(u*tau)*sin(PI*v),y+h*cos(PI*v),z+d*sin(u*tau)*sin(PI*v)]);
  }

  // A floor beam and double diagonal on each end keep the striking face clear.
  for (const sign of [-1,1]) {
    const x=sign*1.455;
    beam(wood,[x,.128,-.65],[x,.128,.65],.222,.256);
    beam(wood,[x,.14,0],[x,2.89,0],.194,.196);
    for (const d of [-1,1]) {
      beam(wood,[x,.194,.54*d],[x,.884,0],.115,.111);
      beam(iron,[x,.1355,d*.522],[x,.1355,d*.592],.236,.271);
    }
    beam(wood,[x,2.1,.053],[x*.63,2.71,.053],.103,.125);
    beam(iron,[x,2.849,0],[x,2.93,0],.214,.218);
    beam(bronze,[x,.916,0],[x,.96,0],.208,.218);
    for (const height of [.56,.668,2.247,2.727]) rod(iron,[x,height,-.126],[x,height,.126],.036);
  }
  beam(wood,[-1.7,2.725,0],[1.7,2.725,0],.17,.208);
  beam(board,[-1.225,1.574,0],[1.225,1.574,0],.504,.17);
  for (const sign of [-1,1]) {
    const x=sign*.831;
    for (const side of [-1,1]) {
      const dz=side*.128;
      rod(hemp,[x,2.79,dz],[x,1.69,dz*.78],.027,8);
      rod(hemp,[x,1.69,dz*.78],[x,1.69,0],.027,8);
    }
    for (let i=0;i<4;i++) torus(hemp,[x,1.89+i*.031,0],.134-i*.004,.022,true,19,6);
    for (let i=0;i<3;i++) {
      const a=x+.028*(i-1);
      rod(hemp,[a,2.828,-.134],[a,2.828,.134],.017);
      for (const d of [-1,1]) rod(hemp,[a,2.66,d*.134],[a,2.828,d*.134],.017);
    }
    torus(iron,[x,1.69,-.087],.042,.01,false,14,5);
    rod(bronze,[1.18*sign,1.574,-.091],[1.18*sign,1.574,.092],.034);
    torus(bronze,[1.18*sign,1.574,-.092],.051,.011,false,16,5);
  }
  torus(iron,[1.17,1.27,.006],.075,.014,false,16);
  rod(hemp,[1.17,1.24,.008],[1.08,1.002,-.088],.012);
  rod(board,[1.08,1.018,-.088],[.957,.568,-.092],.034);
  rod(wood,[.819,.604,-.092],[1.1,.532,-.092],.084,14);
  for (const off of [0,.234]) rod(bronze,[.825+off,.604-off*.26,-.092],[.844+off,.599-off*.26,-.092],.086);
  // Turn the instrument slightly inward so its depth and lashings read.
  for (let i=0;i<p.length;i+=3) {
    const x=p[i],z=p[i+2];
    p[i]=5+x*cos(.245)+z*sin(.245);
    p[i+2]=17+z*cos(.245)-x*sin(.245);
  }

  const L=-5,Z=17;
  function spin(tone,profile,sides=72,flutes=0) {
    patch(tone,sides,profile.length-1,(u,v)=>{
      const [y,r]=profile[Math.round(v*(profile.length-1))];
      const rad=r*(1+flutes*sin(24*tau*u)*sin(v*PI));
      return [L+rad*cos(u*tau),y,Z-rad*sin(u*tau)];
    },4,1);
  }
  spin(pale,[[0,.918],[.105,.918],[.14,.881],[.23,.881],[.26,.913],[.33,.913],[.385,.862],[.385,0]],8);
  spin(vine,[[.14,.883],[.224,.883]],8);
  spin(bronze,[[.38,.706],[.458,.706],[.53,.56],[.58,.54],[.703,.367],[.822,.301],[.94,.322],
    [1.01,.477],[1.108,.505],[1.236,.692],[1.41,.907],[1.525,.931]],144,.044);
  for (const [y,r,t] of [[.43,.71,.027],[.556,.558,.034],[.86,.321,.041],[1.032,.497,.032],
        [1.417,.901,.038],[1.493,.935,.029],[1.928,1.018,.038],[2.005,1.077,.047]]) {
    torus(brass,[L,y,Z],r,t,true,64,7);
  }
  spin(ruby,[[1.467,.911],[1.64,.965],[1.82,.99],[1.957,1.001]],96);
  spin(bronze,[[1.929,1.034],[1.968,1.013],[2.021,1.077],[2.081,1.055],[2.103,.976],[1.987,.941],[1.85,.865],[1.78,0]]);
  // Looped wire surrounds each cabochon. Each cuff lies tangent to the bowl,
  // with the wire curving outwards to match the change in diameter.
  for (let i=0;i<14;i++) {
    const a=i*tau/14;
    const map=(side,up,depth)=>{
      const rad=1.008+up*.174+depth;
      return [L+rad*cos(a+side),1.716+up,Z-rad*sin(a+side)];
    };
    patch(brass,32,6,(u,v)=>{
      const k=.204+.019*cos(v*tau);
      return map(k*cos(u*tau),k*sin(u*tau),.019*sin(v*tau));
    });
    for (const s of [-1,1]) patch(bronze,16,5,(u,v)=>{
      const r=.1+.012*cos(v*tau);
      return map(s*.098+r*cos(u*tau),r*sin(u*tau),.022+.012*sin(v*tau));
    });
    const [x,y,z]=map(0,0,.04);
    sphere(brass,x,y,z,.032,.05,.032);
    const [cx,cy,cz]=map(.216,0,.02);
    sphere(brass,cx,cy,cz,.029,.034,.029);
  }
  spin(jet,[[1.875,0],[1.96,.737],[2.04,.789],[2.088,.49],[2.124,.004]],64);
  for (let i=0;i<9;i++) {
    const a=i*tau/9, radius=.29+.163*sin(a*2);
    patch(jet,14,12,(u,v)=>{
      const w=.012+(.135+.055*cos(a*3))*pow(1-v,.63)*(1+.25*sin(2*tau*v+a));
      const ox=radius*cos(a)*(1-.47*v)+.14*v*sin(a+4*v);
      const oz=radius*sin(a)*(1-.47*v)+.087*v*cos(9*v+a);
      return [L+ox+w*cos(u*tau),2.054+v*(.61+.285*cos(a*3)),Z+oz+w*sin(u*tau)];
    });
  }
  return mesh('Semantron and great lamp');
}
