# Illuminated arms

[Open the local material gallery](gallery.html) to compare the actual fitted book, each side of the two primary weapons, and curved material samples under all three lighting setups. The larger PNGs and test reports live in [the review folder](../../../../Saved/Next/Armaments/Illumination/index.html).

## Artwork

Thekla’s left page shows a striped sail crossing between two harbour towers under a crescent moon. The Greek text describes the city’s vigil. On the right, five pieces of glass surround a lamp, echoing her perfect ward. Martim’s mattock carries ΙΣΧΥΣ, meaning strength. Eudokia’s stock carries paired swallows on a field of lapis. The art and verses are original designs for Vigil.

[The generator](atlas.py) draws vector contours and sets the Greek inscriptions in the installed Palatino Linotype family. A four-times stencil drives colour, metal, roughness, height and emitted light together. The procedurally generated surfaces include pounced vellum, polished leaf, green oxidation, hammer blows and olive grain bending past knots. No font file ships in the game.

## Four maps shared by all three kits

The four maps are RGB8 PNG files. glTF indexes the top-left corner. [The binding record](atlas.json) lists the complete bounds, inset coordinates and SHA-256 digests. Each region has five extruded pixels on all four sides. Apply the UV interval from the centre of the first usable texel to the centre of the last one.

| Region | Pixel extent, ending before the last pair | Physical use |
| --- | --- | --- |
| folio_left | 0, 0 → 512, 512 | Harbour page, 196 × 270 mm |
| folio_right | 512, 0 → 1024, 512 | Five rays, 196 × 270 mm |
| cover | 0, 512 → 512, 1024 | Outer boards, 195.6 × 270 mm |
| stock_inlay | 512, 512 → 1024, 640 | Swallows, 210 × 44 mm |
| mattock_inlay | 512, 640 → 1024, 768 | Vine and inscription, 118 × 30 mm |
| hammered_steel | 512, 768 → 1024, 896 | Adze and pick |
| olive_wood | 512, 896 → 1024, 1024 | U runs along the haft and stock |

Use [albedo](albedo.png) and [emission](emissive.png) as sRGB. The [ORM texture](orm.png) is linear and packs ambient occlusion, roughness and metallic response. The [normal map](normal.png) uses OpenGL tangent space with positive Y. The Unreal actor importer converts the green channel. Use a white base, metallic and roughness multipliers of 1, normal scale 0.70 and a white emissive factor of 0.65. The material name is `Vigil Illumination`.

## Verification

Run from `Builds/Unreal` with assertions enabled and the project’s NumPy, SciPy and Pillow environment. During development set `$Kits` to `Saved/Next/Armaments/Arsenal/out` to check staged meshes. The first two commands are read-only. To deliberately rebuild the maps use `atlas.py` without check flags. Regenerate the equipment GLBs after any change to the maps.

```powershell
$Python = 'F:\constantinople\.venv\Scripts\python.exe'
$Node = '..\Threejs\node_modules\node\bin\node.exe'
$Queue = '..\Threejs\tools\blender.mjs'
$Workshop = 'Tools/Arsenal/Armaments/Illumination'
$Kits = 'Tools/Arsenal/out'

& $Python -B -X utf8 "$Workshop/atlas.py" --check
& $Python -B -X utf8 "$Workshop/atlas.py" --rebake-check
& $Python -B -X utf8 "$Workshop/bindings.py" --folder $Kits
& $Python -B -X utf8 "$Workshop/folios.py" --root $Kits --step .5
& $Python -B -X utf8 "$Workshop/hinges.py" --root $Kits --bind
& $Python -B -X utf8 "$Workshop/hinges.py" --root $Kits
```

[bindings.py](bindings.py) confirms each GLB references the original PNG bytes in the right channel. The test checks UV bounds, winding and reading order on both engraved sides. An orthographic ray grid detects geometry passing through an inscription on its primary part.

[folios.py](folios.py) assembles all fitted parts in their neutral positions. It checks the reader’s view of both leaves and the outside of each board. At half-millimetre spacing it tests 318,720 manuscript points inside a 15 mm margin. The handles and corner fasteners intentionally cover parts of the gilt borders. The two central stones must remain visible.

[hinges.py](hinges.py) checks the bind with `--bind`, then the animation channels without it. It samples local attachment transforms at 60 Hz, tracking pane-to-board clearance, opening angles and separation from the centre line. It is a conservative mechanical test of the leaves. Hand placement, hit timing and final player-camera visibility need the full character rig.

## Blender views

Use the shared queue from the same working directory. The two mesh scripts read assembled GLBs. The material sample scene builds a curved page and four test mounts. All renders use Cycles with the original Vigil panoramas.

```powershell
& $Node $Queue "$Workshop/light.py" -- --states gilded drowned burning --width 1600
& $Node $Queue "$Workshop/detail.py" -- --state gilded --root $Kits
& $Node $Queue "$Workshop/book.py" -- --state gilded --root $Kits
& $Python -B -X utf8 "$Workshop/gallery.py" --root $Kits
```

[The gallery generator](gallery.py) checks local links from each destination and compares the captured book’s mesh hashes to the visibility study. It shows animated clearance figures only when their motion record matches the current clip file. The offline lights approximate Unreal and exclude HUD, combat effects and player occlusion.
