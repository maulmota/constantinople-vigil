# Martim’s long spear

The watch spear measures 2.600 m. I added 400 mm to the straight ash section and moved the forward ferrules, lugs and all three cumulative fittings with the forged blade. The steel edge, butt cap, wood diameter, mesh topology and texture coordinates retain their original measurements.

## Motion

The weapon is rigid. The right hand slides along it. In local glTF metres the right palm is at `HAND`, the butt at −0.860 m and the point at +1.740 m along the shaft. The primary prop has local translation `HAND + AXIS * slip`. Each grade prop takes the same translation once in the actor sampler. The independent shield follows the left hand.

| Motion | Original active samples | Point from moving hero centre | Height |
|---|---:|---|---:|
| First thrust and guarded thrust | 5 each | 2.70 m forward | 1.15 m |
| Second thrust | 5 | 2.80 m forward | 1.15 m |
| Long charge and execution | 7 each | 3.20 m forward | 1.15 m |
| Sweep | 7 | 2.70 m radius from −85° through +85° | 1.05 m |

The active window retains the original clip marks. The simulation supplies footwork, victim radius, recovery timing and any charge release retime separately. The sweep continues physically through recovery. The damage and light trail end at the last active bearing.

The three existing short thrust variants keep their original bend. The new close guard keeps the shield raised. The close charge banks the torso away from the shaft and transports the left elbow to preserve the world-space shield arc. At a frontal surface 53 cm away, both new short attacks have room to withdraw into the hand to a visible 70 cm contact. A 17 cm depth allowance accounts for the full spearhead entering the opponent. The actor sampler handles the final range and aim adjustment, including short carry and the wide talent.

At ease Martim opens his elbow, rests the shaft outside his right hip and feeds 334 mm forward through his hand. This leaves the steel below his face at the initial Mirror angle. The three- and four-person Dawn marks use (−5.15, 3.15) and the smaller parties use (−4.52, 3.91). Both face 1.80 radians.

## Handoff

The actor tools consume `out/martim` over the ordinary Martim kit. The overlay contains the full grip manifest, spear, three tier parts, movement GLB and clip marks. It leaves the base Martim kit intact for the mattock. The UI consumes the new `icon.png`. Rebuild the base Arsenal kit and actor decoded inputs first if working from an empty tools directory.

Run the following from this folder in PowerShell. The scripts resolve the Unreal project root and the Threejs Blender queue in either the private study or the production tools tree.

```powershell
$py = 'F:/constantinople/.venv/Scripts/python.exe'
$env:OPENBLAS_NUM_THREADS = '1'
$project = (Get-Item -LiteralPath .).FullName
while (-not (Test-Path -LiteralPath (Join-Path $project 'Tools/Arsenal/rigio.py'))) {
    $project = Split-Path -Parent $project
    if (-not $project) { throw 'Unreal project not found' }
}
$queue = Join-Path (Split-Path -Parent $project) 'Threejs/tools/blender.mjs'
& $py -B ./spear.py
node $queue ./plates.py -- icon
& $py -B ./verify_spear.py --cloth
& $py -B ./rebuild_test.py
```

For an art check, choose one or more names from `sentry`, `carry`, `reach`, `guard`, `charge`, `sweep` and `rear`. Use the same names for the pose bake and the shared Blender queue.

```powershell
& $py -B ./proof_spear.py sentry sweep
node $queue ./plates.py -- sentry sweep
```

The posed GLBs in `checks` are disposable after rendering. The neutral gallery uses the actual mesh, skeleton and tier attachments. The guard and short charge plates demonstrate axial retraction at the minimum surface distance. Native runtime steering, secondary cloth corrections, face shaders and gameplay lighting are evaluated in the actor and game checks.

## Validation

`verify_spear.py` reads the emitted files. It compares topology, UVs, channel arrays and timing to the donors, tests 36 regular attack ticks, checks 1,920 Hz interpolation and every irregular key midpoint, measures shield and floor gaps, and projects all cumulative tiers through three builds, three aspect ratios, five equipment views and four Dawn crews. The optional cloth pass samples the skinned surfaces against the physical shaft. The actor packet tests apply the real procedural corrections and mesh-edge collision checks.

The full report at `checks/verified.json` includes file digests, frame counts, linear and angular deviations, camera bounds and fabric clearances. The scratch rebuild reproduces all seven binary and manifest outputs. The image is rendered separately in Blender.

## Shield and greave fit

Two overlays are delivered separately from the unchanged spear motion. The actor sampler applies the local left wrist rotations in Fit/martim.json for Martim’s long and close charges and his opening thrust. The shield handle, leather loop and fingers follow the hand. The shape and centre of the spear trajectory remain unchanged. The release SHA for moves.glb is checked before rebuilding the wrist.

The fourteen high-grade greave leaves are in Trim/out/{hero}/mercury_l.glb and mercury_r.glb. Each relief follows the edges of the actual stepped bronze plate. Its entire edge sits 0.256 to 0.564 mm under the metal. The original wing and fasteners, grade slots and joint offsets are unchanged. The plate and boot GLBs regenerated under Trim are comparison donors only.

From this folder, after building the spear files above, regenerate the two overlays and optional comparison plates with these commands.

```powershell
& $py -B ./check_trim.py
& $py -B ./shield_fit.py
& $py -B ./Fit/show.py
node $queue ./plates.py -- fit_charge fit_reach fit_rear
node $queue ./Trim/proof.py
```

The trim comparison in Trim/fit.json checks every generated leaf against its own plate. Fit/review.json records wrist rotation and cloth clearance per clip. In addition, native packet tests at 784 charged and blended poses found zero shield crossings on the six checked fabrics.
