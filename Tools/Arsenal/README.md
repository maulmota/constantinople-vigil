# Vigil armory

The native actor importer reads `out/<hero>/`. This directory contains the source for modeling and fitting the physical gear, tailoring the clothing and baking the animation overrides. Python, Blender and JavaScript run offline. The game uses the native skeletal assets and animation data produced by the actor pipeline.

## Fighters

| Fighter | Source skeleton | Original or new held models | Costume and motion |
| --- | --- | --- | --- |
| Martim | Martim | Ash spear and planked round shield | Watch cloak on the shield shoulder, new at-rest stance and flask |
| Eudokia | Toxotes | Horn bow | Original costume, bow movement, new fittings and flask |
| Thekla | Kandelaptes | Lamp staff | Original costume, new fittings and flask |
| Ragna | Kandelaptes | Bearded axe with two grips | Mail, cropped split wool mantle, fur, gilt clasp, wrapped leggings |
| Niketas | Martim | Curved sabre and buckler | Gilt lamellar, cobalt and pale linen |
| Irene | Toxotes | Hollow bronze mace with clapper and a separate handbell | Ivory robe, wine clavi, gilt cuffs and chest bell |
| Yusuf | Martim | Dragon-headed fire lance with two grips | Peacock tunic, work apron, purse and six glass phials |

The facial overlays and hair are in `../Portraits`. The donor bodies, original weapons and gait sources come from the first Three.js game under `../../../Threejs/public/models`. The inputs are read-only. The original rig names determine which skeleton the overlay must match. All exported GLBs use metres, positive Y up, positive Z forward, positive X towards the fighter's left and XYZW quaternions. Ragna, Niketas and Irene use actor scales of 1.10, 1.01 and 0.97 respectively. New weapons compensate for the actor scale so their lengths stay in metres.

## Build and check

Run these commands from `Builds/Unreal/Tools/Arsenal` in PowerShell. The development environment used Python 3.10.11 with NumPy 1.26.0, SciPy 1.15.3 and Pillow 10.3.0. The source game's Node dependencies provide Meshoptimizer and the existing shared Blender queue. Substitute an equivalent Python environment when needed.

```powershell
$py = 'F:/constantinople/.venv/Scripts/python.exe'
$node = '../../../Threejs/node_modules/node/bin/node.exe'
$env:OPENBLAS_NUM_THREADS = '1'
& $node ../Actors/decode.mjs
& $py -B weapons.py
& $py -B dress.py
& $py -B gear.py
& $py -B motion.py
& $py -B verify.py
```

Each generator also accepts one or more lower-case class identifiers. The dress generator has cuts for `martim`, `varangian`, `spatharios`, `melodos` and `alchemist`. Run the weapons generator before gear so each upgrade inherits its exact attachment. The hand fit in `grasp.json` is already solved. Run `grip_fit.py` only when refitting the donor's hand geometry.

To check for a stale export without touching `out`, run `& $py -B reproduce.py`. This builds into an empty temporary directory, checks the resulting geometry and timing, compares GLB and filter bytes plus JSON data, and removes the temporary directory. Blender icons are generated separately. A different dependency or image codec version can change binary texture encoding.

To refresh native actor imports after the portrait and monster overlays are ready, follow the actor build instructions. The relevant offline commands are `& $node ../Actors/prepare.mjs --all` then `& $node ../Actors/verify.mjs --report`. This step updates staged actor data. The UE import, build and gameplay captures are separate checks.

## Preview clothing, actions and icons

A dress draft can be previewed in `work` without changing released data.

```powershell
& $py -B dress.py --work varangian melodos
& $py -B proof.py varangian ragna-keel keel_splitter 0.21 180 0 --work
& $py -B proof.py melodos irene-guard guard 0.38 13 3 --work
& $node ../../../Threejs/tools/blender.mjs ./studio.py -- inspect ragna-keel.glb irene-guard.glb
```

`proof.py` takes class, label, clip, time in seconds, yaw in degrees and grade from 0 through 3. Optional switches include `--back`, `--noarm`, `--noface` and `--work`. It writes a posed GLB under `checks`. Blender writes a PNG with the same stem. These stills use the exported rig and neutral studio light. Verify actual coloring, camera visibility, grip corrections, cloth intersections and transitions in Unreal. Static proofs do not simulate UE runtime blends or terrain. Discard the temporary GLBs and Blender logs once the stills have been reviewed.

Generate item images from the three original weapons, six new held models and shared flask through the Blender queue.

```powershell
& $node ../../../Threejs/tools/blender.mjs ./studio.py -- martim toxotes kandelaptes varangian spatharios spatharios:secondary melodos melodos:secondary alchemist martim:flask
```

### Compare actors at the same scale

The sheets show [starting equipment](checks/Company.png), [Imperial fittings](checks/Imperial.png) and [rear silhouettes](checks/Silhouettes.png). Each row uses a single orthographic camera. The seven poses stand on the same floor with authored actor scales. The renderer resolves the two shared bow cord nodes, and displays the resting bow shape.

```powershell
& $py -B roster.py Company
& $py -B roster.py Imperial --grade 3
& $py -B roster.py Silhouettes --back
& $node ../../../Threejs/tools/blender.mjs ./studio.py -- roster Company.glb Imperial.glb Silhouettes.glb
```

## Game contracts

- `grips.json` defines the local bone and transform per rigid mesh. The helms, shoulders, wrists, boots, charms and three sets of weapon fittings use independent visibility bones. Six two-bit grades in `FVigilBody.Gear` follow weapon, head, body, hands, feet and charm. A plain or unequipped slot has grade zero. Its visible base is the outfit, original armament and a small clay bead. `atLeast` allows cumulative decoration. Other parts are visible only at their exact grade.
- `primary.glb`, `secondary.glb` and `flask.glb` use a grip at the origin. The local Y axis runs along the handle. `weaponTip` and `weaponBase` are hand-local sockets. Yusuf's `muzzle` matches his nozzle and Irene's `shield` follows her handbell cup. The right-hand weapon and its ornaments disappear during a flask clip. The flask uses its own finger pose. Original bow, spear and shield transforms are read from the donor assets.
- `gripPose` uses fitted finger joint rotations. Ragna's and Yusuf's support hands slide deliberately along the shaft. The joint solver constrains perpendicular error, preserves limb lengths and shares twisting between the forearm and wrist. A fixed three-dimensional distance to the nominal support socket would incorrectly reject the intended axial slide.
- `dress.glb` is skinned to the donor skeleton. `filter.mjs` trims replaced accessories while keeping shoes. The cloth dye uses tile 8 in the clothing atlas only. Irene's ivory silk and all metal trim retain their original hues. Ragna's cloak and the tunics use the inherited eight fold controls, driven from an envelope around the moving legs. There is no runtime cloth simulation in these overlays.
- `clips.glb` and `clips.json` supply named motion overrides and gameplay marks. `choreography.py` defines attack poses and `motion.py` samples them, with additional keys during fast cuts. The action table is `../Combat/Actions.md`. Clip time is in seconds. `contact` is the first active instant, `activeEnd` closes that window and `duration` includes recovery. Charged holds use `loopStart`.
- `verify.py` checks every armory GLB for finite data, weights, joint indices, normals, UVs and attachment compatibility. It also verifies item coverage, action timings, weapon and flask alignment, loop seams and support error at both authored keys and every midpoint before runtime correction. `checks/verification.json` contains the measured results. It uses an authored lip marker on the skull bone. Review mouth contact visually after sculpt changes.

### Interpreting the measurements

| Report key | Sample and meaning |
| --- | --- |
| `pad_to_handle_mm` | Unsigned distance from the closest sampled finger surface to the handle triangles. Each five-number list runs index, middle, ring, little finger and thumb. Tests both hands at rest for new heroes, and the flask hand for every hero. It does not measure pressure or signed penetration. |
| `forearm_to_head_mm` | Minimum distance from the elbow-to-wrist centreline to the head marker in the sip interval. This guards against a mirrored arm solution reaching through the face. |
| `support_half_key_mm` | Perpendicular displacement of the support palm from its shaft halfway between each pair of adjacent animation keys. Native arm IK further reduces this. |
| `support_tilt_deg` | Angular difference between the support palm's fitted handle axis and the shaft, measured at every key and midpoint before runtime correction. |
| `support_wrap_mm` | Grip bounds read from the cylindrical leather triangles between the bevels. The closest edge measurement tracks each finger's median skin sample along the shaft at every key and midpoint. A negative value would mean a finger slid past the usable wrap. |
| `estimated_hem_margin_mm` | Minimum estimated separation between Martim's hose and tunic. Every sixth animation key is checked at comparable angles and heights. The free boundary at the bottom is excluded. |
| `contact_mm` | Hand socket tip coordinates at the first active instant, scaled to world millimetres in source axis order. Gameplay lunges and target displacement are applied by the simulation separately. |

## Provenance

The western fighter's donor mesh derives from the MakeHuman Community MPFB base. The original game's locomotion uses Ian Mason's 100STYLE Dataset under Creative Commons Attribution 4.0. The four combat styles adapt those strides with changed stances, contacts, limb placement, torso bias, steering and carried weapons. These custom attacks, equipment shapes, garment cuts, fittings and material tiles are generated by the source in this directory. Include the dataset attribution, recording source, license links and modification notice from [the source game's credits](../../../Threejs/CREDITS.md) when distributing the adapted animations.
