# The nave

The Unreal client builds the room from five indexed triangle batches and three
editable materials. All dimensions begin in the original game's metres. A point
at `(x, y, z)` becomes `(100z, -100x, 100y)` in Unreal centimetres. The floor,
reflections and water all use this transform. Combat and collision remain in
`VigilArena`. The renderer never corrects or moves an actor.

## Rebuild the source assets

Start in the Unreal project directory. The exporter reads the first Three.js
project, including its installed Node and tsx, without altering its files.

```powershell
Push-Location ../Threejs
try {
    & ./node_modules/node/bin/node.exe --import tsx ../Unreal/Tools/Nave/export_nave.mjs
} finally {
    Pop-Location
}
python -B Tools/Nave/check_nave.py
```

The offline checker needs Python 3 and the Windows SDK's DXC shader compiler.
It checks every index, tangent frame, lamp centre and choice prop, including
the camera's full lateral travel at 1920 × 1080. The four HLSL expressions
are compiled in isolation. Unreal's shader log provides the definitive check
of the material graphs and shader permutations.

After building VigilEditor for UE 5.9, use `./Tools/Build.ps1 -Task Materials`
in the project's editor queue to import both the nave and effects. To import
only the nave, the equivalent standalone editor command is below. UE 5.9 needs
a renderer to compile the graphs, including for an offscreen import.

```powershell
$project = (Resolve-Path ./Vigil.uproject).Path
$import = (Resolve-Path ./Tools/Nave/import_nave.py).Path
& F:/UE_5.9/Engine/Binaries/Win64/UnrealEditor-Cmd.exe $project -run=pythonscript "-script=$import" -AllowCommandletRendering -RenderOffscreen -unattended -nop4 -nosplash -stdout
```

Expect `VIGIL_NAVE_IMPORTED` on success. Each asset records its content digest
as `VigilNaveSource`. Run `python -B Tools/Nave/check_nave.py --assets` to
verify all eleven editor packages before cooking. Repeated imports skip
unchanged assets. Set
`VIGIL_NAVE_FORCE=1` when a previously imported graph needs to be rebuilt
despite matching source bytes. Each shader is embedded in a material during
import. The packaged game needs the cooked `/Game/Nave` assets and the staged
`Nave/Data/Nave.vng` file. No JavaScript or Python runs in the game.

The headless `FVigilNave::Check` in the Vigil test suite reads all five
batches back through the game loader. It checks the lamps and dome height,
tide duration, light shaft clearance, the start and end of fire damage, pauses, wake damping,
the Empress split and the dry space inside the piers and columns. Use the
visual checks below to confirm the final lighting and reflection captures.

## Geometry and materials

The export takes the arcades, shadow shutters, sanctuary, mosaics, dome and
polycandela directly from `src/render/nave/masonry.ts`. At the eastern arch,
the exporter cuts the outer shell back to the smaller vault. The new vine
frieze follows the apse, leaving all sixteen petals of the old blossom in
view. The exporter checks these sight lines from six positions. The original
star at the crown sits in an interlaced stone and gilt setting. Each of its forty
ribs ends in a relief leaf. The setting belongs to the same batch as the
dome so that the eclipse replaces both. The narthex reuses the back of the
Imperial Doors and adds its own three bays, lamps and tables. The cut between
Watches reveals a beater and lashed oak semantron on the left and a pierced
bronze lamp with ruby glass on the right. Both are hidden in combat.

The little-endian binary begins with `NVG2` and a 32-bit batch count. Each
batch starts with three 32-bit integers for its zero-based ID, vertex count
and index count. Its vertex data is followed by local 32-bit triangle indices.

| Offset | Width | Vertex data |
| --- | --- | --- |
| 0 | 12 | XYZ in centimetres as three floats |
| 12 | 4 | Signed normal XYZ and bitangent flip |
| 16 | 4 | Signed tangent XYZ and one-byte finish ID |
| 20 | 8 | Original UV as two floats |
| 28 | 4 | Linear RGB and gain above 1.0 in 1/255 steps |

The material reads the finish ID and gain in UV1. IDs 7 through 18 address
the twenty wicks in each of the twelve rings, in lamp mask order. Five
openwork braces link each metal rim to its hub above a garnet drop. The five
PNG maps use linear mask sampling. The state-specific HDR cubemaps provide
indirect illumination. The preview hall uses the warm probe for all three
states while light beneath the door follows the selected night.

The player and enemy meshes receive both lighting channels 0 and 1. Channel
0 lights the building. Channel 1 carries the camera fill and edge light,
including a cooler edge over black water. In the preview hall a soft 10.8 cd
spotlight points from camera height to the fighter's face. Its cone fades
across the chest and does not light the cast doors.

## Visual checks

For the six fixed cameras, pass the directory containing the six ordered
PNGs to `python -B Tools/Nave/compare_views.py <directory>`. This optional
read-only comparison uses NumPy and OpenCV to report RGB medians, luminance
percentiles, clipping and camera alignment against the original WebGPU
captures. The original includes a crowd. Treat the measurements as visual
review aids. To compare two Unreal builds at the same angles, add
`--reference Saved/Proof/<earlier-run>`.

* Gilded should show narrow clerestory rays and dust, polished white slabs,
  four darker green bands at Z = ±5 and ±15 metres, and distinct lamps.
  Extinguishing a lamp switches off its point light and the glow around
  each wick. Its five-metre patch of warm light on the marble follows the
  same mask as the stamina bonus. Gold tesserae dim as fewer lamps remain.
* Drowned raises the surface to 9 cm, then eases up to 22 cm and back down
  over 1.2 seconds per tide change. The same `RenderedSurfaceCm()` value
  places the planar reflector and effect signs.
  A 240 × 320 grid advances at 30 Hz during flooded combat. Solid plinths
  block the waves. Footfalls, dodges, impacts, spawns and deaths change the
  normal of the reflected image without moving the combat plane.
* Burning opens the dome to the eclipse, changes the probes, adds gold
  seepage and ember rain, and ignites only the currently damaging river.
  The early warning belongs to `FVigilEffects`.
* During the Empress split, screen-space reflections turn off. Only the real
  queen is visible to the planar camera. Check this at each quality level.
  The reflection resolution is 25%, 35%, 50% or 100% of the main view.
* In the fighter preview a hero stands at UE (3050, 0, 0). The camera faces
  the doors from X = 3404. The mirror inspection moves to X = 3214 and
  adjusts for eye height. In the choice cut, the physical prop centres
  should appear near 18% and 63% of screen width and 26% of height at 16:9.
