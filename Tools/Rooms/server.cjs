'use strict';

const { randomBytes, randomInt, timingSafeEqual } = require('node:crypto');
const { createServer } = require('node:http');
const { resolve } = require('node:path');
// Standalone package first. A source checkout can reuse the game's existing ws.
const WebSocket = require(require.resolve('ws', { paths: [__dirname, resolve(__dirname, '../../../Threejs')] }));

const HOST = 0x80, JOIN = 0x81, RESUME = 0x82, READY = 0x83, JOINED = 0x84;
const SUSPEND = 0x85, RESUMED = 0x86, LEFT = 0x87, HEARTBEAT = 0x88;
const VERSION = 1, LEAVE = 4100;
const HOST_BYTES = 52 * 1024, GUEST_BYTES = 256, GRACE = 30_000;

function newCode(rooms) {
  let code;
  do {
    code = '';
    for (let i = 0; i < 5; ++i) code += String.fromCharCode(65 + randomInt(26));
  } while (rooms.has(code));
  return code;
}

function budget(perSecond, burst, now) {
  let at = now(), tokens = burst;
  return () => {
    const time = now();
    tokens = Math.min(burst, tokens + (time - at) * perSecond / 1000);
    at = time;
    if (tokens < 1) return false;
    --tokens;
    return true;
  };
}

function send(seat, data) {
  const ws = seat?.ws;
  if (ws?.readyState !== WebSocket.OPEN) return;
  // Never queue gameplay on behalf of absent or stalled players.
  if (ws.bufferedAmount + data.length > 512 * 1024) return ws.terminate();
  ws.send(data, { binary: true });
}

function announce(room, seat, type) {
  const event = Buffer.from([type, seat.id]);
  if (seat.id === 0) {
    for (let i = 1; i <= 3; ++i) send(room.seats[i], event);
  } else if (type === JOINED) {
    send(room.seats[0], Buffer.from([JOINED, seat.id, seat.serial >> 8, seat.serial & 255]));
  } else {
    send(room.seats[0], event);
  }
}

// Guests only see their host. A returning host can reconcile missed changes,
// including a different player in a previously occupied seat.
function welcome(room, seat) {
  const data = Buffer.alloc(39);
  data[0] = READY;
  data[1] = VERSION;
  data.write(room.code, 2, 5, 'ascii');
  data[7] = seat.id;
  seat.token.copy(data, 8);
  for (const other of room.seats) {
    if (!other || (seat.id && other.id)) continue;
    if (other.ws) data[32] |= 1 << other.id;
    if (other.id) data.writeUInt16BE(other.serial, 31 + 2 * other.id);
  }
  send(seat, data);
}

function relay(room, seat, data) {
  const host = seat.id === 0;
  const to = data[0], kind = data[1];
  if (data.length < 3 || data.length > 1 + (host ? HOST_BYTES : GUEST_BYTES)) return false;
  if (host) {
    if ((to !== 255 && (to < 1 || to > 3)) || kind < 4 || kind > 6) return false;
  } else if (to !== 0 || kind < 1 || kind > 3) {
    return false;
  }
  data[0] = seat.id; // Always derive the sender from the authenticated socket.
  if (to === 255) {
    for (let i = 1; i <= 3; ++i) send(room.seats[i], data);
  } else {
    send(room.seats[to], data);
  }
  return true;
}

function createRooms({ maxRooms = 128, now = () => performance.now() } = {}) {
  if (!Number.isInteger(maxRooms) || maxRooms < 1 || maxRooms > 128) throw Error('Bad room limit');
  const rooms = new Map();
  const connections = new Map();
  const admit = budget(32, 64, now);
  const server = createServer({ maxHeaderSize: 8192, headersTimeout: 5000, requestTimeout: 5000 },
    (_req, res) => res.writeHead(404, { Connection: 'close' }).end());
  server.maxConnections = maxRooms * 4 + 32;
  server.setTimeout(5000, socket => socket.destroy());
  const wss = new WebSocket.Server({
    noServer: true, clientTracking: false, perMessageDeflate: false, closeTimeout: 1000,
    maxPayload: HOST_BYTES + 1, maxFragments: 64, maxBufferedChunks: 256
  });
  server.on('upgrade', (req, socket, head) => {
    // UE 5.9's libwebsockets client prefixes the root path with a second slash.
    // Accept the two exact root spellings only, never a suffix, query or host.
    if ((req.url !== '/' && req.url !== '//') || !admit()) return socket.destroy();
    wss.handleUpgrade(req, socket, head, accept);
  });

  function remove(room, seat) {
    if (seat.id === 0) {
      rooms.delete(room.code);
      for (const member of room.seats) member?.ws?.close(4004);
      room.seats.fill(null);
    } else {
      room.seats[seat.id] = null;
      announce(room, seat, LEFT);
    }
  }

  function expire(room, time) {
    for (const seat of room.seats) {
      if (seat && !seat.ws && time >= seat.until) remove(room, seat);
    }
  }

  function accept(ws) {
    let room, seat, evict = false;
    let take = budget(120, 240, now);
    connections.set(ws, now() + 5000);
    const reject = code => {
      evict = true;
      ws.close(code);
    };

    function greet(data) {
      const op = data[0];
      if (data[1] !== VERSION) return reject(4005);
      if (op === HOST && data.length === 2) {
        // A new host at the exact deadline need not wait for the 250 ms sweep.
        if (rooms.size >= maxRooms) {
          const time = now();
          for (const pending of rooms.values()) expire(pending, time);
        }
        if (rooms.size >= maxRooms) return reject(4007);
        room = { code: newCode(rooms), seats: Array(4).fill(null), serial: 0 };
        rooms.set(room.code, room);
      } else if ((op === JOIN && data.length === 7) || (op === RESUME && data.length === 32)) {
        const code = data.toString('latin1', 2, 7);
        if (!/^[A-Z]{5}$/.test(code)) return reject(4005);
        room = rooms.get(code);
        if (room) expire(room, now());
        if (!room?.seats[0]) return reject(4001);
      } else {
        return reject(4005);
      }

      if (op === RESUME) {
        const held = room.seats[data[7]];
        if (!held || !timingSafeEqual(held.token, data.subarray(8))) return reject(4009);
        if (held.ws) return reject(4008);
        seat = held;
        seat.ws = ws;
        seat.until = 0;
      } else {
        if (op === JOIN && !room.seats[0].ws) return reject(4003);
        const id = room.seats.indexOf(null);
        if (id === -1) return reject(4002);
        room.serial = room.serial % 65535 + 1;
        seat = { id, ws, token: randomBytes(24), until: 0, serial: room.serial };
        room.seats[id] = seat;
      }
      if (!seat.id) take = budget(240, 480, now);
      welcome(room, seat);
      if (op !== HOST) announce(room, seat, op === JOIN ? JOINED : RESUMED);
    }

    ws.on('message', (data, binary) => {
      if (ws.readyState !== WebSocket.OPEN) return;
      if (!binary) return reject(4005);
      if (!take()) return reject(4006);
      connections.set(ws, now() + 12_000);
      if (!seat) return greet(data);
      if (data.length === 1 && data[0] === HEARTBEAT) return send(seat, data);
      if (!relay(room, seat, data)) reject(4005);
    });
    const limitControl = () => { if (!take()) reject(4006); };
    ws.on('ping', limitControl);
    ws.on('pong', limitControl);
    ws.on('error', error => {
      // ws has already queued the protocol close (e.g. 1009 for oversize).
      // An ordinary transport failure still qualifies for the grace period.
      if (error.code?.startsWith('WS_ERR_')) evict = true;
      else ws.terminate();
    });
    ws.on('close', code => {
      connections.delete(ws);
      if (!seat || room.seats[seat.id] !== seat || seat.ws !== ws) return;
      seat.ws = null;
      if (code === LEAVE || evict) return remove(room, seat);
      seat.until = now() + GRACE;
      announce(room, seat, SUSPEND);
    });
  }

  function sweep() {
    const time = now();
    for (const [ws, deadline] of connections) if (time >= deadline) ws.terminate();
    for (const room of rooms.values()) expire(room, time);
  }

  const timer = setInterval(sweep, 250).unref();
  function stop() {
    clearInterval(timer);
    for (const ws of connections.keys()) ws.terminate();
    rooms.clear();
    wss.close();
    return new Promise(resolveStop => server.close(resolveStop));
  }
  return { server, stop, sweep };
}

module.exports = { createRooms, WebSocket };

if (require.main === module) {
  const args = process.argv.slice(2);
  if (args.length && (args.length !== 2 || args[0] !== '--port' ||
      !/^\d{1,5}$/.test(args[1]) || Number(args[1]) > 65535)) {
    console.error('Usage: node server.cjs [--port 0..65535]');
    process.exitCode = 1;
  } else {
    const { server, stop } = createRooms();
    server.on('error', () => {
      console.error('Vigil Rooms could not listen on the requested loopback port.');
      process.exitCode = 1;
      void stop();
    });
    server.listen(Number(args[1] ?? 0), '127.0.0.1', () => {
      console.log('Vigil Rooms listening on ws://127.0.0.1:' + server.address().port + '/');
    });
    process.once('SIGINT', stop);
    process.once('SIGTERM', stop);
  }
}
