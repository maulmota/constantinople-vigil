# The Pilgrim

The narthex practice figure is built around an oiled cedar spar with a bronze pivot on a weighted stone foot. A stitched linen hood, straw bundles, tied sleeves, oxhide harness and split pennon move independently. The leather striking drum carries a gilded cross with four flared arms, a ring of sun rays and a dark centre. The scratches, faded paint, compressed hide and raised leaf share the same coordinates across colour, normal, roughness and metal maps.

One brushstroke of madder forms a target on the hood. The ring follows an unbroken panel of coarse linen with a single UV seam under the back lacing. Three tears share coordinates with depressions in the packed straw, and the broken warp ends project from those cuts.

The source faces +Z with +Y up, in metres. At rest the top of the straw crest is 1.822 m above the pavement. The iron rim reaches 0.403 m from the centre, inside the 0.43 m collision radius. The strike socket tracks the depression at the middle of the painted drum. It starts 1.27 m above the floor and 0.282 m in front of the axis. The foot sockets stay on the floor.

## Motion

The native actor selects the closest of four impact directions using the hit event and the post's facing. The front clips start with the player at positive Z. The leather pad compresses, the cedar pivots in the foot and the limbs, cloth and hood lag the spring. The idle has a slight draft in the tassels. Stagger ends with a timed recovery. Pin holds the bent pose while the fighter winds up for an execution.

| Rule action | Keys at 60 Hz, in ticks | Peak front displacement |
| --- | ---: | ---: |
| Light hit | 11 | 4.74 cm |
| Heavy hit | 20 | 11.13 cm |
| Stagger | 192 | 15.25 cm |
| Pin | 8 | Held |
| Execution impact | 20 | 17.96 cm |

These values measure the unblended motion clips. Gameplay applies hitstop and blends from the previous pose. The nineteen authored joints and the native origin share one skeletal mesh. The three prepared levels contain 81,692, 39,651 and 19,547 triangles.

## Defence practice

The same figure carries a hinged training arm during the guard drill. The ordinary striking post keeps the branch folded out of sight. Only the defence idle uses `post_ready`. An interruption restores the stored scale of `drill_mount` immediately after blending so the arm disappears even during hitstop.

The pivot sits 1.15 m above the floor and the padded end reaches 2.55 m. The ivory sweep crosses 110 degrees in nine active ticks, starting after a 72-tick warning. The raised red sleeve warns of an overhead drop after 84 ticks. It contacts on one tick. The `drillAxle` and `drillTip` sockets follow the same joints as the pad.

## Reproduce the art and proof

Run from the Unreal project root. The shared Python environment needs NumPy, SciPy and Pillow. The generator reuses the sculpture exporter in Tools\Monsters. It writes only to Post\Models\practice_post. The Blender queue renders the exported mesh and embedded actions to Post\Proof.

~~~powershell
$Node = '..\Threejs\node_modules\node\bin\node.exe'
$Python = 'F:\constantinople\.venv\Scripts\python.exe'
& $Python -B Tools\Actors\Post\carve.py
& $Node ..\Threejs\tools\blender.mjs Tools\Actors\Post\proof.py -- stance target rear recoil
& $Node ..\Threejs\tools\blender.mjs Tools\Actors\Post\proof.py -- drill-rest drill-park drill-hinge drill-rail drill-ivory drill-guard drill-red drill-drop drill-fold
& $Node ..\Threejs\tools\blender.mjs Tools\Actors\Post\proof.py -- drill-arc-in drill-arc-mid drill-arc-out drill-camera-park drill-camera-ivory drill-camera-guard drill-camera-red drill-camera-drop
& $Node Tools\Actors\prepare.mjs practice_post
& $Node Tools\Actors\verify.mjs practice_post
~~~

The independent verifier decodes the prepared motion bank. It checks 997 tick samples for direction, impact strength, arm delay, footing and return to rest. It also checks ten active arm contacts and 54 poses with the drill hidden. The two reduced meshes are compared with the original over 42 silhouette views. The native commandlet checks the imported target position, pinned pose, drill timing, moving tip and stationary base during all sixteen reactions.

The standard [fighter import procedure](../README.md) supports a selective import with the following command. It uses the existing actor master materials.

~~~powershell
& .\Tools\Build.ps1 -Task Actors -Actors practice_post
& .\Tools\Build.ps1 -Task CheckActors
~~~

The Blender views show the exported art under studio lighting. The live game supplies the floor contact shading, dust, straw fragments and impact sound.

[Stance](Proof/stance.png) · [Target detail](Proof/target.png) · [Back lacing](Proof/rear.png) · [Heavy hit](Proof/recoil.png)
