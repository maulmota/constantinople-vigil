// Read-only by default. Use the original build's bundled Node 24.
// The native test exercises this same shopping trip and these combat values.
import assert from 'node:assert/strict';
import { readFileSync, writeFileSync } from 'node:fs';
import { registerHooks } from 'node:module';
import { extname } from 'node:path';

const ue = new URL('../../', import.meta.url);
const src = new URL('../Threejs/src/', ue);
const text = (path, root = ue) => readFileSync(new URL(path, root), 'utf8');
const rules = name => JSON.parse(text('Content/Rules/' + name + '.json'));

// Source imports omit .ts and rely on Vite for JSON. Resolve both in memory.
const hooks = registerHooks({
  resolve(spec, ctx, next) {
    if (ctx.parentURL?.startsWith(src.href) && spec.startsWith('.') && !extname(spec)) spec += '.ts';
    return next(spec, ctx);
  },
  load(url, ctx, next) {
    if (url.startsWith(src.href) && url.endsWith('.json')) {
      const data = JSON.parse(readFileSync(new URL(url), 'utf8'));
      return { format: 'module', source: 'export default ' + JSON.stringify(data), shortCircuit: true };
    }
    return next(url, ctx);
  }
});
const original = await import(new URL('profile/index.ts', src));
hooks.deregister();

const items = rules('items');
const ids = new Map(items.map(item => [item.id, item]));
assert.equal(items.length, 48);
assert.equal(ids.size, items.length);
for (const item of original.items) {
  const expected = item.id === 'hands3' ? { ...item, name: 'Gauntlets of Blachernae' } : item;
  assert.deepEqual(ids.get(item.id), expected, item.id);
}
assert.equal(text('Content/Rules/talents.json'), text('profile/talents.json', src));
const originalTrees = rules('talents');
const moreTrees = rules('more_talents');
const trees = { ...originalTrees, ...moreTrees };
assert.equal(Object.keys(originalTrees).length, 3);
assert.equal(Object.keys(moreTrees).length, 4);
const gear = {
  martim:      ['weapon', 'might', 'fervour', 'Ash Spear'],
  toxotes:     ['bow', 'might', 'grace', 'Thracian Horn Bow'],
  kandelaptes: ['staff', 'fervour', 'might', 'Olive Lamp Staff'],
  varangian:   ['axe', 'might', 'vigour', 'Watch Axe'],
  spatharios:  ['sabre', 'might', 'grace', 'Palace Sabre'],
  melodos:     ['mace', 'fervour', 'vigour', 'Bronze Bell Mace'],
  alchemist:   ['siphon', 'fervour', 'might', 'Brass Siphon']
};
const tiers = ['Plain', 'Worked', 'Gilded', 'Imperial'];
const prices = [24, 65, 160, 400];
const paths = new Set();
const wire = text('Source/Vigil/VigilWire.cpp');
const quote = word => 'TEXT("' + word + '")';
for (const [hero, [prefix, first, second, starter]] of Object.entries(gear)) {
  const graph = trees[hero === 'martim' ? 'kontaratos' : hero];
  assert.equal(graph.length, 3);
  const talents = graph.flatMap(path => {
    assert.ok(path.name && path.tiles.length === 5 && path.tiles[4].text);
    return path.tiles.map(tile => {
      assert.ok(tile.label && tile.id && !paths.has(tile.id), tile.id);
      paths.add(tile.id);
      return tile.id;
    });
  });
  // The wire codec reconstructs the entire loadout from a hero, gear mask
  // and three counts. A different tile order would grant the wrong talents.
  const capital = word => word[0].toUpperCase() + word.slice(1);
  const header = [quote(hero), capital(first), capital(second)].join(', ');
  const start = wire.indexOf(header);
  assert.ok(start >= 0, 'wire weapon stats for ' + hero);
  const symbols = [...wire.slice(start + header.length).matchAll(/TEXT\("([^"]+)"\)/g)].slice(0, 15);
  assert.deepEqual(symbols.map(m => m[1]), talents, 'wire paths for ' + hero);
  assert.equal(ids.get(prefix + 0).name, starter);
  for (let grade = 0; grade < 4; ++grade) {
    const item = ids.get(prefix + grade);
    assert.equal(item.hero, hero);
    assert.equal(item.slot, 'weapon');
    const stats = { [first]: [2, 3, 5, 7][grade] };
    if (grade) stats[second] = grade + 1;
    assert.deepEqual(item.stats, stats, item.id);
    assert.equal(item.trait, [undefined, undefined, 'stagger', 'execution'][grade]);
  }
}
assert.equal(paths.size, 105);
for (const item of items) {
  const grade = Number(item.id.at(-1));
  assert.equal(item.grade, tiers[grade]);
  assert.equal(item.price, prices[grade]);
  const values = Object.values(item.stats);
  assert.equal(values[0], Math.max(...values), item.id + ' primary stat');
  for (let rank = 0; rank <= 3; ++rank) {
    if (!original.items.some(old => old.id === item.id)) continue;
    const copy = { id: item.id, uid: 1, rank };
    const stats = { ...item.stats };
    stats[Object.keys(stats)[0]] += rank;
    assert.deepEqual(stats, original.itemStats(copy));
    assert.equal(original.improveCost(copy), 20 * (rank + 1));
    assert.equal(original.sellPrice(copy), Math.floor(item.price / 2) + 8 * rank);
  }
}

const p = original.newProfile(), f = original.current(p);
const profileSource = text('Source/Vigil/VigilProfile.cpp');
const bindings = profileSource.split('constexpr FBinding Bindings[] =')[1].split(';')[0];
const actions = [...bindings.matchAll(/\{TEXT\("(\w+)"\), TEXT\("\w+"\)\}/g)].map(m => m[1]).sort();
const inputSource = text('Source/Vigil/VigilInput.cpp');
// Held movement uses Down. Event actions use the inverse Keys lookup in KeyRole.
const consumed = new Set([...inputSource.matchAll(/(?:\b(?:Down|Match)\(\s*|\*Role\s*==\s*)TEXT\("(\w+)"\)/g)].map(m => m[1]));
const padTable = profileSource.split('constexpr const TCHAR* PadButtons[] =')[1].split(';')[0];
const pad = [...padTable.matchAll(/TEXT\("(Gamepad_\w+)"\)/g)].map(m => m[1]);
assert.equal(new Set(pad).size, 10);
for (const name of pad) assert.ok(inputSource.includes('EKeys::' + name), name + ' missing from controller');
assert.deepEqual(actions, [...Object.keys(p.settings.keys), 'heavy'].sort());
assert.deepEqual([...consumed].sort(), actions);
const settings = [...profileSource.matchAll(/\{TEXT\("(\w+)"\), &FVigilSettings::\w+/g)].map(m => m[1]);
const menu = text('Source/Vigil/VigilMenus.cpp');
const added = ['ambience', 'stickSensitivity', 'deadZone', 'rumble', 'toggleCharge', 'toggleInteract', 'gentleTiming', 'captions', 'autoRelock'];
assert.deepEqual([...settings, 'quality'].sort(), [...Object.keys(p.settings).filter(k => k !== 'keys'), ...added].sort());
for (const name of [...settings, 'quality']) assert.ok(menu.includes(quote(name)), name + ' missing from menu');
const act = (uid, op) => assert.ok(original.gear(p, uid, op), op + ' ' + uid);
const purchase = id => assert.ok(original.buy(p, id), id);
purchase('hands0'); purchase('hands0');
act(3, 'improve'); act(3, 'equip');
assert.equal(p.tesserae, 32);
assert.equal(original.computeStats(f).might, 5);
assert.ok(original.build(f, 2, true));
act(3, 'remove'); act(3, 'store');
assert.ok(!original.build(f, 2, false));
act(3, 'take');
assert.ok(original.build(f, 2, false));
act(3, 'remove'); act(3, 'store');
assert.ok(original.createFighter(p, 'Anna', 'toxotes'));
act(3, 'take'); act(3, 'sell');
assert.equal(p.tesserae, 52);
const loss = { id: 'one', outcome: 'fell', banked: 0, lost: 50, xp: 600, watch: 1, drops: ['head2', 'hands0', 'hands0'], purse: 'hands0' };
assert.ok(original.applyNight(p, loss, 0));
assert.ok(!original.applyNight(p, loss, 0));
assert.equal(f.bag.length, 4);
assert.equal(f.level, 2);
p.active = 0;
assert.ok(original.learn(f, 0, 0) && original.respec(p));
const win = { id: 'two', outcome: 'rang_out', banked: 5000, lost: 0, xp: 2147483647, watch: 3, drops: ['bow1', 'head0'] };
assert.ok(original.applyNight(p, win));
assert.equal(original.points(f), 10);
purchase('Peacock');
for (let i = 0; i < 10; ++i) assert.ok(original.learn(f, Math.floor(i / 5), i % 5));
assert.ok(original.build(f, 0, true) && original.respec(p) && original.build(f, 0, false));
assert.equal(p.tesserae, 4957);
const parts = ['weapon3', 'head2', 'body1', 'hands3', 'feet2', 'charm3'];
for (const id of parts) {
  purchase(id);
  act(p.nextId - 1, 'equip');
}
const reference = original.computeStats(f);
const nativeTest = text('Source/Vigil/VigilProfile.Tests.inl');
const thresholds = nativeTest.match(/XPTable\[\] = \{([^}]+)\}/)[1].split(',').map(Number);
assert.deepEqual(thresholds, Array.from({ length: 19 }, (_, i) => original.xpNeeded({ level: i + 1 })));
const mask = parts.reduce((bits, id, i) => bits | (Number(id.at(-1)) << (2 * i)), 0);
assert.equal(Number(nativeTest.match(/Build\.Gear == (\d+)/)[1]), mask);
assert.equal(Number(nativeTest.match(/Build\.Tier == (\d+)/)[1]), 1 + (mask & 3));
const expected = [...nativeTest.matchAll(/Near\(Build\.(\w+), ([.\d]+)f\)/g)];
assert.equal(expected.length, 11);
for (const [, name, value] of expected) {
  const key = name[0].toLowerCase() + name.slice(1);
  assert.ok(Math.abs(reference[key] - Number(value)) < 1e-6, key + ' disagrees with the original');
}

// Produce a real v1 save through the original serializer, without opening the
// browser, using localStorage or changing any original file.
f.look.dye = 'Peacock';
f.look.hair = 'Silver braid';
act(4, 'store');
assert.ok(original.build(f, 1, true));
assert.ok(original.createFighter(p, 'Thekla', 'kandelaptes'));
p.active = 0;
p.settings.motionBlur = 0.17;
p.settings.reducedMotion = true;
p.settings.colourBlind = true;
p.settings.uiScale = 1.15;
p.settings.keys.dodge = 'Digit2';
p.revision = 27;
const storage = new Map();
assert.ok(original.saveProfile(p, { setItem: (k, v) => storage.set(k, v) }));
const exported = storage.get(original.storageKey);
assert.equal(exported, storage.get(original.storageKey + '.backup'));
const fixture = new URL('browser-v1.json', import.meta.url);
if (process.argv.includes('--write-fixture')) writeFileSync(fixture, JSON.stringify(JSON.parse(exported), null, 2) + '\n');
const stored = readFileSync(fixture, 'utf8');
assert.deepEqual(original.loadProfile({ getItem: () => stored }), p);
assert.deepEqual(JSON.parse(stored), JSON.parse(exported));
console.log('PASS  32 legacy items, one display rename, 16 new weapons, 128 legacy rank/price cases');
console.log('PASS  45 original and 60 added tiles in wire order for seven classes and all 19 XP thresholds');
console.log('PASS  ' + actions.length + ' controller actions and ' + settings.length + ' menu controls plus graphics quality');
console.log('PASS  Original browser scenario agrees with the native test expectations for all 11 multipliers, gear ' + mask + ' and tier ' + (1 + (mask & 3)));
console.log('PASS  Browser v1 import fixture round-trips in the original serializer with ' + p.roster.length + ' fighters, ' + p.stash.length + ' stash item, ' + p.receipts.length + ' receipts and ' + p.tesserae + ' tesserae');
