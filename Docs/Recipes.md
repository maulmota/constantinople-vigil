# Recipes

What to touch when you add or change something.

**Start from a finished example.** Most recipes name one. Search for its id, and the places where it appears are the places your new one needs. That search stays right even when this page falls behind.

```powershell
Get-ChildItem Source\Vigil,Content\Rules -File | Select-String honour_guard -List | ForEach-Object Path
```

Then search `Tools`, skipping `Tools/Actors/Import`, `Tools/Actors/Decoded` and folders named `out`, which are very large.

[Every addition](#every-addition) | [Retune an attack](#retune-an-attack) | [Polish something](#polish-something) | [Blessing](#blessing) | [Oath](#oath) | [Boss](#boss) | [Enemy](#enemy) | [Fighter](#fighter) | [Alternate weapon](#alternate-weapon) | [Item or talent](#item-or-talent) | [Menu page](#menu-page) | [Saved field](#saved-field) | [Sound](#sound) | [Icon or card art](#icon-or-card-art)

## Every addition

1. Check that it does not exist yet. The [canon](../../../Game%20idea/README.md) may already design it, and `Saved/Next` may already hold it, finished. While a version is being merged, run `.\Docs\Status.ps1 -Against Saved\Next\V20\Repo` with that version's name. It lists the new ids and pages that are about to land.
2. Choose a permanent id in lower case, with words joined by `_`.
3. Add it at the end of its table. Order is part of the network format and of seeded nights.
4. Add the id to `Symbols()` in `VigilWire.cpp` and raise `Version` there.
5. Keep it out of the Original campaign.
6. Add it to [Game.md](Game.md), and to [Playing.md](../Playing.md) if players need to know. `Status.ps1` lists ids that are missing from these pages.
7. Compile, run `.\Tools\Build.ps1 -Task Test -Balance -Reference`, then look at it. [AGENTS.md](../AGENTS.md#commands) says which capture shows what.

## Retune an attack

1. Find the number in [Where the numbers live](Game.md#where-the-numbers-live).
2. **Check whether the Original campaign uses it.** Original is frozen, and it shares the first three fighters with their base weapons, the Oarsman, Archer, Hound, Sentinel and Chain-Warden, and the first nine blessings. To change one for Expanded nights only, leave the table alone and branch on `Original` where the number is used. For an enemy attack that is `Start()` in `VigilEnemies.cpp`. For blessings and hits, follow the examples in `VigilCombat.cpp`.

   The tests catch only some mistakes here. [Combat verification](../Tools/Combat/Verification.md) has the details.

   | Test | What it covers |
   | --- | --- |
   | `-Task Test` | An Original night's draws, wave sizes, rewards and some of its rules, in `VigilOrigin.cpp` |
   | `-Reference` | The first three fighters' moves against Three.js, under Expanded rules. An Expanded-only change to one of them makes it fail |
   | Nothing | Whether enemy and boss timing or damage still match Three.js in Original. Add a check to `VigilOrigin.cpp` when you branch |

3. If it is a fighter's weapon, decide whether the Echo's version should change too. That is `Reflection()` in `VigilMonsters.cpp`.
4. **Search all of `Source/Vigil` for the old number.** Some code repeats it. `Crossfire()` in `VigilEnemies.cpp`, which spaces out arrows, has its own copy of the archer's 950 ms wind-up.
5. If you changed timing, look at the animation. Clips stretch to fit the code's wind-up, active and recovery times, so a small change needs no new clip. For Ragna, Niketas, Irene and Yusuf, also update the row in [Actions.md](../Tools/Combat/Actions.md), because the weapon checks read it. For bosses and alternate weapons, `-Task CheckActors` expects the clip and the code to agree tick for tick, so change the clip as well.
6. Search for the old number in displayed text: `VigilMenus.cpp`, `VigilSkills.cpp`, `Content/Rules` and `Playing.md`.

## Polish something

1. Read the newest art review, which `Status.ps1` names. It describes the version in its file name, not the current source. Search `Source/Vigil` and `Saved/Next` for each point first, because it may be fixed already.
2. Take a capture before you change anything. Use the same mode, target, fighter and `-Seed` afterwards, so the two can be compared.
3. Find the files through [Code.md](Code.md), [Assets.md](Assets.md) or [Interface.md](Interface.md).
4. Check it in all three naves (`-State`), at more than one resolution, and with Reduce motion and Colour-safe cues on.
5. Check it in a crowd: `.\Tools\Playtest.ps1 -Mode Crowd -Label Crowd1`. Something that looks good alone can hide a warning when four players fight.

## Blessing

Example: `assay` (shared), or `two_tanks` (one class's signature).

| Step | Where |
| --- | --- |
| Id, material and owner | `Cards` in `VigilDeck.h`. It joins the Expanded draw as soon as it is in the table |
| Effect | `VigilCombat.cpp` where it triggers, or `VigilBoons.inl`, `VigilChords.inl` or `VigilSkills.cpp`. Timers go in `VigilCombatState.h` |
| What an Echo does with it | `VigilEnemies.cpp` |
| Name and description | `OffersById[]` in `VigilMenus.cpp` |
| Sound | `VigilAudio.Deck.inl`, and the matching list in `Tools/Audio/Deck/catalogue.inl` |
| Look | `VigilEffects.Boons.inl` |
| Card and small icon (`m_<id>`, `i_<id>`) | `Tools/Interface/inlays.cjs`, then [pack and verify](#icon-or-card-art) |
| Checks | `VigilExpansion.Check.inl`, `VigilEffects.BoonCheck.inl`, `VigilTests.cpp`, `Tools/Audio/Deck/checks.inl` |

- Give each class one signature only. The draw reserves a single slot for it at Watch III.
- Every material holds the same number of shared blessings: four in V19, eight in V20. `verify.cjs` checks this. A new one should replace another, or come as a set of five, one per material.
- Keep the description within 104 characters. `verify.cjs` checks that too.

## Oath

Example: `honour_guard`.

| Step | Where |
| --- | --- |
| Id, kind and payout percentage | `Terms` in `VigilNight.cpp`. It joins the Expanded draw at once |
| Effect | Usually `VigilSim.cpp`. Some are in `VigilCombat.cpp` or `VigilEnemies.cpp` |
| Name, description and the same percentage | `OffersById[]` in `VigilMenus.cpp` |
| Sound | `VigilAudio.Deck.inl` |
| Card and small icon | `Tools/Interface/inlays.cjs`, then [pack and verify](#icon-or-card-art) |
| Checks | `VigilTests.cpp`, `VigilGuard.Check.inl`, `Tools/Audio/Deck/checks.inl` |

## Boss

Example: `horologist`. This is the largest recipe apart from a fighter: more than 25 source files. Write down the one question the boss asks before starting.

| Step | Where |
| --- | --- |
| Stats and moves | `VigilMonsters.cpp` |
| Identity | `Vigil::Boss()` and a frame flag, in `VigilTypes.h` |
| Behaviour | Its own `.h` for shared timing and `.inl` for logic, included by `VigilEnemies.cpp`. `VigilHour.h` and `VigilHour.inl` are the pattern |
| When it appears | `BeginWave()` in `VigilSim.cpp`, `Open()` in `VigilMode.cpp`, `LaunchNight` in `VigilController.cpp` |
| Practice | `VigilPractice.cpp`, `Trials[]` in `VigilMenus.cpp`, the `-Target` list in `Tools/Playtest.ps1` |
| Network | `Symbols()`, the frame flag and `Version` in `VigilWire.cpp` |
| Menus | `Night()`, `NightRoute()`, `Waiting()` and `Human()` in `VigilMenus.cpp` |
| Combat display | `VigilHUD.cpp` |
| Model | A new folder under `Tools`, listed in `extraRoots` in `Tools/Actors/prepare.mjs`, then [import it](Assets.md#re-import-an-actor). Also `VigilActors.cpp`, `VigilActors.Import.inl` and `VigilActors.Body.inl` |
| Sound and music | `VigilAudio.Director.inl`, `VigilAudio.Score.inl` |
| Effects | Its own `.inl`, plus the State, Motion, Bodies, Events, Matter and Afterglow parts of `VigilEffects` |
| Automatic player | `VigilBot.cpp`, so tests can beat it |
| Captures and co-op | `VigilProof.cpp`, `Tools/Playtest.ps1`, `Tools/Coop.ps1` |
| Checks | Its own `.Check.inl` files, `VigilActors.Check.inl`, `VigilHands.inl` |

**The network flag is full.** All eight bits of the frame's flag byte are in use, so one more optional boss needs a wider field in `VigilWire.cpp`. Change `Ar.UInt(Flags, 255)`, and the `Flags&120` test that keeps optional bosses out of Original nights.

## Enemy

Example: `marble_mourner`.

| Step | Where |
| --- | --- |
| Stats, moves and wave cost | `VigilMonsters.cpp` |
| Behaviour | `VigilEnemies.cpp` |
| First Watch and limit per wave | `BeginWave()` in `VigilSim.cpp` |
| Network id | `VigilWire.cpp` |
| Model | `Tools/Monsters`, listed in `Tools/Actors/prepare.mjs`, then [import it](Assets.md#re-import-an-actor). Also `VigilActors.cpp` and `VigilActors.Dynamics.inl` |
| Sound | `VigilAudio.Director.inl` |
| Effects | The Bodies, Motion and State parts of `VigilEffects` |
| Name on screen | `VigilHUD.cpp` |
| Automatic player and staged scenes | `VigilBot.cpp`, `VigilDrill.cpp` |
| Checks | `VigilTests.cpp`, `VigilEffects.Checks.inl` |

## Fighter

Example: `melodos`, which appears in about 35 source files and nearly 50 files under Tools. Plan it as a project with stages, not one change.

| Step | Where |
| --- | --- |
| Identity | `Vigil::Hero()` in `VigilTypes.h`, `Heroes` in `VigilEconomy.cpp` |
| Combat | `Kit()`, `Weapon()` and `MoveFor()` in `VigilSkills.cpp`, plus `VigilCombat.cpp` |
| Echo's version | `Reflection()` in `VigilMonsters.cpp`, plus `VigilEnemies.cpp` |
| Signature blessing | `VigilDeck.h`, then the [blessing](#blessing) recipe |
| Gear and talents | Four weapons in `items.json`, three paths in `more_talents.json` |
| Menus and display | `Heroes[]` in `VigilMenus.cpp`, `VigilHUD.cpp`, `VigilView.cpp`, `VigilCamera.cpp` |
| Body, clothing, weapon | `Tools/Arsenal`, `variants` in `Tools/Actors/prepare.mjs`, then [import it](Assets.md#re-import-an-actor) |
| Face and hair | `Tools/Portraits` |
| Dawn pose, skin and hair colours | `VigilActors.Rest.inl`, `VigilActors.Look.inl` |
| Sound and effects | `VigilAudio.Director.inl`, `VigilEffects.Heroes.inl`, `VigilEffects.State.inl` |
| Seal and portrait | `Tools/Interface/coins.cjs`, `Art/Portraits` |
| Practice, automatic player, staged scenes | `VigilPractice.cpp`, `VigilBot.cpp`, `VigilDrill.cpp` |
| Network id | `VigilWire.cpp` |

## Alternate weapon

Example: `crossbow`. As of 23 December 2026 a third set for each of the first three fighters was being merged, so check `Saved/Next/Third` first.

| Step | Where |
| --- | --- |
| Which class owns it | `Refits[]` in `VigilEconomy.cpp` |
| Four grades | `Content/Rules/refits.json` |
| Attacks, defence and Q skill | `Kit()` and `Weapon()` in `VigilSkills.cpp`, plus `VigilCombat.cpp` |
| Echo's version | `Reflection()` in `VigilMonsters.cpp` |
| Network id | `Symbols()` in `VigilWire.cpp` |
| Menu text and art | `AlternateSet()`, `Handling()` and `WeaponArt()` in `VigilMenus.cpp` |
| Reticle | `Aiming()` in `VigilHUD.cpp` |
| Model and motion | `Tools/Arsenal/Armaments`, `Tools/Actors/weapons.mjs`, then [import it](Assets.md#re-import-an-actor) as `<hero>_<set>` |
| Actor chosen for it | `VigilActors.Motion.inl`, `VigilActors.Equipment.inl`, `VigilActors.Rest.inl` |
| Sound and effects | `VigilAudio.Director.inl`, `VigilEffects.Armaments.inl`, `VigilEffects.Heroes.inl` |
| Item icons | `Tools/Interface/pack.cjs` |
| Automatic player, staged scenes, captures | `VigilBot.cpp`, `VigilDrill.cpp`, the `-Weapon` list in `Tools/Playtest.ps1` |
| Checks | `VigilArmaments.Check.inl`, `VigilEchoArms.Check.inl`, `VigilRefit.Tests.inl` |

## Item or talent

`LoadRules()` in `VigilEconomy.cpp` checks these files at startup and refuses to open a profile if anything is off. The counts come from tables in the code, so a new item means changing both.

- **Base items** (`items.json`): four grades for every fighter's weapon and every shared slot.
- **Alternate weapons** (`refits.json`): four grades for every entry in `Refits[]`.
- **Talents** (`talents.json`, `more_talents.json`): exactly three paths of five tiles per class.

```json
{"id":"weapon2","name":"Spear of the Gates","slot":"weapon","grade":"Gilded","price":160,"stats":{"might":5,"fervour":3},"trait":"stagger","hero":"martim"}
```

- An item id is its family or slot plus the grade, 0 to 3.
- Plain items have one stat, the others two. Gilded and Imperial items must have a trait from the list in `ReadItem`. Lower grades must not.
- Alternate weapons also name their `"weaponSet"`.
- A talent's effect is always in code. Example: `light_roll`, read in `VigilSkills.cpp`. Its icon comes from `Tools/Interface/tiles.cjs`, and its id goes in `Symbols()`.

To change a name, price or stat, edit the JSON alone.

## Menu page

Example: `stash`. [Interface.md](Interface.md) explains how pages work.

1. Declare the function in `VigilMenus.h` and write it in `VigilMenus.cpp`.
2. Add the page name to `DrawMenu()`, and its first focus to `Enter()`.
3. Open it with a control whose action is `visit <page>`. For a new station in the narthex, add a row to `Stations[]` in `Narthex()`.
4. Handle new actions in `Execute()`. Anything that changes the game or a save goes through `Change()` and `AVigilController::Menu`.
5. Add the name to the `-VigilPage` list in the `FVigilMenus` constructor in `VigilHUD.cpp`.
6. Add steps to `Content/Interface/Review.txt`, and a row to the table in `Interface.md`.
7. Capture it with `-Page`, then run `-Mode UI`.

If the page shows something the save does not hold yet, add a [saved field](#saved-field) first.

## Saved field

Example: `Receipts`, the nights a profile has already been paid for. The [profile guide](../ProfileAPI.md) explains how saving works.

1. Add it to `FVigilProfileData` in `VigilProfile.h`.
2. Write it in `Encode()` and read it in `Decode()`, both in `VigilProfile.cpp`. Reading is strict, so decide what an old save without the field means.
3. Reject impossible values in `Valid()` in `VigilEconomy.cpp`.
4. Set it through a profile command, or in `Award()` if a finished night decides it.
5. Test the round trip, an old save and a damaged one in `VigilProfile.Tests.inl`.

An older build drops fields it does not know the next time it saves. If losing the field would hurt a player, raise `version` for saves that use it. The older build then leaves the file alone.

## Sound

1. Describe the sound in `Tools/Audio/forge.py`, or in the folder of the boss or weapon it belongs to.
2. Check the [limits of the bank](Assets.md#sound), then run `pack.py`.
3. Choose when it plays in `VigilAudio.Director.inl`. Blessings and oaths are in `VigilAudio.Deck.inl`.
4. If the director reads a new frame field, add it to the stand-in structs in `Tools/Audio/render.cpp`.
5. Build and run the offline renderer to check it. The [audio guide](../Tools/Audio/README.md) has the commands.

## Icon or card art

Example: `passing_bell` for a card.

1. Draw it in code:
   - a plain icon in `Tools/Interface/pack.cjs`
   - blessing and oath cards in `inlays.cjs`
   - talent tiles in `tiles.cjs`
   - class seals in `coins.cjs`
2. Run `node Tools/Interface/pack.cjs`, then `node Tools/Interface/verify.cjs`. If you added a card, update the counts in `verify.cjs`.
3. Use it by name, such as `Badge(TEXT("i_door"),...)`.
4. Look at it. For a card, run `-Mode UI -Extra '-VigilUIRewards'`. That walk shows only some cards, so to see another, put its id in one of the hands in `SampleRewards()` in `VigilMenus.cpp`.

**To redraw an existing card,** first find where it comes from in [Assets.md](Assets.md#interface-art). Sixteen are copied from the read-only Three.js folder. Redraw one of those in `inlays.cjs`, and make `pack.cjs` skip its id in both `files('icons')` and `files('large')`. Otherwise the packer stops because the name exists twice.
