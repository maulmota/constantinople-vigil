# The assets

Where every model, texture, sound and icon comes from, and how to rebuild it.

Almost nothing in `Content` is made by hand in the Unreal editor. Scripts under `Tools` generate the source files, and an importer turns those into `Content`. To change an asset, change its source and run the steps again. An edit made in `Content` is lost at the next import.

[At a glance](#at-a-glance) | [Characters](#characters) | [Re-import an actor](#re-import-an-actor) | [Interface art](#interface-art) | [Sound](#sound) | [Nave](#nave) | [Effects](#effects) | [Rules data](#rules-data) | [Concept art](#concept-art)

## At a glance

| Kind | In the game | Made in | Guide |
| --- | --- | --- | --- |
| Fighters, enemies, bosses | `Content/Actors` | Several places, listed below | [Actors](../Tools/Actors/README.md) |
| Weapons, armour, clothing | Built into each fighter | `Tools/Arsenal` | [Arsenal](../Tools/Arsenal/README.md) |
| Faces and hair | Built into each fighter | `Tools/Portraits` | [Portraits](../Tools/Portraits/README.md) |
| Building, lamps, light maps | `Content/Nave` | `Tools/Nave` and the Three.js source | [Nave](../Tools/Nave/README.md) |
| Fire, glass, warning marks | `Content/Effects`, drawn in code | `Tools/Effects`, `VigilEffects*` | [Effects](../Tools/Effects/README.md) |
| Icons, cards, frames, backgrounds | `Content/Interface` | `Tools/Interface` | [Interface](../Tools/Interface/README.md) |
| All sound and music | `Content/Audio/Vigil.pcm` | `Tools/Audio` | [Audio](../Tools/Audio/README.md) |
| Items and talents | `Content/Rules/*.json` | Edited by hand | [ProfileAPI](../ProfileAPI.md) |

Attack timings that animation must match are in [Combat/Actions.md](../Tools/Combat/Actions.md). The enemies' readable cues are in [Monsters](../Tools/Monsters/README.md).

## Characters

Each actor has a mesh (`SK_<id>`), a rig (`Rig_<id>`) and motion data (`DA_<id>`) under `Content/Actors`. `Surfaces` and `Textures` there are shared and have generated names.

| Actor ids | Body and motion | Added on top |
| --- | --- | --- |
| `martim`, `toxotes`, `kandelaptes` | `../Threejs/public/models/<id>` | Gear in `Tools/Arsenal/out/<id>`, face in `Tools/Portraits/out/<id>`. Martim's spear is in `Tools/Arsenal/Fidelity/out/martim` |
| `varangian`, `spatharios`, `melodos`, `alchemist` | Borrowed skeleton: `kandelaptes`, `martim`, `toxotes`, `martim`, in that order | Gear, clothing and attacks in `Tools/Arsenal/out/<id>`, face in `Tools/Portraits/out/<id>`. Yusuf's tanks are in `Tools/Arsenal/Expansion/out/alchemist` |
| `martim_mattock`, `toxotes_crossbow`, `kandelaptes_codex` | The base fighter | Weapon and motion in `Tools/Arsenal/out/<id>`, made by `Tools/Arsenal/Armaments` |
| `drowned_oarsman`, `cinder_archer`, `gilt_hound`, `bronze_sentinel`, `chain_warden` | `../Threejs/public/models/<id>` | |
| `lamp_moth`, `marble_mourner`, `porphyry_empress`, `quadriga` | `Tools/Monsters/Models/<id>` | |
| `bellfounder`, `sounder` | `Tools/Foundry/Models/<id>` | |
| `horologist` | `Tools/Hour/Models/horologist` | |
| `keeper` | `Tools/Keeper/Models/keeper` | |
| `practice_post` | `Tools/Actors/Post/Models/practice_post` | |

The Echo has no files. It wears the actor of whichever fighter it copies.

A source folder holds `model.glb` and `model.json`. They use metres, with Y up and the face towards +Z. The importer converts to Unreal centimetres.

Three things to know before changing a fighter:

- Gear exists in four grades, and every grade is in the mesh. Check all four.
- A change to shared clothing, boots or a face also needs that fighter's alternate-weapon actor imported again.
- Contact frames must stay on the ticks the code uses, because the host decides hits. `Combat/Actions.md` lists them for Ragna, Niketas, Irene and Yusuf. For everyone else, read `Weapon()` in `VigilSkills.cpp` and the tables in `VigilMonsters.cpp`.

On 23 December 2026 another agent began rebuilding fighter animation and weapon placement in `Tools/Motion`. It has no guide yet. Ask before changing fighter clips.

## Re-import an actor

From the Unreal folder, for one or more ids:

```powershell
$Node = '..\Threejs\node_modules\node\bin\node.exe'
& $Node Tools\Actors\prepare.mjs martim chain_warden
& $Node Tools\Actors\verify.mjs martim chain_warden
.\Tools\Build.ps1 -Task Actors -Actors 'martim,chain_warden'
.\Tools\Build.ps1 -Task CheckActors
```

Then look at it: `.\Tools\Playtest.ps1 -Mode Practice -Hero martim -Label MartimCheck1`, or `-Target chain_warden` for a boss.

`Tools/Actors/Import` and `Tools/Actors/Decoded` are working files that these steps recreate. `Import` is over 2 GB. Another agent may be using them, so check before clearing them.

## Interface art

`node Tools/Interface/pack.cjs` builds every image and `Atlas.txt`, the list of sprite names and positions. `node Tools/Interface/verify.cjs` checks them against the rules. The packer needs the `sharp` package, which it finds in the Codex runtime cache under the user's home folder.

Code asks for a sprite by name, such as `Badge(TEXT("i_door"),...)`.

| Prefix | Page | What | Source |
| --- | --- | --- | --- |
| `i_` | `Icons.png` | Skills, talents, conditions, menu symbols, small card seals | Three.js icons, `pack.cjs`, `tiles.cjs` |
| `m_` | `Mosaics.png`, `Rewards.png` | The painted card for each blessing and oath | Three.js art, `roundels.cjs`, `inlays.cjs`, `mosaic.cjs` |
| `item_` | `Items.png` | Shop and pack items | Three.js art |
| `prop_`, `off_` | `Props.png` | Real renders of held weapons, by grade | `Tools/Arsenal/out/*/icon*.png` |
| `p_` | `Portraits.png` | Seven fighters and four residents | Three.js art, `Art/Portraits/<name>.png` |
| `s_` | `Seals.png` | Class seals. Martim's is `s_kontaratos` | Three.js art, `coins.cjs` |
| `f_`, `g_` | One file each | Frames and gradients | Three.js frames, `pack.cjs` |
| None | `narthex.jpg`, `choice.jpg`, `key-art.jpg`, `nave_*.jpg`, `mosaic-talents.jpg` | Full-screen backgrounds | Three.js art, `Game idea/Art/Arena` |

The blessing and oath cards come from three places:

| Cards | Source |
| --- | --- |
| The first nine blessings, the first six oaths and `keep_vigil` | Copied from Three.js |
| `undertow`, `river_step`, `cool_blood`, `cut_glass`, `starfall`, `clear_pane`, `short_wick`, `stone_nerves`, `shallow_cup`, `quickening`, `twin_hounds`, `long_draw`, `lamp_tithe` | `roundels.cjs` |
| All others | `inlays.cjs` |

"Three.js" here means `../Threejs/public/ui`, which is read-only. Add new art through the scripts. [Recipes.md](Recipes.md#icon-or-card-art) explains how to replace a copied card. `Review.txt` in the same folder is the menu test script, not an image list. Keep it there.

## Sound

Every sound is synthesised by the Python scripts in `Tools/Audio` and packed into one large file. Cues that share a name are variations of one sound. `VigilAudio.Director.inl` chooses what plays.

```powershell
python -B Tools\Audio\pack.py
```

**The bank has fixed limits,** and in V19 it was almost full: 318 of 320 cues, 1,150 of 1,152 takes, and 251.5 of 252 MiB. `pack.py` stops when a limit is passed. To raise one, change it there and in `VigilAudio.Bank.inl` (`MaxCues`, `MaxTakes`) together.

`Tools/Audio/Auditions` has recordings of finished sounds, described in the audio guide. Listen to those before designing a new one.

## Nave

`export_nave.mjs` reads the Three.js building and writes `Content/Nave/Data/Nave.vng`. `check_nave.py` tests it, and `.\Tools\Build.ps1 -Task Nave` imports the materials and light maps. The narthex, lamps, dome ring and choice props come from `narthex.mjs`, `lamps.mjs`, `crown.mjs` and `choice.mjs`. The shaders are the `.ush` files beside them.

The three naves share one building. `gilded`, `drowned` and `burning` change its light maps, water and floor.

## Effects

Most effects are drawn by code each frame, not stored as assets. `Content/Effects` holds three materials and one texture page, `T_VigilMatter`, made by `Tools/Effects/atlas.py`. After changing it, run `.\Tools\Build.ps1 -Task Materials`.

Two source files are generated from models. As of 23 December 2026 their generators were still in the staging area, so do not clear those folders:

| Generated file | Generator |
| --- | --- |
| `VigilEffects.Chain.inl`, links for the taut chain | `Saved/Next/Finish/Stone/chain.mjs` |
| `VigilEffects.Snuffer.inl`, the Keeper's reflected snuffer | `Saved/Next/Keeper/Snuffer/echo.py` |

Colour and material rules are in the canon's [07 Look and sound](../../../Game%20idea/07%20Look%20and%20sound.md).

## Rules data

| File | Holds |
| --- | --- |
| `items.json` | Each class's base weapon and the five shared slots, in four grades |
| `refits.json` | Alternate weapons, in four grades |
| `talents.json` | Talents for the first three classes |
| `more_talents.json` | Talents for the other four |

These are read at startup and checked strictly. The game refuses to open a profile if a count, id or field is wrong. [Recipes.md](Recipes.md#item-or-talent) explains how to add one.

## Concept art

| Where | What |
| --- | --- |
| `../../Game idea/Art` | Concept sheets for the arena, classes, enemies, hub, effects and interface, with the prompts that made them |
| `../../Game idea/World references` | The church and the city around 1150 |
| `Art/Portraits` | Finished portraits and reference sets for Ragna, Niketas, Irene and Yusuf |
| `Saved/Next/Review` | Art reviews of recent versions, newest first by version number |

Where words and concept art disagree, words win on size, count and rules. Art wins on mood, material and light.
