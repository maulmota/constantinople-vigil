'use strict';

const test = require('node:test');
const assert = require('node:assert/strict');
const { once, EventEmitter } = require('node:events');
const { setTimeout: delay } = require('node:timers/promises');
const { createRooms, WebSocket } = require('./server.cjs');

// All traffic is synthetic and confined to an OS-assigned IPv4 loopback port.
// Keep the wire constants independent of the server to catch accidental drift.
const hostHello = Buffer.from([0x80, 1]);
const beat = Buffer.from([0x88]);
const joinHello = host => Buffer.concat([Buffer.from([0x81, 1]), host.ready.subarray(2, 7)]);
function resumeHello(peer) {
  const data = Buffer.from(peer.ready.subarray(0, 32));
  data[0] = 0x82;
  return data;
}

async function fixture(t, { realTime = false, maxRooms = 4 } = {}) {
  let clock = 0;
  const service = createRooms({ maxRooms, now: realTime ? undefined : () => clock });
  service.server.listen(0, '127.0.0.1');
  await once(service.server, 'listening');
  t.after(() => service.stop());
  const url = 'ws://127.0.0.1:' + service.server.address().port + '/';

  async function open(suffix = '') {
    const ws = new WebSocket(url+suffix, { handshakeTimeout: 2000 });
    const events = new EventEmitter(), queue = [];
    const push = msg => { queue.push(msg); events.emit('push'); };
    ws.on('message', (data, binary) => push({ data, binary }));
    ws.on('close', code => push({ code }));
    await once(ws, 'open');
    const next = async () => {
      if (!queue.length) await once(events, 'push', { signal: AbortSignal.timeout(3000) });
      return queue.shift();
    };
    async function read() {
      const msg = await next();
      assert.ok(msg.binary, 'expected a binary message, close code ' + msg.code);
      return msg.data;
    }
    async function expect(bytes) {
      const got = await read();
      assert.ok(got.equals(Buffer.from(bytes)), 'unexpected room packet, opcode ' + got[0]);
    }
    async function closed(code) { assert.equal((await next()).code, code); }
    async function heartbeat() { ws.send(beat); await expect(beat); }
    return { ws, read, expect, closed, heartbeat };
  }

  async function hello(data, id) {
    const peer = await open();
    peer.ws.send(data);
    const ack = peer.ready = await peer.read();
    assert.equal(ack.length, 39);
    assert.equal(ack[0], 0x83);
    assert.equal(ack[1], 1);
    assert.ok(/^[A-Z]{5}$/.test(ack.toString('latin1', 2, 7)));
    assert.equal(ack[7], id);
    if (data !== hostHello) assert.ok(data.subarray(2, 7).equals(ack.subarray(2, 7)));
    if (data[0] === 0x82) assert.ok(data.subarray(8).equals(ack.subarray(8, 32)));
    return peer;
  }

  async function join(host, id) {
    const peer = await hello(joinHello(host), id);
    const notice = await host.read();
    assert.equal(notice.length, 4);
    assert.equal(notice[0], 0x84);
    assert.equal(notice[1], id);
    peer.serial = notice.readUInt16BE(2);
    assert.ok(peer.serial);
    assert.equal(peer.ready[32], 1);
    assert.ok(peer.ready.subarray(33).every(n => n === 0));
    return peer;
  }

  async function rejected(data, code) {
    const p = await open();
    p.ws.send(data);
    await p.closed(code);
  }
  const elapse = ms => { clock += ms; };
  const step = ms => { elapse(ms); service.sweep(); };
  async function beforeExpiry(...peers) {
    for (const ms of [10_000, 10_000, 9_999]) {
      step(ms);
      await Promise.all(peers.map(peer => peer.heartbeat()));
    }
  }
  return { open, hello, join, rejected, step, elapse, beforeExpiry, host: () => hello(hostHello, 0) };
}

test('Unreal double slash handles root handshake, other paths are refused', async t => {
  const f = await fixture(t);
  const peer = await f.open('/');
  peer.ws.send(hostHello);
  const reply = await peer.read();
  assert.equal(reply[0], 0x83);
  assert.equal(reply[7], 0);
  await peer.heartbeat();
  await assert.rejects(f.open('rooms'));
  await assert.rejects(f.open('/rooms'));
  await assert.rejects(f.open('?room=local'));
  await assert.rejects(f.open('//'));
});

test('four seats, cross-room isolation, all six kinds, fragmented input and maximum frame', async t => {
  const f = await fixture(t);
  const host = await f.host(), other = await f.host();
  const a = await f.join(host, 1), b = await f.join(host, 2), c = await f.join(host, 3);
  const stranger = await f.join(other, 1);
  assert.ok(!host.ready.subarray(2, 7).equals(other.ready.subarray(2, 7)));
  await f.rejected(joinHello(host), 4002);
  const input = Buffer.alloc(257, 17);
  input.set([0, 2]);
  a.ws.send(input.subarray(0, 20), { fin: false });
  a.ws.send(input.subarray(20), { fin: true });
  input[0] = 1;
  await host.expect(input);
  b.ws.send(Buffer.from([0, 1, 42]));
  await host.expect([2, 1, 42]);
  c.ws.send(Buffer.from([0, 3, 4]));
  await host.expect([3, 3, 4]);
  host.ws.send(Buffer.from([1, 5, 7]));
  host.ws.send(Buffer.from([3, 6, 8]));
  await a.expect([0, 5, 7]);
  await c.expect([0, 6, 8]);
  const frame = Buffer.alloc(1 + 52 * 1024, 53);
  frame.set([255, 4]);
  host.ws.send(frame);
  frame[0] = 0;
  for (const guest of [a, b, c]) await guest.expect(frame);
  for (const peer of [host, other, stranger]) await peer.heartbeat();
});

test('active and wrong-token resumes fail, guest seat survives disruption and leaves explicitly', async t => {
  const f = await fixture(t);
  const h = await f.host(), g = await f.join(h, 1);
  const request = resumeHello(g), bad = Buffer.from(request);
  bad[31] ^= 1;
  await f.rejected(request, 4008);
  await f.rejected(bad, 4009);
  g.ws.close(4101);
  await h.expect([0x85, 1]);
  await f.rejected(bad, 4009);
  const second = await f.join(h, 2);
  const wrongSeat = Buffer.from(request);
  wrongSeat[7] = 2;
  await f.rejected(wrongSeat, 4009);
  h.ws.send(Buffer.from([1, 4, 99])); // No replay across a disconnect.
  const back = await f.hello(request, 1);
  await h.expect([0x86, 1]);
  await back.heartbeat();
  back.ws.send(Buffer.from([0, 2, 5]));
  await h.expect([1, 2, 5]);
  back.ws.close(4100);
  await h.expect([0x87, 1]);
  const replacement = await f.join(h, 1);
  assert.notEqual(replacement.serial, g.serial);
  assert.ok(!resumeHello(replacement).equals(request));
  await f.rejected(request, 4009);
  h.ws.close(4100);
  await replacement.closed(4004);
  await second.closed(4004);
  await f.rejected(joinHello(h), 4001);
});

test('guest resumes at 29,999 ms, expires at 30,000 ms and cannot reclaim a replacement', async t => {
  const f = await fixture(t);
  const h = await f.host(), g = await f.join(h, 1);
  const request = resumeHello(g);
  g.ws.terminate();
  await h.expect([0x85, 1]);
  await f.beforeExpiry(h);
  const back = await f.hello(request, 1);
  await h.expect([0x86, 1]);
  back.ws.terminate();
  await h.expect([0x85, 1]);
  await f.beforeExpiry(h);
  f.elapse(1); // Rejoin must check the deadline even between service sweeps.
  await f.rejected(request, 4009);
  await h.expect([0x87, 1]);
  const replacement = await f.join(h, 1);
  assert.notEqual(replacement.serial, g.serial);
  await f.rejected(request, 4009);
  await replacement.heartbeat();
});

test('host outage, returning roster, suspended guest, host expiry and room capacity', async t => {
  const f = await fixture(t, { maxRooms: 1 });
  const h = await f.host(), a = await f.join(h, 1), b = await f.join(h, 2);
  await f.rejected(hostHello, 4007);
  b.ws.terminate();
  await h.expect([0x85, 2]);
  h.ws.terminate();
  await a.expect([0x85, 0]);
  await f.beforeExpiry(a);
  await f.rejected(joinHello(h), 4003);
  await f.rejected(hostHello, 4007);
  const back = await f.hello(resumeHello(h), 0);
  assert.equal(back.ready[32], 3);
  assert.equal(back.ready.readUInt16BE(33), a.serial);
  assert.equal(back.ready.readUInt16BE(35), b.serial);
  await a.expect([0x86, 0]);
  back.ws.terminate();
  await a.expect([0x85, 0]);
  const b2 = await f.hello(resumeHello(b), 2);
  assert.equal(b2.ready[32], 0);
  await f.beforeExpiry(a, b2);
  await f.rejected(hostHello, 4007);
  f.elapse(1);
  const next = await f.host();
  await a.closed(4004);
  await b2.closed(4004);
  await f.rejected(resumeHello(h), 4001);
  await next.heartbeat();
});

test('a guest returning during host loss gets no stale play, and an expired guest drops from the roster', async t => {
  const f = await fixture(t);
  const h = await f.host(), a = await f.join(h, 1), b = await f.join(h, 2), c = await f.join(h, 3);
  a.ws.terminate();
  await h.expect([0x85, 1]);
  f.step(5000);
  b.ws.terminate();
  await h.expect([0x85, 2]);
  h.ws.terminate();
  await c.expect([0x85, 0]);
  const back = await f.hello(resumeHello(b), 2);
  assert.equal(back.ready[32], 0);
  back.ws.send(Buffer.from([0, 2, 7]));
  await c.heartbeat();
  await f.beforeExpiry(back, c);
  await f.rejected(resumeHello(a), 4009);
  const host = await f.hello(resumeHello(h), 0);
  assert.equal(host.ready[32], 13);
  assert.equal(host.ready.readUInt16BE(33), 0);
  assert.equal(host.ready.readUInt16BE(35), b.serial);
  assert.equal(host.ready.readUInt16BE(37), c.serial);
  await back.expect([0x86, 0]);
  await c.expect([0x86, 0]);
  await host.heartbeat();
  back.ws.send(Buffer.from([0, 2, 8]));
  await host.expect([2, 2, 8]);
});

test('strict version, binary framing, room syntax, role, route, kind and lengths', async t => {
  const f = await fixture(t);
  for (const value of ['', 'hello', Buffer.alloc(0), [0x80], [0x80, 2], [0x80, 1, 1], [0x88],
    [0x81, 1, 65, 65, 65, 65, 64], [0x81, 1, 65, 65, 65, 65, 193], [0x82, 1, 1], [0, 1, 7]]) {
    await f.rejected(Array.isArray(value) ? Buffer.from(value) : value, 4005);
  }
  const h = await f.host();
  const oversized = Buffer.alloc(258, 3);
  oversized[0] = 0;
  for (const bytes of [[], [0, 1], [0, 0, 7], [2, 1, 7], [255, 3, 0], [0, 4, 3], [0, 6, 3],
    [0x80, 1], [0x84, 2], [0x88, 1], oversized]) {
    const guest = await f.join(h, 1);
    guest.ws.send(Buffer.from(bytes));
    await guest.closed(4005);
    await h.expect([0x87, 1]);
  }
  await h.heartbeat();
  for (const bytes of [[1, 4], [0, 4, 1], [4, 5, 1], [1, 1, 1], [255, 7, 1]]) {
    const badHost = await f.host();
    const guest = await f.join(badHost, 1);
    badHost.ws.send(Buffer.from(bytes));
    await badHost.closed(4005);
    await guest.closed(4004);
  }
});

test('oversize WebSocket frame is never forwarded', async t => {
  const f = await fixture(t);
  const h = await f.host(), g = await f.join(h, 1);
  const tooLarge = Buffer.alloc(52 * 1024 + 2);
  tooLarge.set([1, 4]);
  h.ws.send(tooLarge);
  await h.closed(1009);
  await g.closed(4004);
});

test('unauthenticated sockets and stalled players time out, live players stay', async t => {
  const f = await fixture(t);
  const idle = await f.open();
  const h = await f.host(), g = await f.join(h, 1);
  f.step(5000);
  await idle.closed(1006);
  await h.heartbeat();
  f.step(7000);
  await g.closed(1006);
  await h.expect([0x85, 1]);
  await f.hello(resumeHello(g), 1);
  await h.expect([0x86, 1]);
});

test('per-peer burst is limited and only the offending seat leaves', async t => {
  const f = await fixture(t);
  const h = await f.host(), g = await f.join(h, 1), witness = await f.join(h, 2);
  // The guest greeting consumes one of the initial 240 messages.
  for (let i = 0; i < 240; ++i) g.ws.send(Buffer.from([0, 2, i]));
  for (let i = 0; i < 239; ++i) await h.expect([1, 2, i]);
  await g.closed(4006);
  await h.expect([0x87, 1]);
  witness.ws.send(Buffer.from([0, 3, 7]));
  await h.expect([2, 3, 7]);
});

test('real clock resumes a host and guest after 24 seconds and expires another seat after 30 seconds',
  { timeout: 45_000 },
  async t => {
    const f = await fixture(t, { realTime: true });
    const h = await f.host(), g = await f.join(h, 1), late = await f.join(h, 2);
    const other = await f.host(), witness = await f.join(other, 1);
    const started = performance.now();
    g.ws.terminate();
    await h.expect([0x85, 1]);
    late.ws.terminate();
    await h.expect([0x85, 2]);
    other.ws.terminate();
    await witness.expect([0x85, 0]);
    const lost = performance.now();
    for (let i = 1; i <= 9; ++i) {
      await delay(Math.max(0, lost + i * 3000 + 5 - performance.now()));
      await Promise.all([h.heartbeat(), witness.heartbeat()]);
      if (i === 8) {
        assert.ok(performance.now() - lost >= 24_000);
        const back = await f.hello(resumeHello(late), 2);
        await h.expect([0x86, 2]);
        const owner = await f.hello(resumeHello(other), 0);
        assert.equal(owner.ready.readUInt16BE(33), witness.serial);
        await witness.expect([0x86, 0]);
        await Promise.all([back.heartbeat(), owner.heartbeat()]);
      }
    }
    await delay(Math.max(0, started + 28_500 - performance.now()));
    await h.expect([0x87, 1]);
    assert.ok(performance.now() - started >= 30_000);
    await f.rejected(resumeHello(g), 4009);
    await f.join(h, 1);
  });
