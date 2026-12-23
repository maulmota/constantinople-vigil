# Vigil wire format

`VigilWire.h` and `VigilWire.cpp` implement the native packet codec using Unreal Core. No net driver, sockets, game world, loaded profile or rule files are required by the codec. Both ends must run the same schema. Bump `Version` when changing the layout or reordering any table.

## Controller integration

Schema 11 reserves bit 7 of the frame flags for Original. This limits the last Watch to IX and forbids all alternate boss flags. Every active hero must be one of the three returning classes using its base set. A guest can submit a refit. The host validates that build, then borrows the base weapon at the same grade for this night. The guest replays its inputs with that same temporary build. Joining as one of the other four classes is refused. A change of format resets interpolation.

Schema 10 records the personal departure Watch in the low four bits and the early Dawn entitlement in bit 4. A guest who rings out can leave the room while the other fighters press on. The later outcome cannot overwrite the earlier receipt. A fighter who fell retains the original XP and loss even if the crew subsequently banks.

The guest buffers the remote hall and replays local intent against the newest confirmed frame. Its pose clock can advance in fractions of a tick. The simulation, rewards, contacts, effect triggers and sounds use host state. The sender releases input when focus changes, preserving in-flight acknowledgements. A reset starts a fresh view without replaying the last room's contacts.

Schema 9 adds the Watch XII route in flag bit 6 and the Keeper's attacks, offers and rescue events. The authoritative snapshot includes the lit lamp mask and the lost or carried name as a persistent field. A guest reconnecting during a carry can display the deadline and destination without the pickup event. An unset route flag retains the Echo.

Schema 8 expands the symbol table for the new cards and attacks. A fighter or Echo carrying a signature blessing sends only its own extra fields. These are Spare Oil charges and the recharge tick, the Two Tanks fluid, the Paid Back window or the Borrowed Blow window. A missing blessing resets that state on decode. The host still decides every hit, refund and healing amount.

Schema 7 added the Watch IX route to the frame flags. The host chooses Watch III, VI and IX independently. The Horologist stores four simultaneous progress counters in the sixteen bits of `Variant`. A client does not derive this progress from the location of its own fighter.

The build packet encodes the hero in the low three bits of the class value. The upper bits select the native kit, Martim's mattock, Eudokia's crossbow or Thekla's codex. Both writer and reader reject an unknown or mismatched pair. The dressed body stores the same choice beside the grade bits. An Echo uses its copied hero as the owner. During a change of kit, take a discrete pose instead of blending unrelated sockets.

- Call `Encode` once for the shared server snapshot. Each packet contains the current visible state, so losing one needs no recovery packet. The API returns false and clears the output if any field exceeds a limit. A controller can retry without a burst of cosmetic events.
- Call `Decode` only on server snapshots. On failure, keep the previous frame. Set the recipient's `LocalId` and local lock, camera, view and accessibility settings on the presentation copy. Only the held guard flag of `Input` is needed for aiming. `LastSeq` remains the server acknowledgment. Combat, enemy AI and attack bookkeeping stay on the server.
- Drop stale and duplicate snapshots before queueing events. Keep same-tick lobby changes. Queue the accepted events by tick and consume each once when playback reaches it. `Interpolate(A, B, Alpha, Out)` always empties `Out.Events`. It interpolates motion and takes discrete state from A until B is reached. It can write into either argument. A new night never blends with the old one.
- Direct UDP snapshots include up to six previous updates of presentation events. Each night has its own event counter. Use `QueueEvents` on each accepted snapshot before interpolation. It skips repeated contacts, retains new contacts on the same tick and reports gaps longer than the available history. The direct host retains up to 96 prior events across 12 ticks. Ordered room frames carry fresh events only during connected play. For a reconnect the host keeps the latest second, capped at 192 events, and resends the suffix after confirming the seat. A returning guest waits for that confirmation before consuming a view. The time limit keeps old effects from playing all at once after a long interruption. Send critical transitions including final results reliably. The night ID, banked amount, XP, inventory, purse, killer and extraction flags persist on the state itself.
- Use `PackBuild` on the client and only `ReadBuild` for incoming join bytes. The latter validates the entire packet before replacing either output. Reject a failed join. Never pass client submissions to the frame decoder.

## Layout and bounds

The six-byte prefix is ASCII V, kind S or B, version, compression flag and a little-endian uint16 raw length. The payload follows, then a little-endian CRC32 of prefix and transmitted payload. The checksum detects corruption. Sender authentication and authorization are transport and controller concerns.

| Property | Encoding |
| --- | --- |
| Integers and lengths | Canonical unsigned LEB128 with field limits |
| Clocks | Signed offsets from the 60 Hz frame tick with zero reserved for unset |
| Spatial data | Signed 16-bit millimetres, centimetres per second, yaw in 1/5000 radian steps. Values outside the fixed range use a float escape |
| Bars and rewards | Small nonnegative whole numbers use varints. Fractions and larger values retain float32 precision |
| Identifiers | Fixed symbol codes plus up to 256 literal IDs per snapshot, each at most 64 ASCII characters. The decoder bounds new name-pool allocations across connections |
| Text | Length-prefixed UTF-8, checked for canonical encoding and embedded NULs |
| Snapshot | Up to 48 KiB raw, 128 bodies including death poses, 512 shots, 256 fields, 256 warnings, 1,024 events |
| Compression | Zlib with speed bias from 384 bytes when savings exceed 16 bytes. Builds never accept compression |
| Build | At most 192 bytes of payload. The default build with a one-letter ASCII name is 27 bytes including framing |

The native profile stores weapon, head, body, hands, feet and charm grades as six pairs of bits. Grade zero can mean empty or Plain. The client sends the grade mask, three talent path lengths, four integer attributes, six appearance choices and a name of 1–24 characters. The server limits talents to ten contiguous tiles across the class's paths. It validates the attainable attribute totals under rank 0–3, then recreates the perks, tier and all eleven modifiers. No client spelling enters the server name pool. A legal loadout remains a claim from a local save. The packet cannot establish ownership or progression.

## Checks

Call `VigilWire::SelfTest(Error)` from the native test runner. Success clears `Error`. Failure returns false with the failing case. The checks cover up to six consecutive dropped datagrams, a 400 ms room interruption, duplicates, same-tick events, bounded recovery, raw and compressed snapshots, a 22-body size budget, corruption, invalid lengths and text, class and stat limits, animation timing, interpolation, inventory and results.

Run `python -B Tools/Wire/check_rules.py` from the Unreal project root with Python 3.10 or newer. This offline consistency check compares the codec tables and modifier expressions against the native profile and rule files. It enumerates all 28,672 hero and grade combinations, including optional Plain slots. Runtime checks still belong in the native runner.
