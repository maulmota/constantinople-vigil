# Two Tanks

The reversible cock fits the existing bronze siphon. The faceted fire flask has five ribs and a three-tongued key. The swollen brine vessel has twisting wires and a round key with a water drop. Both tanks remain visible. A raised key, the bright bands and the cap light distinguish the selection at either end. These are two rigid lever poses. The effects layer can mark the instant of change.

## Integration

Treat `out/alchemist/grips.json` as additions to the original rig. Merge the three prop records and their two nested socket records separately. The primary remains the parent with its original hand lock and muzzle. Enable `two_tanks` when the boon is owned and the primary is visible. Show exactly one of `tank_fire` and `tank_brine` according to the brine flag. Scale is inherited from the original socket. Do not add a gear-tier condition.

The bridge mounts .714 m ahead of the dominant palm, rolled 4° about the barrel axis. In bridge-local metres `tankFire` sits at (+.103, 0, +.073) and `tankBrine` at (−.103, 0, +.073). The pivot sits at (0, +.032, +.103). The material `Vigil Buckles` is shared with the existing kit. `Vigil Siphon Signal` contains both charge swatches, with separate UV ranges on the acting tap.

## Reproduction

Run from this folder using the project Python environment. All generated files remain local. The assembly test imports only the existing alchemist's source rig and armor.

~~~powershell
$env:OPENBLAS_NUM_THREADS = '1'
python -B siphon_tanks.py
python -B measure_tanks.py
python -B show_tanks.py pump crowned shoot behind
~~~

Use the shared Blender queue at `Builds/Threejs/tools/blender.mjs` with `glass_plate.py` as its script and these arguments.

~~~text
-- pump:turn:gilded pump:sight:gilded crowned:back:drowned crowned:front:burning shoot behind
~~~

The two views of each pose show the fire setting on the left and brine on the right. `checks/fit.json` records the three file digests, minimum floor clearance and the 60 Hz body-edge test. This checks the 60 authored motions with the lance active. It samples the actual armor vertices, dress, face and each grade of worn kit. It does not test arbitrary animation blends or terrain. The flask replaces the whole assembly while drinking. Native camera and visibility checks are separate.

The default and alternate key meshes contain 1,840 and 1,736 triangles, respectively. The pair of reservoirs adds 5,206. Only 7,046 or 6,942 of the 8,782 triangles need to show in any one pose.
