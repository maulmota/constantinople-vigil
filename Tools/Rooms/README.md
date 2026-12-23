# Optional Vigil rooms

One native host and up to three guests share a five-letter code. The host runs the simulation and validates gameplay. Direct-address games work independently. No hosted endpoint is provided. Clients connect only on `FVigilRooms::Open`.

## Local check

Use Node 20 or newer. This checkout reuses `Builds/Threejs/node_modules/ws` without an install. Run these commands from the Unreal project root.

```powershell
node --test Tools/Rooms/rooms.test.cjs
node Tools/Rooms/server.cjs --port 0
```

Tests use temporary ports on `127.0.0.1`. They include a real resume after 24 seconds, a 30-second expiry and exact boundary checks for host and guest seats. They also cover room isolation, routing, capacity, packet, rate and idle checks. The second command starts the foreground service and prints its loopback URL. Stop it with Ctrl+C.

Pass `-VigilRelay=ws://127.0.0.1:<port>/` to each local game with the printed port, or set `Relay` under `[Vigil.Cooperation]` in Game.ini. Leave the endpoint unset to disable code-based rooms. Host a room, then enter its code on each guest.

For a reconnect check, add `-VigilQA -VigilDropAt=5` to one local guest. Once that guest has a fighter and five seconds have elapsed, the game calls `TestDrop()` once. Expect `Suspend` then `Resume` with the original seat.

## Native integration

Include the UE `WebSockets` module. Use `Open(URL)` to host or `Open(URL, Code)` to join. Call `Tick()` and process `Drain()` in order every game frame. `Ready` establishes the local seat. `IsOpen()` includes retries and `IsReady()` means the handshake is complete.

`Send(To, Bytes)` includes the kind byte and at least one payload byte. Guests 1-3 send builds, input or decisions (kinds 1-3, up to 256 bytes) to host 0. The host sends frames, welcomes or reasons (kinds 4-6, up to 52 KiB) to one guest or 255 for broadcast. The service supplies the sender ID. Refresh the greeting and current state on resume because no gameplay is replayed.

`Close()` leaves immediately when connected and always stops retries. For an unexpected disconnect, the service holds the seat for 30 seconds from detection. The open game retries for up to 30 seconds from its own detection using a private 24-byte token held in memory. Retries do not reset either deadline. The service accepts a return strictly before expiry. A fresh launch or the five-letter code alone cannot restore that seat.

The host runs the fight during a transport outage. Suspended fighters can still take damage and timed choices continue. While the host is absent, the service refuses new joins, drops gameplay packets and lets reserved guests reconnect. A returning host gets the updated seat roster. Guest expiry frees one seat. Host leave, host expiry or a service restart ends the room. There is no host transfer. Direct-address connections are separate and have no seat reservation.

## Optional deployment

The standalone service needs `server.cjs` and the pinned `ws` dependency from `package.json`. It listens only on IPv4 loopback. For remote play, put a trusted TLS proxy on the same machine, forward WebSocket upgrades to `/` on the chosen local port, and configure a certificate-verified `wss://` URL in the game. Keep credentials and invite codes out of URLs and logs. Plain `ws://` is limited to `127.0.0.1` or `localhost`. No public listener or proxy is started here.

One process holds at most 128 rooms. Each socket must greet within 5 seconds and send traffic within 12 seconds. The client sends a heartbeat every 3 seconds. Guest and host limits are 120 and 240 messages per second respectively, with a two-second burst allowance. Slow receivers are disconnected at 512 KiB of queued data.
