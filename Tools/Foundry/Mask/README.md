# The Bellfounder · Metal and light

[Open the local lighting comparison](../../../Saved/Next/Foundry/Mask/index.html) after generating review frames. The page groups each pose in the gilded, drowned and burning naves. Select a view or use the arrow keys. Each picture opens the original PNG. The viewer reads local files directly.

## What reaches the game

[The casting](../casting.py) calls `cast("patinated")` and `cast("chased")` from [patina.py](patina.py). Each call generates three 1,024 × 1,024 contiguous RGB8 arrays in memory. They wrap horizontally and vertically. The bell carries the pattern at roughly one metre per repeat with V falling as height increases.

| Surface | Tint | Median clean albedo | Median roughness | Oxidised area |
| --- | --- | ---: | ---: | ---: |
| Cast bronze | B48655 | 0.855 | 0.402 | 19.7% |
| Chased gold | FED077 | 0.933 | 0.252 | 2.1% |

The values describe the main casting and gilt bands before vertex shading, wetness and combat effects. The polished mask, lapis, copper and dark recesses use separate tints. A metallic sample below 0.70 counts as oxidised.

- The albedo map is sRGB. Its blue-green colour in the raw channels compensates for the warmer metal tint in the material. Overlapping hammer impressions, pitting and runoff share the same surface coordinates.
- The linear ORM map stores occlusion in red, roughness in green and metallic response in blue. The main tints multiply roughness by 0.60 and metal by 0.83. Exposed metal takes a sharper reflection than the mineral crust.
- The normal map is OpenGL tangent space, positive Y. [Actor preparation](../../Actors/textures.py) converts green once for Unreal. The [surface shader](../../../Source/Vigil/VigilActors.Materials.inl) applies relief strength. Keep the current 0.46 scale for these materials.

The generator uses only NumPy and SciPy for the maps. It reads no images. The model packer embeds the six maps once, shared across eight materials. The emissive surfaces remain independent. The inspection scripts use Pillow, Blender and the existing project files. The game needs none of these tools.

## Art references

The [Bronze Sentinel](../../../../../Game%20idea/Art/Enemies/sheet-bronze-sentinel.png) set the contrast between deep mineral deposits and bright raised borders. The [nave’s dome](../../../../../Game%20idea/World%20references/Nave89.png) suggested an open ring and narrow rays around the face. The [baker’s oven](../../../../../Game%20idea/World%20references/DawnInside.png) informed the dark edges of the hot aperture. These are visual references from the original project.

## Check the materials

Run from `Builds/Unreal` in PowerShell after the Bellfounder model is built. Use `--study` in place of `--model` for a full-texture draft. A quick study without textures cannot pass the pixel comparison.

```powershell
$Python = 'F:\constantinople\.venv\Scripts\python.exe'
$Node = '..\Threejs\node_modules\node\bin\node.exe'
$Queue = '..\Threejs\tools\blender.mjs'
$Probe = 'Tools/Foundry/Mask/probe.py'

& $Python -B -X utf8 'Tools/Foundry/Mask/patina.py'
& $Python -B -X utf8 'Tools/Foundry/Mask/verify.py' --samples --model
```

[verify.py](verify.py) regenerates the material arrays and compares the decoded RGB pixels against the sample PNGs and the textures in the model. It checks each material’s map assignments, normal length, colour and roughness distributions, and the gradients where tiles meet. Run with Python assertions enabled. The JSON report includes each raw map’s SHA-256 digest and the reviewed model digest.

## Check the lighting

[probe.py](probe.py) uses the [original probes](../../../../Threejs/public/textures/lighting) with four lights driven by the colours, relative powers and orientations in [VigilNave.cpp](../../../Source/Vigil/VigilNave.cpp). The turned test casting is a small material sample. The face, bell lip, full actor and combat views are rendered from the exported character. Cycles uses a different reflection and exposure model from Unreal. Game particles, water, character conditions, fog, floor and bloom are absent.

```powershell
& $Node $Queue $Probe -- --focus sample
& $Node $Queue $Probe -- --focus detail --angles -52 32 --size 640
& $Node $Queue $Probe -- --focus actor --clip idle --tick 54 --angles -18 -86 148 --size 900
& $Node $Queue $Probe -- --focus face --angles -18 --size 780
& $Node $Queue $Probe -- --focus lip --angles -25 --size 780
& $Node $Queue $Probe -- --focus combat --size 1024 --samples 8
& $Node $Queue $Probe -- --focus nave --clip idle --tick 54 --angles -10 --size 1024 --samples 12
& $Node $Queue $Probe -- --focus actor --clip foundry_toll --tick 90 --angles -14
& $Node $Queue $Probe -- --focus actor --clip foundry_sweep --tick 60 --angles -25
& $Node $Queue $Probe -- --focus actor --clip foundry_crush --tick 75 --angles 38
& $Node $Queue $Probe -- --focus combat --clip foundry_echo --tick 72 --angles 25 --size 1024
& $Node $Queue 'Tools/Foundry/Mask/apertures.py' -- --dense
& $Python -B -X utf8 'Tools/Foundry/Mask/gallery.py'
```

For a temporary model, pass `--study` after the queue separator to the probe and eye checks. The files then carry a `study-` prefix. Pass the same flag to `gallery.py` to assemble a draft page. The combat view uses a settled boss lock at a four-metre player distance, a 5.2-metre camera boom and a 56° vertical field of view, following [VigilCamera.cpp](../../../Source/Vigil/VigilCamera.cpp). Positive camera angles look from the figure’s right. Orthographic actor views include the full extent of the animated weapon.

The nave view uses the same combat camera with the original HDR panorama visible behind the actor. Its temporary floor receives contact shadows. The room is a lighting reference, so its perspective and ground reflections differ from the in-game architecture.

[apertures.py](apertures.py) projects the two molten eye surfaces at 1,920 × 1,080 and casts a ray to the centre of each triangle in the evaluated skinned mesh. It estimates their visible projected area, including occlusion by the limbs and moving hammer. Dense mode checks every 60 Hz tick from 400 ms before each strike to 100 ms after contact. This measures geometric visibility from three camera bearings. It does not predict bloom, subpixel filtering, other enemies or obstruction by the player.

All test maps, reports and generated comparison pages go under `Saved/Next/Foundry/Mask`. The gallery links to the original local references and checks that every lighting trio is complete. Removing that folder leaves the source generator and embedded game materials intact.
