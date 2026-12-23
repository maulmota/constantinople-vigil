import { surface } from './surface.mjs';

// At the east end the smaller vault begins behind the larger hemisphere.
// Open the parent shell up to the arch and carry the impost around the
// seven facets of the apse instead of stretching it straight across the view.
export function apse(T, material, source) {
  const {sin, cos, acos, min, abs, PI} = Math;
  const east = source.children.find(m => m.name==='Semi-domes and conches' &&
      m.geometry.attributes.position.getZ(0)<0);
  if (!east) throw new Error('Missing east semi-dome');
  const g=east.geometry, {position:p, uv}=g.attributes;
  const near=(a,b) => abs(a-b)<.002;
  const N=48, M=18, radius=15, spring=21, depth=13.28;
  // Re-parameterise the original meridians. Each one starts at the arched
  // opening (or its old spring point) and keeps both its UV scale and pole.
  for (let i=0; i<=N; i++) {
    const longitude=PI*i/N, c=cos(longitude), s=sin(longitude);
    const cut=acos(min(1,depth/(radius*s)));
    for (let j=0; j<=M; j++) {
      const index=j*(N+1)+i, t=PI*.5*j/M;
      if (!near(p.getX(index),radius*c*cos(t)) || !near(p.getY(index),spring+radius*sin(t)) ||
          !near(p.getZ(index),-15-radius*s*cos(t))) throw new Error('East shell topology changed');
      if (!cut) continue;
      const angle=cut+(PI/2-cut)*j/M;
      p.setXYZ(index,radius*c*cos(angle),spring+radius*sin(angle),-15-radius*s*cos(angle));
      uv.setY(index,angle*18/PI);
    }
  }

  // Remove only the two triangles of the original straight impost. Locate
  // it by dimension so changes to the other arches do not move the cut.
  const strip=[];
  for (let i=0; i<p.count; i++) {
    if (near(abs(p.getX(i)),6.8) && near(p.getZ(i),-28.01) &&
        (near(p.getY(i),19.97) || near(p.getY(i),20.97))) strip.push(i);
  }
  if (strip.length!==4 || strip[3]-strip[0]!==3) throw new Error('East impost changed');
  const indices=[];
  for (const index of g.index.array) {
    if (index<strip[0]) indices.push(index);
    else if (index>strip[3]) indices.push(index-4);
  }
  if (indices.length!==g.index.count-6) throw new Error('Unexpected shared impost vertices');
  for (const [name,attribute] of Object.entries(g.attributes)) {
    const {itemSize,array}=attribute, out=new Float32Array(array.length-4*itemSize);
    out.set(array.subarray(0,strip[0]*itemSize));
    out.set(array.subarray((strip[3]+1)*itemSize),strip[0]*itemSize);
    g.setAttribute(name,new T.Float32BufferAttribute(out,itemSize));
  }
  g.setIndex(indices);
  g.computeVertexNormals();

  const {grid, mesh}=surface(T, material);
  const gold=[0xd6993d,4], recess=[0x392620,4], lace=[0xf7dfb3,5], marble=[0xe6cfad,0];
  const band = (tone,h0,h1,r0,r1,repeat=8) => grid(tone,84,1,(u,v) => {
    const a=PI*(u-.5), r=r0+(r1-r0)*v;
    return [r*sin(a),h0+(h1-h0)*v,-28-r*cos(a)];
  },repeat,1);
  band(marble,19.65,19.86,6.88,6.56);
  band(gold,19.86,19.96,6.56,6.56);
  band(recess,19.96,20.04,6.56,6.65);
  band(lace,20.04,20.57,6.65,6.65,28);
  band(gold,20.57,20.67,6.65,6.54);
  band(marble,20.67,20.74,6.54,6.54);
  band(recess,20.74,20.96,6.54,6.91);
  // Line the short return between the plane of the arch and the shell.
  grid(recess,80,1,(u,v) => {
    const r=6.74-v*.05;
    return [r*cos(PI*u),20.9+r*sin(PI*u),-28-v*.52];
  },12,.3);
  const impost=mesh('Apse impost, carved vine frieze and arch lining');
  const sanctuary=source.children.find(m=>m.name==='Sanctuary');
  checkFlower(T,[east,sanctuary,impost]);
  return impost;
}

// Check the centre and sixteen petals as seen from the main menu, the
// playing floor and beside the columns. Both sides of each vault are drawn.
function checkFlower(T, parts) {
  const material=new T.MeshBasicMaterial({side:T.DoubleSide});
  const stone=parts.map(m=>new T.Mesh(m.geometry,material));
  const ray=new T.Raycaster();
  for (const xyz of [[0,1.42,19.1],[3.5,1.55,8],[0,1.55,0],[-8,1.4,-3],[7,1.63,-8],[0,1.6,-14]]) {
    const eye=new T.Vector3(...xyz);
    for (let k=0; k<=16; ++k) {
      const a=Math.PI*k/8, r=k ? 1.25 : 0;
      const x=r*Math.cos(a), y=3.15+r*Math.sin(a);
      const z=-28-Math.sqrt(6.8**2-x*x-y*y)+.31;
      const target=new T.Vector3(x,y+20.85,z);
      ray.set(eye,target.sub(eye).normalize());
      const [hit]=ray.intersectObjects(stone,false);
      if (!hit || hit.point.z>=-32.2) throw new Error('Obstructed apse medallion from '+xyz);
    }
  }
  material.dispose();
}
