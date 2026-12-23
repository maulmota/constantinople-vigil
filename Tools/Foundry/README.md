# The Bellfounder

An original enemy made from a bell that split as it cooled. The metal is hollow. A weighted tongue hangs inside the sound bow and a second clapper is held in the right hand. The two move independently. A cut through the shell reveals a second, lit casting. The arcade, palm leaves and gold laurel around the shoulder borrow their proportions from the city's nave. The votive mask is carved around two fire ports, a seven-reed beard and a pierced sun wheel. The silhouette, stance and hinged arms were invented for the arena.

## Assets

[The GLB](Models/bellfounder/model.glb) and its [manifest](Models/bellfounder/model.json) are native actor import inputs. Source axes are metres, Y up, Z forward. The figure's right is negative X. The bind measures 4.12 m to the longest ray. The lower lip has a 1.10 m radius at a neutral height of 1.30 m. The external clapper has a working radius of 315 mm, centred 1.81 m from the gripping hand.

- [The framework](casting.py) extends the project's [Sculpture writer](../Monsters/studio.py). Each exposed mechanical member is rigidly weighted to its hinge.
- [Bell](bell.py), [face](visage.py), [body](apparatus.py) and [hammer](mallet.py) contain the original 3D geometry. [The patina generator](Mask/patina.py) creates two sets of tileable albedo, ORM and normal maps. All six images are embedded in the GLB.
- [The pose score](motion.py) and [rig solver](rig.py) bake twelve clips at 60 Hz. Each arm uses a two-link solve with a continuous path through reachable elbow positions. The planted ankles cancel authored travel at 2.2 m/s. The supporting knee folds backwards under load.
- [Measurements](measurements.json) record sampled contact, grip, rotation, continuity and ground errors. [The geometry reader](inspection.py) reads the GLB independently of the generator.

## Contact conventions

| Mark | In the performance |
| --- | --- |
| First toll at 1.50 s | The weight touches the right face of the tilted lip. The grip yields as the casting swings back. The last key matches the start of the echo. |
| Echo at 1.35 s | The open side lifts, exposing the crack. If uninterrupted the hammer answers a second time. |
| Sweep from 1.00 to 1.35 s | The outer surface crosses 120 degrees from −105° to +15° at a horizontal radius of 4.40 m. The foot positions stay fixed. |
| Crush at 1.25 s | The raised clapper reaches the paving 3.35 m forward. It rebounds 43 mm as the arms and frame absorb the impact. |

Use the sockets in the manifest. The centre of the moving lip is `rim`. The outer points `rimFront` and `rimRight` define its plane. The defect, glowing interior and internal tongue use `crack`, `furnace` and `clapper`. The external hammer's centre is `mallet_head`. Its axial endpoint is `weaponTip`. Use `strike` for contact. This socket sits on a rotating radial joint so that interpolation follows the surface of the weight.

The gameplay sphere describes the nominal striking volume. At the two tolls the recessed face of the ornament sits up to 7.4 mm behind that volume. The nearest measured lip surface is within 0.41 mm. The raised rim bevel and the shorter decorative ribs can extend a few millimetres beyond the nominal profile. The bracer clearance test uses a turned envelope outside the palm. Finger pads sit up to 5.2 mm inside the cylindrical wrap to give a visibly closed grip. The tests sample time at keys and adjacent midpoints. They do not model continuous contact, native hit-stop or terrain.

## Rebuild and inspect

From this folder use an existing Python with NumPy, SciPy and Pillow. Blender runs through the original shared queue.

```powershell
$py = 'F:/constantinople/.venv/Scripts/python.exe'
$node = '../../../Threejs/node_modules/node/bin/node.exe'
$env:OPENBLAS_NUM_THREADS = '1'
& $py -B verify.py --rebuild
& $py -B foundry.py
& $node ../../../Threejs/tools/blender.mjs ./proof.py -- --draft --revision StudyFrames front:0:4:body:idle:0 strike:-4:6:strike:foundry_toll:1.50
```

The first command after setup verifies the release inputs and reproduces both files in a private temporary directory. The next builds a study under `Saved/Next/Foundry/Study`. The final command renders the study. A custom view takes the output label, azimuth, elevation, framing name, clip and time in seconds. For a deliberate replacement after approval, use the following commands.

```powershell
& $py -B foundry.py --publish
& $py -B verify.py --report
& $node ../../../Threejs/tools/blender.mjs ./proof.py -- body head detail combat --revision Review --size 1024
& $py -B gallery.py
```

The [offline gallery](../../Saved/Next/Foundry/Review/index.html) opens 47 individual 1024-pixel Blender studies. It includes 22 neutral orthographic views, construction details, gait, stage changes and combat. The companion [index](../../Saved/Next/Foundry/Review/index.json) includes camera data, source and image hashes, and measured bone positions. All shots come directly from the exported mesh. They are separate from Unreal gameplay captures. [Lighting studies](../../Saved/Next/Foundry/Mask/index.html) use the project nave probes.

The local source references were the bronze sentinel material study, the nave dome and the western light studies in the original design folder. The Bellfounder represents a fictitious arena monster. The F-drive character study workflow informed the turnarounds, angle controls and pose review. No source photographs were mapped onto this creature.
