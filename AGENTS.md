# Constantinople: Vigil (Unreal)

Vigil is a co-op arena roguelite for one to four players, set in the nave of Hagia Sophia around 1150. This folder is the native Unreal Engine 5.9 game.

It is one C++ module, `Source/Vigil`. There are no Blueprints, UMG widgets or authored maps. Code builds the nave, the fighters and the interface when the game starts, so an open editor shows an empty level until you play.

Two neighbours look similar and are separate games. `../Threejs` is the first edition, and the reference for Original campaign combat. `../Threejs-Opus` is an independent version. Do not edit either from here.

## Start

1. Run `.\Docs\Status.ps1` in PowerShell. In a few seconds it shows the installed version, whether the source is newer, what other agents have staged, what is running, free disk space, and any link, file name, option or id in these pages that is out of date. It cannot check what the pages say about how things work, so trust the code over a page.
2. Open the page for your task.

| Task | Read | Main files |
| --- | --- | --- |
| Learn the game, or design something for it | [Docs/Game.md](Docs/Game.md), then the [design canon](../../Game%20idea/README.md) | |
| Find where something lives in code | [Docs/Code.md](Docs/Code.md) | `Source/Vigil` |
| Add a blessing, oath, boss, enemy, fighter, weapon, item, page or sound | [Docs/Recipes.md](Docs/Recipes.md) | Listed per recipe |
| Change a menu, the combat display or on-screen text | [Docs/Interface.md](Docs/Interface.md) | `VigilMenus.cpp`, `VigilHUD.cpp` |
| Find, change or rebuild a model, texture, sound or icon | [Docs/Assets.md](Docs/Assets.md) | `Tools`, `Content` |
| Polish how the game looks | [Polish something](Docs/Recipes.md#polish-something), then the newest review, named by `Status.ps1` | |
| Tune combat | [Retune an attack](Docs/Recipes.md#retune-an-attack) | `VigilSkills.cpp`, `VigilMonsters.cpp` |
| Saves, shop, gear and talents | [ProfileAPI.md](ProfileAPI.md) | `VigilEconomy.cpp`, `VigilProfile.cpp`, `Content/Rules` |
| Co-op and networking | [Wire](Tools/Wire/README.md), [Rooms](Tools/Rooms/README.md) | `VigilWire.cpp`, `VigilGuest.cpp`, `VigilMode.cpp` |
| How the simulation feeds everything on screen | [Integration.md](Integration.md) | `VigilTypes.h`, `VigilSim.h` |
| Build, test or release | [README.md](README.md), [Tests](Tools/Tests/README.md) | `Tools/*.ps1` |

## Rules

**Simulation**

- Units are metres, radians for facing, and 60 Hz ticks. X runs across the nave, Z along it, and Y is up. Attack shape angles are full widths in degrees. Convert only with `Vigil::World(X,Z,Y)`, `Vigil::Rotation(Yaw)` and `Vigil::Ticks(Milliseconds)`.
- The host decides everything that affects play. The nave, actors, effects, sound and interface read `FVigilFrame` and never change an outcome.
- Ids such as `martim` and `gold_answer` are permanent. Saves, network packets, assets and sounds all use them. Add new ids at the end of a table. Never rename or reorder existing ones.
- If you change a networked field, or the order of any table in `VigilWire.cpp`, raise `Version` in that file.
- The Original campaign is frozen: its combat must keep matching the Three.js game. The tests guard only parts of it, so read [Retune an attack](Docs/Recipes.md#retune-an-attack) before changing a number it shares.

**Assets and world**

- Do not hand-edit generated files: everything in `Content/Actors`, `Content/Audio/Vigil.pcm`, the images and `Atlas.txt` in `Content/Interface`, `VigilEffects.Chain.inl` and `VigilEffects.Snuffer.inl`. Change the source and run its generator. [Docs/Assets.md](Docs/Assets.md) says where each one is.
- Everything is made for this project. Licensed motion capture is the one exception. Credit every source in [CREDITS.md](CREDITS.md).
- Sacred figures are never enemies, weapons, loot or jokes. Enemies are never a people, a faith or a nation.
- Threat red (`#FF2B2B`) means an attack that cannot be blocked. Use it for nothing else.

**Sharing this folder**

- Several agents often work here at once. Finished work waits in `Saved/Next/<Feature>` and is then merged into a version folder there, such as `V20`. While `Status.ps1` shows a version being merged, edits made straight into `Source`, `Content`, `Config` or `Tools` can be overwritten when it lands.
- To stage work instead, copy the files you need into `Saved/Next/<Feature>/Base` and edit a second copy in `Work`. While a version is being merged, start from the files in its `Repo` folder, because yours will join them. Add a `Handshake.md` listing new ids, new fields and what you checked. `Build.ps1` compiles only the live folder, so say in your reply which checks still have to run.
- Whoever lands a version also updates these pages. `.\Docs\Status.ps1 -Against Saved\Next\V20\Repo` lists what they will need.
- Run one Unreal build or editor commandlet at a time. Check that nobody else is running one first.
- Source files use LF line endings. Apply a patch with `git -c core.autocrlf=false apply -p0 <patch>`, or `-p1` if its paths start with `a/`. Patches that begin with `*** Begin Patch` are for Codex, not git.
- Player saves in `%LOCALAPPDATA%\Vigil\Saved\SaveGames` are real. Never open, edit or test against them. `Playtest.ps1` makes separate ones.

**This machine**

- F: is nearly full. `Build.ps1` refuses to start below 14 GiB free. Clear your own temporary files, and look before removing anything else.
- Blender runs only through the shared queue: `..\Threejs\node_modules\node\bin\node.exe ..\Threejs\tools\blender.mjs script.py -- args`.
- Python with NumPy and Pillow is `F:\constantinople\.venv\Scripts\python.exe -B`. Use it, but do not change it.
- Never write to `F:\MartimLab`, `F:\constantinople`, `F:\Constantinople references` or `F:\game-making-skills`. Leave ports 5188 and 5199 alone. They serve the owner's own game.
- Avoid recursive scans of `Saved` and `Intermediate`. They are large and slow to walk.

## Commands

Run these from this folder in PowerShell.

```powershell
.\Tools\Build.ps1 -Task Editor                       # Compile
.\Tools\Build.ps1 -Task Test -Balance -Reference     # Rules, balance, and fighter moves against Three.js
.\Tools\Build.ps1 -Task Package                      # Release candidate
.\Tools\Playtest.ps1 -Mode Practice -Target keeper -Hero martim -Label Keeper1 -Mute    # Screenshots of one fight
```

`Playtest.ps1` takes the screenshots. Give each run a new `-Label`, and choose the mode that can show what you changed:

| To see | Use |
| --- | --- |
| One menu page | `-Mode Fighters -Page armoury` |
| Every menu | `-Mode UI` |
| Blessing and oath cards, and rewards | `-Mode UI -Extra '-VigilUIRewards'` |
| A boss or training post, alone | `-Mode Practice -Target keeper`. It stops after 15 seconds, so add `-Seconds 60 -Shots '30,45,58'` for later phases |
| One skill on staged enemies | `-Mode Drill -Drill peal`, about 6 seconds. `-Drill` also takes `mattock`, `crossbow`, `codex`, `water`, `glass` and `chords` |
| Ordinary enemies, allies and the party list | `-Mode Play -Party 4 -Watch 4`. Add `-Boss` on Watch 3, 6, 9 or 12 |
| A crowded fight | `-Mode Crowd` |
| The packaged build, not the source | Add `-Build Package` |

Practice is always solo and gives no blessings. Drill is solo in nearly every scene. `-Hero`, `-Weapon`, `-State` and `-Seed` work with most modes. Put quotes around lists such as `-Shots '30,45'`, or PowerShell rejects them.

| You changed | Check it with |
| --- | --- |
| Rules, heroes, enemies or rewards | `-Task Editor`, then `-Task Test -Balance -Reference` |
| A model, weapon or animation | The import steps in [Docs/Assets.md](Docs/Assets.md#re-import-an-actor), then a Practice capture |
| A menu | A capture of that page, then `-Mode UI` |
| The combat display or effects | A capture that shows it, from the table above |
| Networked fields | `-Task Test`, then `.\Tools\Coop.ps1 -Party 2 -Full` |
| A release | The full list in [README.md](README.md), then `.\Tools\Promote.ps1 -VerifyOnly` |

Editor captures go to `Saved/Proof/<Label>`, and menu walks to `Saved/UIReview/<Label>`. Packaged builds use the same two folders under `Saved/NativeQA/Saved`. Look at the images yourself. A passing log does not show whether something looks right.

## Before you finish

Run `Status.ps1` again. If your change made a page wrong, fix that page as part of the same work. If someone else's did, mention it in your reply.
