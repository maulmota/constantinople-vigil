import { surface } from './surface.mjs';

// Small cast pieces under the original wheels. Keep the pitch, width and
// twenty oil cups unchanged. All pieces use the existing static lamp batch.
export function openwork(T, material, lamps) {
  const {grid, mesh} = surface(T, material);
  const {sin,cos,PI} = Math, tau = 2*PI;
  const bronze = [0xbf772c,4], edge = [0xf4b648,4], patina = [0x794121,4];
  const glass = [0xa53227,20];
  for (const {x,y,z} of lamps) {
    const spin = (tone,profile,count) => grid(tone,count,profile.length-1,(u,v) => {
      const [h,r]=profile[Math.round(v*(profile.length-1))];
      return [x+r*cos(tau*u),y+h,z-r*sin(tau*u)];
    },2,.5);
    spin(bronze,[[-.21,.08],[-.174,.146],[-.144,.149],[-.126,.124]],12);
    spin(glass,[[-.372,.006],[-.28,.10],[-.224,.092],[-.203,.071]],8);
    spin(edge,[[-.402,.006],[-.375,.044],[-.342,.026]],8);
    spin(edge,[[1.734,.059],[1.785,.109],[1.802,.097]],12);
    spin(bronze,[[1.945,.106],[1.995,.11],[2.052,.034]],12);
    for (let i=0; i<5; i++) {
      const a=(i+.5)*tau/5;
      const point = (r,h,d) => [x+r*sin(a)+d*cos(a),y+h,z+r*cos(a)-d*sin(a)];
      // Five oval braces join the nave-facing lip of the rim to the hub.
      // Their narrow sides turn through a quarter twist toward the hub.
      grid(bronze,20,4,(u,v) => {
        const turn=tau*v+.25*PI*(1-cos(tau*u));
        const w=.029*cos(turn);
        return point(.574+(.417+w)*cos(tau*u),-.062+.023*sin(turn),
                     (.237+w)*sin(tau*u));
      },1.4,.1);
      // A gilt drop hangs from each of the five original load-bearing spokes.
      const s=i*tau/5, cx=x+1.05*sin(s), cz=z+1.05*cos(s);
      grid(edge,8,3,(u,v) => {
        const r=[.006,.051,.028,.024][Math.round(3*v)];
        return [cx+r*cos(tau*u),y-.29+.118*v,cz-r*sin(tau*u)];
      },.5,.16);
    }
  }
  return mesh('Pierced lamp plates, gilt drops and garnet bosses');
}
