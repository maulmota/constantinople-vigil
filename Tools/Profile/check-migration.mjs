// Derive the boundary case from the original serializer fixture. No browser,
// game, dependencies, or SaveGames directory required. Read-only by default.
import assert from 'node:assert/strict';
import { readFileSync, writeFileSync } from 'node:fs';

const file = name => new URL(name, import.meta.url);
const read = name => JSON.parse(readFileSync(file(name), 'utf8'));
const profile = read('browser-v1.json');
const extras = ['Lydia', 'Basil', 'Dora', 'Leontios', 'Petros'];
for (const name of extras) {
  const fighter = structuredClone(profile.roster[1 + profile.roster.length % 2]);
  fighter.name = name;
  fighter.bag[0].uid = fighter.equipped.weapon = profile.nextId++;
  fighter.bag[1].uid = fighter.equipped.body = profile.nextId++;
  profile.roster.push(fighter);
}
profile.active = 7;
profile.roster[1].xp = 347;
profile.roster[7].xp = 199;
profile.receipts = ['78577d1019376476ac7cdef1467c3322_33', '78577d1019376476ac7cdef1467c3322_34'];
profile.last.id = profile.receipts.at(-1);
Object.assign(profile.settings, { sensitivity: .05, music: .39, quality: 'medium', toggleGuard: true });
Object.assign(profile.settings.keys, {
  forward: 'IntlRo', left: 'KeyW', back: 'KeyA', right: 'KeyS',
  attack: 'KeyZ', lock: 'KeyZ', sprint: 'ShiftRight', dodge: 'KeyQ', q: 'Space', e: 'KeyX', r: 'Digit2'
});

const fixture = 'browser-v1-full.json';
if (process.argv.includes('--write-fixture')) writeFileSync(file(fixture), JSON.stringify(profile, null, 2) + '\n');
assert.deepEqual(read(fixture), profile, 'regenerate the derived fixture with --write-fixture');
const items = new Map(read('../../Content/Rules/items.json').map(item => [item.id, item]));
const pieces = [...profile.stash, ...profile.roster.flatMap(f => f.bag)];
assert.equal(new Set(pieces.map(g => g.uid)).size, pieces.length);
assert.ok(pieces.every(g => items.has(g.id) && g.uid > 0 && g.uid < profile.nextId));
assert.equal(profile.roster.length, 8);
for (const f of profile.roster) {
  assert.equal(items.get(f.bag[0].id).hero, f.hero);
  assert.equal(f.bag[1].id, 'body0');
  for (const [slot, uid] of Object.entries(f.equipped)) {
    const gear = f.bag.find(g => g.uid === uid);
    assert.equal(items.get(gear.id).slot, slot);
  }
}
assert.ok(profile.receipts.every(id => /^[0-9a-f]{32}_[0-9]+$/.test(id)));
assert.equal(new Set(profile.receipts.map(id => id.split('_')[0])).size, 1);
assert.equal(new Set(profile.receipts).size, 2);
console.log('PASS  Full browser fixture has 8 fighters, ' + pieces.length + ' unique gear IDs and 2 distinct receipts for one night');

// Compare a supplied first-revision QA import without locating player saves.
// The node script reads only JSON piped to stdin when --native is present.
if (process.argv.includes('--native')) {
  const actual = JSON.parse(readFileSync(0, 'utf8').trim());
  const expected = structuredClone(profile);
  expected.revision = 1;
  expected.last.previousLevel = 1;
  expected.settings.sensitivity = .1;
  expected.settings.ambience = .7;
  Object.assign(expected.settings, {
    stickSensitivity: expected.settings.sensitivity, deadZone: .16, rumble: 1, toggleCharge: false, toggleInteract: false,
    gentleTiming: false, captions: false, autoRelock: false
  });
  const buttons = ['LeftShoulder', 'RightShoulder', 'LeftTrigger', 'RightTrigger', 'FaceButton_Left',
    'FaceButton_Right', 'FaceButton_Top', 'DPad_Up', 'LeftThumbstick', 'RightThumbstick'];
  expected.settings.padKeys = Object.fromEntries(buttons.map(button => ['Gamepad_' + button, 'Gamepad_' + button]));
  expected.settings.keys = {
    heavy: 'T',
    forward: 'W', left: 'A', back: 'S', right: 'D', sprint: 'RightShift', attack: 'LeftMouseButton',
    guard: 'RightMouseButton', dodge: 'Q', lock: 'Tab', q: 'SpaceBar', e: 'X', r: 'Two', flask: 'F', interact: 'G'
  };
  for (const [key, value] of Object.entries(expected.settings)) {
    if (typeof value !== 'number') continue;
    const received = actual.settings[key];
    assert.ok(typeof received === 'number' && Math.abs(received - value) <= 1e-6, key);
    actual.settings[key] = value;
  }
  for (const settings of [actual.settings, expected.settings]) {
    for (const bindings of [settings.keys, settings.padKeys]) {
      for (const key of Object.keys(bindings)) bindings[key] = bindings[key].toLowerCase();
    }
  }
  assert.deepEqual(actual, expected);
  console.log('PASS  Native import preserved the full progression, both receipts and all unaffected settings');
}
