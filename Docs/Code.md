# The code

A map of `Source/Vigil`, the one module that holds the whole game. File names here are exact, so you can search this page for one. Function names are given without line numbers because those move.

[How a frame travels](#how-a-frame-travels) | [How the files fit together](#how-the-files-fit-together) | [Words that differ](#words-that-differ) | [Shared contracts](#shared-contracts) | [Simulation](#simulation) | [Combat](#combat) | [Enemies](#enemies) | [Saves and economy](#saves-and-economy) | [Session and input](#session-and-input) | [Network](#network) | [Interface](#interface) | [Nave](#nave) | [Actors](#actors) | [Effects](#effects) | [Sound](#sound) | [Checks](#checks)

## How a frame travels

1. `VigilInput.cpp` turns keys and pad input into one `FVigilInput` per tick.
2. On the host, `AVigilMode::Tick` steps `FVigilSim` at a fixed 60 Hz. `FVigilSim` extends `FVigilFrame`, so the simulation and the picture of it are the same data.
3. `VigilWire.cpp` packs that frame for guests. `FVigilGuest` buffers it and predicts the guest's own movement.
4. `Presentation` in `VigilView.cpp` builds a render copy of the frame. `VigilRenderTime.h` moves it a fraction of a tick forward so motion stays smooth above 60 fps.
5. The nave, actors, effects and sound read that copy, in that order. The HUD draws last.

Data flows one way. A new visual that needs something the frame does not carry needs a field in `VigilTypes.h`, set by the simulation and sent by `VigilWire.cpp`.

## How the files fit together

- Unity builds are off, so every file includes what it uses.
- An `.inl` file is part of the one `.cpp` that includes it. It is not compiled alone. The "Part of" column names that owner.
- `AVigilController`, `FVigilSim` and `FVigilMenus` are each split over several `.cpp` files. The declaration is in the header of the same name.
- Changing `VigilTypes.h` rebuilds almost everything. Changing one `.inl` usually rebuilds only its owner.
- Comments explain why something is the way it is, often a past bug. Read them before simplifying.

## Words that differ

The game and the code do not always use the same word. Search for the one on the right.

| In the game | In the code |
| --- | --- |
| Fighter | `Hero` |
| Blessing | `Boon`, as in `Boons` and `DrawBoons()` |
| Oath | `Oaths`. The table is `Terms` |
| Alternate weapon | `Refit` and `WeaponSet` |
| Talent | `Tile`, as in `Tiles` |
| Nave: gilded, drowned, burning | `State` |
| Narthex | The `hub` phase |
| Stagger | `Stagger`, changed through `Poise()`. Boss mechanics call `KnockDown()` directly |
| Bellfounder | `Bellfounder`, and `Foundry` in folders and arguments |
| Sounder | `Sounder`, and `Sounding` for the flag |
| Horologist | `Hour`, and `Noon` in the combat display |

## Shared contracts

| File | Holds |
| --- | --- |
| `VigilTypes.h` | Units and conversions, hero and boss lists, and `FVigilInput`, `FVigilBuild`, `FVigilBody`, `FVigilShot`, `FVigilField`, `FVigilWarning`, `FVigilEvent`, `FVigilFrame` |
| `VigilCombatState.h` | A fighter's private combat timers, input buffer and charge |
| `VigilEnemyState.h` | An enemy's decision state. Host only |
| `Vigil.Build.cs`, `Vigil.cpp` | Module setup |

`FVigilBody` is one fighter or enemy. `Kind` says which. `Action` and `ActionTick` say what it is doing and since when.

## Simulation

| File | Holds |
| --- | --- |
| `VigilSim.h`, `VigilSim.cpp` | The night. `Reset`, `Start`, `BeginWatch`, `BeginWave`, `Budget`, `Spawn`, `Step`, health and damage scaling |
| `VigilNight.cpp` | More of `FVigilSim`: payout, clearing a Watch, drawing cards, voting, ending. The oath table is `Terms` |
| `VigilArena.h`, `VigilArena.cpp` | Floor bounds, piers, columns, the four rivers and line of sight |
| `VigilOrigin.h`, `VigilOrigin.cpp` | Payout forecast for the Original campaign, and the checks that replay one of its nights |
| `VigilPractice.h`, `VigilPractice.cpp` | Practice setup for each target, and the two training posts |

## Combat

| File | Holds |
| --- | --- |
| `VigilCombat.h`, `VigilCombat.cpp` | What fighters do: input, movement, dodge, guard, charge, hits, damage, staggers, executions, shots, revives |
| `VigilSkills.h`, `VigilSkills.cpp` | The tables: `Kit()` for stats and skills, `Weapon()` for attacks, `MoveFor()` for skill moves. Then skill behaviour and lasting fields |
| `VigilDeck.h` | The blessings, their materials and owners |
| `VigilBoons.inl` | Blessings tied to skills, flasks and executions. Part of `VigilCombat.cpp` |
| `VigilChords.inl` | Glass shards, Undertow, Cool Blood and the water echo. Part of `VigilCombat.cpp` |

Most shared blessings act inside `VigilCombat.cpp`, at the point they trigger. An Echo's version, where there is one, is in `VigilEnemies.cpp`. Search the blessing's id.

## Enemies

| File | Holds |
| --- | --- |
| `VigilMonsters.h`, `VigilMonsters.cpp` | The tables: every enemy's stats and attack timings, and `Reflection()` for the Echo's version of each weapon |
| `VigilEnemies.h`, `VigilEnemies.cpp` | Behaviour: choosing attacks, moving, contacts, separation, and the Chain-Warden, Bellfounder, Empress, Quadriga and Echo |
| `VigilSounder.inl` | The Sounder. Part of `VigilEnemies.cpp` |
| `VigilHour.h`, `VigilHour.inl` | The Horologist. The header is shared with the bot and the visuals |
| `VigilKeeper.h`, `VigilKeeper.inl` | The Keeper and the lost names. The header is shared in the same way |

## Saves and economy

| File | Holds |
| --- | --- |
| `VigilEconomy.h`, `VigilEconomy.cpp` | Loading `Content/Rules`, items, talents, the shop, fighter edits, level costs and awards |
| `VigilProfile.h`, `VigilProfile.cpp` | Save slots, backups, conflicts, settings and importing browser saves |
| `VigilProfile.Json.h` | Strict JSON reading helpers |

## Session and input

| File | Holds |
| --- | --- |
| `VigilController.h`, `VigilController.cpp` | `AVigilController`: startup, launching a night, saving results, and `Menu()`, which every menu command goes through |
| `VigilInput.cpp` | More of the controller: keyboard, mouse and pad, toggles and assists, and network calls |
| `VigilView.cpp` | More of the controller: menu fighter preview, render copy, camera |
| `VigilProof.cpp` | More of the controller: automated checks and screenshots for `Playtest.ps1` |
| `VigilClient.h` | What the local player owns: camera, visuals, sound and pending events |
| `VigilMode.h`, `VigilMode.cpp` | Game mode, host tick, seats and joining. Also the game instance and an empty pawn |
| `VigilCamera.h`, `VigilCamera.cpp` | Follow camera, lock-on, portrait framing and recoil |
| `VigilRenderTime.h` | Movement between ticks, for the render copy only |
| `VigilVictory.h` | The final blow, held on screen after the host has settled the night |
| `VigilDawn.h` | Timing and staging of the sunrise |

## Network

| File | Holds |
| --- | --- |
| `VigilWire.h`, `VigilWire.cpp` | The packet format: `Version`, the shared id table `Symbols()`, and encoding for frames and builds |
| `VigilGuest.h`, `VigilGuest.cpp` | A guest's buffering, prediction and correction |
| `VigilRooms.h`, `VigilRooms.cpp` | The five-letter room service connection |
| `VigilCompany.h`, `VigilCompany.cpp` | Seats, joining and packets for a room game |

## Interface

| File | Holds |
| --- | --- |
| `VigilHUD.h`, `VigilHUD.cpp` | The HUD actor, drawing primitives, captions, the combat display and the menu review tool |
| `VigilMenus.h`, `VigilMenus.cpp` | `FVigilMenus`: colours, type, every menu page, focus, actions, and the text for fighters, blessings, oaths and practice |

[Interface.md](Interface.md) maps both in detail.

## Nave

| File | Holds |
| --- | --- |
| `VigilNave.h`, `VigilNave.cpp` | The building, lamps, light, planar reflections and the three states |
| `VigilNave.Water.inl` | The rippling water grid. Part of `VigilNave.cpp` |
| `VigilNave.Dawn.inl` | Sunrise light and the coloured glass. Part of `VigilNave.cpp` |

## Actors

`VigilActors.h` and `VigilActors.cpp` load, choose and update every body. The parts below belong to it.

| File | Holds |
| --- | --- |
| `VigilActors.Reader.inl` | Reads mesh and motion files |
| `VigilActors.Motion.inl` | Clips, tracks and props, and the list matching weapon sets to actors |
| `VigilActors.Pose.inl` | Gait, foot placement and hem |
| `VigilActors.Equipment.inl` | Grips, two-handed reach, the spear, and the Warden's chain |
| `VigilActors.Dynamics.inl` | Spring reactions to hits |
| `VigilActors.Rest.inl` | How each fighter stands at ease at dawn |
| `VigilActors.Look.inl` | Skin, hair, dyes and body shape |
| `VigilActors.Keeper.inl` | The name flame at a carrier's shoulder, and the Keeper's gaze and slit |
| `VigilActors.Body.inl` | One performer: puts all of the above together each frame |
| `VigilActors.Import.inl`, `VigilActors.Materials.inl` | Editor only. Turn prepared files into assets and materials |

## Effects

`VigilEffects.h` and `VigilEffects.cpp` own one shared dynamic mesh, six movable lights and the update order. The parts below belong to it.

| File | Holds |
| --- | --- |
| `VigilEffects.Canvas.inl` | Maths and drawing helpers |
| `VigilEffects.State.inl` | Everything effects remember between frames |
| `VigilEffects.Threats.inl` | Floor warnings: shapes, rims and crosses |
| `VigilEffects.Signs.inl` | Friendly ground marks and burning footprints |
| `VigilEffects.Fields.inl` | The standard, water echo and other lasting areas |
| `VigilEffects.Events.inl` | What each game event triggers, starting with hits |
| `VigilEffects.Particles.inl` | Coins, sparks, spray and lights |
| `VigilEffects.Matter.inl` | Debris from a staggered enemy, by material |
| `VigilEffects.Motion.inl` | Weapon trails, fireballs and bronze waves |
| `VigilEffects.Heroes.inl` | Projectile launch points, jets and hero skills |
| `VigilEffects.Armaments.inl` | Mattock, crossbow and codex |
| `VigilEffects.Boons.inl` | Blessing effects and the brine jet |
| `VigilEffects.Bodies.inl` | Contact shadows, party rings, conditions and the taut chain |
| `VigilEffects.Glass.inl` | Thekla's dome and hand ward |
| `VigilEffects.Stone.inl` | Chain links, stone eruptions, columns |
| `VigilEffects.Queen.inl` | The Empress's gold reflection |
| `VigilEffects.Foundry.inl` | The Bellfounder |
| `VigilEffects.Sounder.inl` | The Sounder's wakes and gates |
| `VigilEffects.Hour.h`, `VigilEffects.Hour.inl`, `VigilEffects.Dial.inl` | The Horologist's dial and its shadows |
| `VigilEffects.Keeper.inl`, `VigilEffects.KeeperStudy.h` | The Keeper and the name flames, and staged views of them for captures |
| `VigilEffects.Clarity.inl` | Thins fire around a crowded melee |
| `VigilEffects.Afterglow.inl` | The final blow and falling bodies |
| `VigilEffects.Chain.inl`, `VigilEffects.Snuffer.inl` | Generated geometry. Do not edit |

## Sound

`VigilAudio.h` and `VigilAudio.cpp` connect one Unreal sound source to the generator below. The same `.inl` files also compile outside Unreal, in `Tools/Audio/render.cpp`, against small stand-ins for the frame structs. If the director reads a new field, add it to the stand-in too.

| File | Holds |
| --- | --- |
| `VigilAudio.Bank.inl` | Reads `Vigil.pcm`. Limits on cues, takes and voices |
| `VigilAudio.Mixer.inl` | Voices, buses, ducking and limiter |
| `VigilAudio.Room.inl` | Nave and narthex echo |
| `VigilAudio.Score.inl` | Music. The singers follow the lamps |
| `VigilAudio.Director.inl` | Decides which cue plays for which event. The largest sound file |
| `VigilAudio.Deck.inl` | Blessings, oaths and Yusuf's tanks. Part of the director |
| `VigilAudio.Keeper.inl` | The Keeper and the lost names. Part of the director |
| `VigilAudio.Dawn.inl` | The sunrise. Part of the director |

## Checks

| File | Holds |
| --- | --- |
| `VigilTests.h`, `VigilTests.cpp` | The rule suite. `VigilTests.Controls.inl` covers input and replays, `VigilTests.Balance.inl` plays full nights |
| `VigilBot.h`, `VigilBot.cpp` | The automatic player used by tests and captures |
| `VigilDrill.h`, `VigilDrill.cpp` | Staged scenes that show every skill, for filming |
| `VigilCrowd.h`, `VigilCrowd.cpp` | A four-player crowd scene for performance |
| `VigilHands.inl`, `VigilAccessHands.inl` | Drive the real menus and controls with simulated input. Part of `VigilProof.cpp` |
| `VigilActors.Rehearsal.inl` | Tests hit reactions on every imported rig. Part of `VigilActors.Check.inl` |

Any file with `Check`, `Tests`, `Reference` or `Contention` in its name tests the file or feature it is named after. Extend the matching one when you change a rule. [Tools/Tests/README.md](../Tools/Tests/README.md) explains what the suite covers.
