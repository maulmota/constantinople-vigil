# The Sounder of the Bosporus

Open [the matched head and lighting study](gallery.html) from the production tools directory. The five generated studies, five model views, eighteen lighting frames and numeric records stay in the [review folder](../../../../Saved/Next/Sounder/Mask/index.html). Both local pages link to those same files.

## What is in the mesh

[look.py](look.py) supplies `dress(r)` and `pilot(r)` to the model generator. It builds seven sets of three material maps and attaches a carved pilot to `head`. The eye ports and side lamp have separate materials. Their colour comes from luminous amber glass. The game reads the open, high ivory pennant and feathered blade as the safe side. The opposite blade shows the width of its striking face.

The neck pivot sits at (0, 2.275, −0.46) m in glTF coordinates. Y points up and Z points forward. The right temple of the pilot carries the single caged brass lens. Three stitches fasten the hood on his left. The lamp, stitched hem, chipped brow, moustache, split beard, waxed folds and hand-cut eye sockets are geometry. There are 17,562 triangles in the head.

| Tile | Pixels per side | Surface detail |
| --- | ---: | --- |
| Hull | 512 | Blackened elm, open grain and dark knots |
| Carving | 768 | Bleached ash, splits and old tool marks |
| Tar | 512 | Pitch, ripples and pooled highlights |
| Sail | 512 | Woven linen and waxed cloth |
| Rivets | 512 | Tarnished brass with green residues in the recesses |
| Ironwork | 512 | Weathered dark iron |
| Glasswork | 192 | Uneven amber glass |

Colour maps are sRGB. Linear ORM holds occlusion, roughness and metallic response. OpenGL tangent normals have positive Y. The Unreal import pipeline handles its own green-channel conversion. The 21 maps in the reviewed export occupy 8,765,162 bytes. The original [generated study pack](../../../../Saved/Next/Sounder/Mask/Reference/index.html) preserves the source prompts and angle records. It guides sculpture and contains no runtime textures.

## Reproducibility

Run the commands from `Builds/Unreal`. The tools resolve `Tools/Foundry/Models/sounder/model.glb` and its JSON companion by default. Before moving a staged model, set `$env:VIGIL_CHECK_STAGED_SOUNDER = '1'` for the current process to inspect `Saved/Next/Sounder/Model/sounder/model.glb`. Keep the [review records](../../../../Saved/Next/Sounder/Mask/casting.json) and [reference shots](../../../../Saved/Next/Sounder/Mask/Reference/shots.json) available.

```powershell
$Python = 'F:\constantinople\.venv\Scripts\python.exe'
$Node = '..\Threejs\node_modules\node\bin\node.exe'
$Queue = '..\Threejs\tools\blender.mjs'
$Mask = 'Tools/Foundry/Sounder/Mask'
& $Python -X utf8 -B "$Mask/audit.py" --check
```

The quick check compares the exported geometry and material digests, camera samples, lighting frame hashes and reference records to the last full audit. A full rebuild generates an isolated head under the review folder. Use the supplied Blender queue for each capture.

```powershell
& $Python -X utf8 -B "$Mask/trial.py"
& $Node $Queue "$Mask/inspect_head.py" -- --size 620 --angles 0 45 -45 90 -90 --label Head
& $Python -X utf8 -B "$Mask/readability.py"
foreach ($Distance in 4,8,12) {
    & $Node $Queue "$Mask/eyes.py" -- --dense --distance $Distance
}
& $Node $Queue "$Mask/nave.py" -- --clip sounder_port --tick 18 --angles 0 --size 900
& $Node $Queue "$Mask/nave.py" -- --clip sounder_starboard --tick 75 --angles 0 --size 900
& $Node $Queue "$Mask/nave.py" -- --clip sounder_port --tick 42 --focus nave --size 1024
& $Node $Queue "$Mask/nave.py" -- --clip idle --tick 56 --angles 24 --size 900
& $Node $Queue "$Mask/nave.py" -- --clip sounder_breaker --tick 84 --angles -25 --size 900
& $Node $Queue "$Mask/nave.py" -- --clip sounder_scull --tick 79 --angles 125 --size 900
& $Python -X utf8 -B "$Mask/audit.py"
& $Python -X utf8 -B "$Mask/gallery.py"
```

[The audit](audit.py) compares the standalone model’s raw embedded images, material bindings, and all head triangle positions, normals, colours and UV coordinates against the complete skinned actor. After it passes, the isolated `Scratch/pilot` export can be discarded. The digest-based check does not require that export.

## How to read the evidence

The game-facing camera uses a settled 5.2 m boom, 56° vertical field of view and an open-ground fighter distance of 4, 8 or 12 m. Each distance is checked at 0° and ±25°. [The signal measurements](readability.py) sample all four opposed gates each 60 Hz tick from the first 0.30 s tell through the contact tick. The 2,088 observations compare the visible heights of the oar tips, blade centres and flag tips, plus the direction of the unfurled pennant relative to its spar.

[Eye visibility](eyes.py) samples 406 poses at three bearings and three distances. It projects each eye triangle and ray tests its centre against the animated actor. The smallest projected eye is about 1.2 square pixels during a stagger at 12 m. The raised blade and open pennant are the primary signals at that range. This check estimates geometric visibility before shading, antialiasing and obstruction by the player.

[The lighting tool](nave.py) uses the original gilded, drowned and burning panoramas with the [shared lighting and lock-on probes](../../Mask/probe.py). These are offline Cycles studies. Their material response, exposure and floor treatment differ from the game. The study omits gameplay water, HUD, camera collision and particles.
