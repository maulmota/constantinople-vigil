import { surface } from './surface.mjs';

// The calotte and the twenty-point star belong to the original masonry.
// Set their borders in relief. The two strips exchange depth at each crossing,
// so the braid is still readable when looking up from the galleries.
export function crown(T, material) {
  const {grid, mesh} = surface(T, material);
  const {sin, cos, sqrt, PI} = Math, tau = 2 * PI;
  const gold = [0xf5ba55,3], bronze = [0xc18139,4], lapis = [0x28608e,0];
  const pearl = [0xffebcd,0], dark = [0x233444,0], garnet = [0x9f3728,20];
  const polar = (a,r,h) => [r*sin(a),h,r*cos(a)];
  const mould = (tone,r,h,w) => grid(tone,120,4,(u,v) =>
    polar(tau*u,r-w*cos(PI*v),h-w*sin(PI*v)),r*3,w);
  function bead(tone,x,z,r,h,depth,segments) {
    grid(tone,segments,4,(u,v) => {
      const a=tau*u, b=.005+v*(PI/2-.005);
      return [x+r*sin(a)*sin(b),h-depth*cos(b),z+r*cos(a)*sin(b)];
    },r*3,r);
  }
  // Lapis boss with a gilt bezel, leaving the rays of the old star exposed.
  bead(lapis,0,0,.798,54.5,.51,40);
  mould(gold,.815,54.43,.124);
  mould(bronze,1.027,54.466,.075);
  grid(dark,160,1,(u,v) => polar(tau*u,2.715+.99*v,54.364-.032*v),8,.5);
  mould(gold,2.744,54.338,.078);
  mould(gold,3.681,54.297,.085);
  mould(bronze,4.023,54.358,.103);
  for (const s of [-1,1]) {
    grid(s<0 ? pearl : gold,320,3,(u,v) => {
      const a=tau*u, r=3.211+s*.197*cos(20*a)-.067*cos(PI*v);
      return polar(a,r,54.225+s*.061*sin(20*a)-.05*sin(PI*v));
    },13,.12);
  }
  for (let i=0; i<40; i++) {
    const a=tau*i/40;
    bead(i%2 ? garnet : pearl,3.211*sin(a),3.211*cos(a),.102,54.29,.113,8);
    // Each of the forty existing ribs ends in one chased leaf. Its field
    // follows the inner sphere rather than cutting a flat chord across it.
    const leaf = (tone, halfWidth, length, offset, relief) => grid(tone,4,6,(u,v) => {
      const r=4.025+length*v;
      const shape=.04+.96*sin(PI*(.32+.68*v));
      const theta=a+tau/80+(u*2-1)*halfWidth*shape/r;
      const h=40+sqrt(225-r*r)-offset-relief*sin(PI*u)*shape;
      return polar(theta,r,h);
    },.28,.8);
    leaf(dark,.244,1.702,.108,.033);
    leaf(i%2 ? gold : bronze,.147,1.422,.161,.095);
  }
  return mesh('Calotte braid, cabochons and rib terminals');
}
