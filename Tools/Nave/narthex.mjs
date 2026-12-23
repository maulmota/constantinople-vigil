// The reverse of the Imperial Doors opens into a low, three-bay entrance hall.
// Coordinate and finish channels match the nave converter.
import { surface } from './surface.mjs';

export function narthex(T, material, door) {
  const reverse = new T.Mesh(door.geometry.clone().rotateY(Math.PI).translate(0, 0, 47.2), material);
  reverse.name = 'Narthex face of the Imperial Doors';
  const {grid, mesh} = surface(T, material);
  const {sin, cos, PI} = Math;
  const gold = [0xd99742, 3], brass = [0xd39540, 4], dark = [0x66402a, 4], ivory = [0xead6b5, 0],
        jade = [0x426c59, 1], wine = [0x75323a, 20], scroll = [0xfde4b9, 5], marble = [0xd8c5ad, 2],
        wick = [0xffc771, 22], gap = [0xffcd75, 24], silk = [0xd6a959, 19];
  function box(f, x, y, z, w, h, d) {
    for (const s of [-1, 1]) {
      grid(f, 1, 1, (u, v) => [x + s * w * (u - .5), y + h * v, z + s * d / 2], w / 2, h / 2);
      grid(f, 1, 1, (u, v) => [x + s * w / 2, y + h * v, z - s * d * (u - .5)], d / 2, h / 2);
      grid(f, 1, 1, (u, v) => [x + w * (u - .5), y + h * (s + 1) / 2, z - s * d * (v - .5)], w / 2, d / 2);
    }
  }
  function lathe(f, x, z, profile, count = 24) {
    grid(f, count, profile.length - 1, (u, v) => {
      const [y, r] = profile[Math.round(v * (profile.length - 1))];
      return [x + r * cos(2 * PI * u), y, z - r * sin(2 * PI * u)];
    }, 2, 1);
  }
  function doorIron() {
    for (const s of [-1,1]) {
      // Rivets sit on the rails of the existing cast doors. The lifting rings
      // stand clear of their escutcheons, down to the hinge pins.
      for (let j=0; j<4; ++j) for (let i=0; i<2; ++i) {
        const x=s*(.87+i*1.54), y=.28+j*2.18;
        for (const k of [-1,1]) for (let m=0; m<6; ++m) {
          const cx=x+k*.665, cy=y+.056+m*.386;
          grid(brass,8,3,(u,v) => [cx+.042*cos(2*PI*u)*cos(PI*v/2),
            cy+.042*sin(2*PI*u)*cos(PI*v/2),24.735+.036*sin(PI*v/2)]);
        }
      }
      grid(brass,32,7,(u,v) => {
        const r=.145+.024*cos(2*PI*v);
        return [s*.48+r*cos(2*PI*u),1.44+r*sin(2*PI*u),25.133+.024*sin(2*PI*v)];
      });
      grid(brass,14,6,(u,v) => {
        const r=.074+.025*cos(2*PI*v);
        return [s*.48+.025*sin(2*PI*v),1.617+r*cos(2*PI*u),25.066+r*sin(2*PI*u)];
      });
      grid(dark,12,4,(u,v) => [s*.48+.095*cos(2*PI*u)*cos(PI*v/2),
        1.617+.095*sin(2*PI*u)*cos(PI*v/2),25.011+.057*sin(PI*v/2)]);
    }
  }
  function hangingRing() {
    // A pierced wheel lets the warm key light pass down to the fighter.
    const x=1.8, z=32.6, y=3.39;
    const profile=[[-.072,.5],[-.046,.616],[.016,.645],[.029,.625],[.014,.552],[-.047,.486],[-.072,.5]];
    lathe(brass,x,z,profile.map(([h,r])=>[h+y,r]),48);
    for (let i=0; i<15; ++i) {
      const a=2*PI*i/15, c=cos(a), b=sin(a);
      const xf=x+.59*c, zf=z+.59*b;
      lathe(dark,xf,zf,[[y,.027],[y+.037,.064],[y+.081,.058],[y+.09,.031]],10);
      lathe(wick,xf,zf,[[y+.09,.023],[y+.129,.029],[y+.182,.015],[y+.221+.04*b,.002]],8);
      if (i%3) continue;
      const run=.565, climb=1.224, length=Math.hypot(run,climb);
      for (let j=0; j<16; ++j) {
        const depth=(j%2)*PI/2;
        grid(dark,10,4,(u,v) => {
          const w=.01*cos(2*PI*v), along=(j+.5)*length/16+(.055+w)*cos(2*PI*u);
          const q=(.031+w)*sin(2*PI*u), t=.01*sin(2*PI*v);
          const lateral=q*cos(depth)-t*sin(depth), out=q*sin(depth)+t*cos(depth);
          const radial=.59+(-run*along+climb*out)/length;
          return [x+c*radial-b*lateral,y+(climb*along+run*out)/length,z+b*radial+c*lateral];
        });
      }
    }
    lathe(brass,x,z,[[4.535,.015],[4.581,.102],[4.645,.094],[4.726,.027],[4.803,.047],[4.876,.016]]);
    lathe(dark,x,z,[[4.81,.015],[11.6,.015]],8);
  }
  function vigilLamps(x, z, scale, bottom) {
    function piece(f, p, count) {
      lathe(f, x, z, p.map(([y, r]) => [bottom + scale * y, scale * r]), count);
    }
    // Three hollow mouldings rise to a hammered oil dish with seven lights.
    piece(dark, [[0,.41],[.12,.41],[.17,.35],[.23,.31],[.28,.22],[.4,.17],[.46,.24],[.52,.24],
      [.57,.13],[1.3,.082],[1.39,.13],[1.5,.16],[1.59,.14],[1.75,.21],[1.82,.18],[1.92,.38],[2,.43],[2.04,.39],[1.99,0]]);
    for (const [h, r] of [[.115,.42],[.453,.26],[.556,.194],[1.36,.148],[1.63,.212],[1.98,.447]]) {
      piece(brass, [[h,r*.9],[h+.017,r],[h+.065,r],[h+.08,r*.87]]);
    }
    for (let i = 0; i < 7; i++) {
      const u = x + .31 * scale * cos(i * 2 * PI / 7), v = z + .31 * scale * sin(i * 2 * PI / 7);
      const jet = (f, p) => lathe(f, u, v, p.map(([h, r]) => [bottom + h * scale, r * scale]), 10);
      jet(brass, [[2,.028],[2.065,.065],[2.1,.075],[2.11,.043]]);
      // Extend each wick into a thin flame. The door draught bends the
      // highest part of the flame and leaves the foot fixed in its socket.
      const phase = i*5.73+x*2.5+z;
      const height = .163+.039*sin(phase*2.47);
      grid(wick,10,6,(a,b) => {
        const r = (.025+.022*sin(PI*b**.58))*(1-.975*b**1.19);
        const lean = b*b*(.024+.01*cos(phase))+.008*b*sin(phase+5*b);
        return [u+scale*(lean+r*cos(2*PI*a)),
          bottom+scale*(2.108+height*b),v+scale*(.013*b*b*sin(phase)-r*sin(2*PI*a))];
      });
    }
  }
  // A single uninterrupted barrel vault crosses three bays. Narrow gold
  // beads, leaf borders and paired marble ribs turn with the vault.
  function arch(f, z, radius, depth, repeat) {
    grid(f, 80, 1, (u, v) => [radius * cos(u * PI), 5.49 + radius * sin(u * PI), z + v * depth], repeat, 1);
  }
  arch(gold, 23.87, 6.29, 13.25, 10);
  for (const z of [24.55, 28.42, 32.29, 36.16]) {
    arch(ivory, z - .29, 6.16, .58, 8);
    arch(scroll, z - .19, 6.11, .38, 28);
    for (const k of [-1, 1]) arch(brass, z + k * .21 - .03, 6.09, .06, 13);
    for (const s of [-1, 1]) {
      const x = s * 5.94;
      lathe(ivory,x,z,[[0,.43],[.12,.43],[.2,.36],[.33,.33],[.39,.38],[.43,.31]],32);
      lathe(jade,x,z,[[.42,.31],[1.9,.295],[4.83,.258]],32);
      lathe(brass,x,z,[[.41,.31],[.49,.34],[.54,.3]],32);
      lathe(brass,x,z,[[4.78,.266],[4.88,.31],[4.93,.265]],32);
      lathe(scroll,x,z,[[4.93,.272],[5.08,.342],[5.28,.43],[5.49,.445]],32);
      box(ivory,x,5.34,z,.87,.18,.89);
    }
  }
  for (const s of [-1, 1]) {
    box(wine, s*6.37, 0, 30.5, .25, 5.52, 13.2);
    for (const z of [26.48,30.35,34.22]) {
      box(dark,s*6.211,.22,z,.09,3.94,3.36);
      box(ivory,s*6.171,.285,z,.08,3.81,3.21);
      box(marble,s*6.138,.385,z,.05,3.61,3.03);
      grid(silk,1,1,(u,v) => [s*6.111,4.31+v*1.07,z+s*(u-.5)*3.46],2,1);
    }
    for (const y of [.123,4.24,5.445]) box(brass,s*6.1,y,30.4,.23,.052,13);
    // Two lender's tables flank the passage. The central ten feet stay clear.
    for (const dx of [-1,1]) for (const dz of [-1,1]) {
      lathe(dark,s*4.77+dx*.52,28.1+dz*.88,[[0,.16],[.16,.16],[.24,.095],[.72,.087],[.83,.136],[.93,.14]],12);
    }
    box(dark,s*4.77,.89,28.1,1.35,.16,2.1);
    box(brass,s*4.77,.932,28.1,1.372,.032,2.122);
    box(wine,s*4.77,1.045,28.1,1.04,.035,2.13);
    vigilLamps(s*4.77,27.38,.307,1.08);
    lathe(brass,s*4.76,28.37,[[1.08,.135],[1.13,.105],[1.21,.28],[1.29,.34],[1.3,.32],[1.17,0]]);
    // The two stands frame the space left clear by the fighter panels.
    if (s<0) vigilLamps(-1.63,26.22,1,0);
    else vigilLamps(1.188,25.79,1,0);
    vigilLamps(s*4.84,32.35,.69,0);
  }
  doorIron();
  hangingRing();
  // A hairline of coloured light is the player's first sight of the chosen night.
  box(gap,0,.012,25.072,6.45,.031,.01);
  box(gap,0,.025,25.071,.018,9.045,.012);
  box(wine,0,0,37.07,12.65,12,.14);
  for (let i = -3; i <= 3; i++) box(marble,i*1.67,.18,36.97,1.56,5.08,.08);
  return [reverse, mesh('Narthex vaults, revetment, lamps and furnishings')];
}
