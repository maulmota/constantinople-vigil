/**
 * Run from Builds/Threejs with its own Node installation.
 * node_modules/node/bin/node.exe --import tsx ../Unreal/Tools/Nave/export_nave.mjs
 *
 * This is a conversion tool. Neither TypeScript nor a JS runtime is shipped.
 * The original frame is (x, up, z) metres. UE uses (z, -x, up) cm. That
 * reflection also converts Three's CCW triangles to Unreal's CW convention.
 */
import { mkdirSync, readFileSync, writeFileSync, existsSync } from 'node:fs';
import { createHash } from 'node:crypto';
import { fileURLToPath } from 'node:url';
import * as T from '../../../Threejs/node_modules/three/build/three.webgpu.js';
import { masonry, lamps } from '../../../Threejs/src/render/nave/masonry.ts';
import { LAMPS, LAMP_POOL_RADIUS, COLUMNS, PIERS, RIVERS_Z } from '../../../Threejs/src/shared/arena.ts';
import { narthex } from './narthex.mjs';
import { choice } from './choice.mjs';
import { crown } from './crown.mjs';
import { apse } from './apse.mjs';
import { openwork } from './lamps.mjs';

const source = new T.Group(), material = new T.MeshBasicMaterial();
const cap = masonry(source, material);
lamps(source, material);
source.add(apse(T, material, source), openwork(T, material, LAMPS));
const door = source.children.find(c => c.name === 'Imperial doors');
if (!door || !cap || LAMPS.length !== 12 || LAMP_POOL_RADIUS !== 5 || COLUMNS.length !== 12 || PIERS.length !== 4 ||
    RIVERS_Z.join() !== '15,5,-5,-15') throw new Error('The original plan changed. Audit the gameplay coordinates.');
const groups = [
  source.children.filter(c => c.castShadow),
  source.children.filter(c => !c.castShadow && c !== cap),
  [cap, crown(T, material)],
  narthex(T, material, door),
  [choice(T, material)],
];
const groupNames = ['Arcades and shadow shutters', 'Mosaics and suspended lamps', 'Calotte', 'Narthex', 'Choice'];
const toByte = n => Math.max(0, Math.min(255, Math.round(n * 255)));
const signed = n => Math.max(-127, Math.min(127, Math.round(n * 127)));
const parts = [], header = Buffer.alloc(8);
header.write('NVG2');
header.writeUInt32LE(groups.length, 4);
parts.push(header);
const finishes = new Set(), wick = Array(12).fill(0);
let totalVertices = 0, totalTriangles = 0;
for (const [groupId, meshes] of groups.entries()) {
  const vertexCount = meshes.reduce((a, m) => a + m.geometry.attributes.position.count, 0);
  const indexCount = meshes.reduce((a, m) => a + m.geometry.index.count, 0);
  const section = Buffer.alloc(12 + vertexCount * 32 + indexCount * 4);
  section.writeUInt32LE(groupId, 0);
  section.writeUInt32LE(vertexCount, 4);
  section.writeUInt32LE(indexCount, 8);
  let base = 0, indexOffset = 12 + vertexCount * 32;
  for (const mesh of meshes) {
    const g = mesh.geometry;
    g.computeTangents();
    const { position, uv, normal, tangent, finish } = g.attributes;
    const n = new T.Vector3(), t = new T.Vector3(), alt = new T.Vector3();
    for (let i = 0; i < position.count; i++) {
      const key = finish.getW(i);
      if (key % 1 || key < 0 || key > 28) throw new Error('Unknown surface ' + key);
      finishes.add(key);
      if (key >= 7 && key <= 18) wick[key - 7]++;
      const x = position.getZ(i) * 100, y = -position.getX(i) * 100, z = position.getY(i) * 100;
      const u = uv.getX(i), v = uv.getY(i);
      if (!Number.isFinite(x + y + z + u + v)) throw new Error(mesh.name + ' has a bad vertex');
      n.set(normal.getZ(i), -normal.getX(i), normal.getY(i)).normalize();
      if (!(n.lengthSq() > 0.99)) n.set(0, 0, 1);
      t.set(tangent.getZ(i), -tangent.getX(i), tangent.getY(i));
      t.addScaledVector(n, -n.dot(t)).normalize();
      if (!(t.lengthSq() > 0.99)) t.crossVectors(n, alt.set(0, +(Math.abs(n.z) > .95), +(Math.abs(n.z) <= .95))).normalize();
      const a = 12 + (base + i) * 32;
      section.writeFloatLE(x, a);
      section.writeFloatLE(y, a + 4);
      section.writeFloatLE(z, a + 8);
      section.writeInt8(signed(n.x), a + 12);
      section.writeInt8(signed(n.y), a + 13);
      section.writeInt8(signed(n.z), a + 14);
      section[a + 15] = +(tangent.getW(i) >= 0);
      section.writeInt8(signed(t.x), a + 16);
      section.writeInt8(signed(t.y), a + 17);
      section.writeInt8(signed(t.z), a + 18);
      section[a + 19] = key;
      section.writeFloatLE(u, a + 20);
      section.writeFloatLE(v, a + 24);
      const gain = Math.max(1, finish.getX(i), finish.getY(i), finish.getZ(i));
      if (!(gain <= 2)) throw new Error('Finish out of range on ' + mesh.name);
      section[a + 28] = toByte(finish.getX(i) / gain);
      section[a + 29] = toByte(finish.getY(i) / gain);
      section[a + 30] = toByte(finish.getZ(i) / gain);
      section[a + 31] = toByte(gain - 1);
    }
    for (const idx of g.index.array) {
      if (idx >= position.count) throw new Error('Bad triangle on ' + mesh.name);
      section.writeUInt32LE(base + idx, indexOffset);
      indexOffset += 4;
    }
    base += position.count;
  }
  if (indexOffset !== section.length || indexCount % 3) throw new Error('Section size mismatch');
  parts.push(section);
  console.log(groupNames[groupId], vertexCount, 'vertices,', indexCount / 3, 'triangles');
  totalVertices += vertexCount;
  totalTriangles += indexCount / 3;
}
if (wick.some(count => count !== 20 * 8 * 4)) throw new Error('Expected 20 wicks in each of the 12 rings');
const data = Buffer.concat(parts);
const folder = new URL('../../Content/Nave/Data/', import.meta.url);
mkdirSync(folder, {recursive: true});
const file = new URL('Nave.vng', folder);
const unchanged = existsSync(file) && readFileSync(file).equals(data);
if (!unchanged) writeFileSync(file, data);
console.log(unchanged ? 'Verified' : 'Wrote', fileURLToPath(file), {
  totalVertices, totalTriangles, bytes: data.length, finishes: [...finishes].sort((a, b) => a - b),
  sha256: createHash('sha256').update(data).digest('hex')
});
