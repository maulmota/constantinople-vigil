# Vigil · Fighter portraits and head rigs

Open [the comparison viewer](compare.html) directly from this folder. Choose a fighter, then turn the camera with the arrow keys. Click an image for the original. Five matching angles pair the generated studies with the skinned heads and the painted menu portraits. The first column for Thekla and Eudokia shows their models from the first Three.js game. The lower row shows three simultaneous views of one combat pose in Blender. These are offline fit checks, with neutral lighting and no effects from the game.

## Cast

| Fighter | Class and base rig | Scale in Actors | Identifying features |
| --- | --- | ---: | --- |
| [Ragna](../../Art/Portraits/ragna/index.html) | Varangian · kandelaptes | 1.10 | Copper crown, four temple braids, a woven three-strand plait across the mantle, brass left hoop and blue-grey eyes |
| [Niketas](../../Art/Portraits/niketas/index.html) | Spatharios · martim | 1.01 | High cheekbones, broken forelock, compact ringlets, brown eyes and split lower lip |
| [Irene](../../Art/Portraits/irene/index.html) | Melodos · toxotes | 0.97 | Low bun, folded silk wrap, gold band and amethyst, hazel eyes and right cheek mark |
| [Yusuf](../../Art/Portraits/yusuf/index.html) | Alchemist · martim | 1.00 | Overlapping soot-stained flax, grey curls, a dense full beard with a dark central lock and heavy-lidded eyes |
| [Thekla](../../../Threejs/source/kandelaptes/README.md) | Kandelaptes · kandelaptes | 1.00 | Restored cheek mark, softer jaw, crow’s feet and loose silver curls under her original headcloth |
| [Eudokia](../../../Threejs/source/toxotes/README.md) | Toxotes · toxotes | 1.00 | Prominent cheekbones, clearer brown eyes under the red wrap, extra cloth clearance at her right temple and braid, and a closed crown |

Irene’s final robe is ivory with two wine-red stripes. Yusuf’s final wrap replaces his goggles and the beard extends below his chin. Their early portraits and neutral studies remain available as construction references. The current paintings use `menu-current.png` in those galleries. The four lowercase PNGs directly inside `Art/Portraits` feed the interface atlas. Thekla keeps her original menu painting.

Each new fighter has a reviewed custom reference set from the character reference skill on F. The packs contain five neutral head angles, three neutral body views, a style source from the first game, and one or more painted icons. Irene also has a rendered costume reference. Each gallery records the exact input order, generator, prompts, source hashes, review notes and design assumptions. The photographs are synthetic references with approximate camera angles. Only the neutral front and two profiles are projected onto each new face. Thekla’s skin uses her existing `source/kandelaptes/albedo.png`.

## Build the skinned overlays

Run these from `Builds/Unreal` in PowerShell. The local Python environment includes NumPy, SciPy, OpenCV and Pillow with WebP support. Use the original Three.js project’s Node binary.

```powershell
$Python = 'F:\constantinople\.venv\Scripts\python.exe'
$Node = '..\Threejs\node_modules\node\bin\node.exe'
$Fighters = 'ragna','niketas','irene','yusuf','thekla','eudokia'
& $Node 'Tools/Actors/decode.mjs' kandelaptes martim toxotes
& $Python -B -X utf8 'Tools/Portraits/make.py' @Fighters
& $Python -B -X utf8 'Tools/Portraits/verify.py' --draft --motion --samples 33
```

The default build writes below `Tools/Portraits/work`. Use `--plain` for an unadorned sculpt check. The publish command below replaces only the named face inputs to Actors. Finish the Arsenal equipment, outfits and clips before staging the actors.

```powershell
& $Python -B -X utf8 'Tools/Portraits/make.py' @Fighters --publish
& $Python -B -X utf8 'Tools/Portraits/verify.py' --motion --samples 33
& $Node 'Tools/Actors/prepare.mjs' varangian spatharios melodos alchemist kandelaptes toxotes
```

Actor preparation writes offline inputs for the Unreal importer. The runtime uses native cooked assets. Neither Blender nor Python is needed by the game.

The generated `out/<class>/face.glb` files are replacement surfaces sharing the existing skeleton and inverse binds. Their `face.json` files list original materials to suppress. `stats.json` counts the replacement geometry only. Bind positions are in metres, with Y up, positive Z forward and negative X on the fighter’s right. The sculpt and hair scripts work in centimetres. Hair points are measured from eye height.

- `anatomy.py` fits each face, mouth, lids and orbital margins, tapering changes into the neck above the collar.
- `surface.py` shades the skin in the mesh UVs, compensates for grazing projections and bakes 2048-pixel complexion, normal and packed occlusion, roughness and metallic maps. The 512-pixel irises use radial fibres and dark pupils under separate corneas.
- `workshop.py` builds weighted triangle meshes and procedural linen, silk, curl, directional hair and fibre textures. `groom.py` fits the scalp, eyelashes and hair.
- `headwear.py` models the woven plait, wrap, bun, circlet, stone, earring and aged linen. Yusuf’s beard uses a sculpted opaque base plus short locks and selected, refitted components of the original beard.
- `lamplighter.py` registers Thekla’s original source to the new eye opening and mature features. Her new curls retain the original wisp joints. Her original kerchief, cloth tail and tail joints remain in the body.
- `optics.py` changes the optical material of Eudokia’s original cornea and adjusts her headcloth around the right temple and braid. The wrap keeps its original fabric maps, skin weights and three-joint tail. Only head-bound points move. The 48 inverted triangles at the crown collapse into a closed fan. Compare [the original film](checks/Baseline/eudokia_32.png) with [the clearer film](checks/Film/eudokia_32.png).
- `finish.py` gives Ragna and Irene a darker pupil and outer iris ring beneath the same corneal strength as Martim. Short, tapered strands soften Ragna’s copper hairline and disappear with her hair at the barber. Eudokia’s high cheek, jaw, brow and nose follow the menu painting. Her eyelid rims, scarf, skin textures, scar, hair and hands stay in their original positions or UVs. The maximum displacement is 3.45 mm. The packer applies these adjustments once to each fresh build.
- `portrait_gltf.py` packs the replacement meshes and embedded textures. Skin, hands and nails can take complexion swatches. Hair, strands, undercoat and beard use the separate hair swatch. Hair cards use masked alpha. The lashes remain visible at the barber.
- The `*_Lashes` vertex order is shared with the Actors eyelid fitter. The two upper lids occupy [0, 341) and [341, 682), then the lower lids [682, 784) and [784, 886). The final 384 vertices belong to the brows. The ranges start on the fighter’s right.

## Reproduce the fit checks

The [published motion report](checks/published_motion.json) records source and overlay hashes, triangle counts, sampled poses, attachment drift and Ragna’s braid stretch range. Run with Python assertions enabled. Without `--motion` the test needs only decoded body models, exported overlays and menu images. Motion tests also read the Arsenal animation bank and the original Kandelaptes moves. The class-specific hand and nail positions, normals, UVs, indices and weights must be byte-identical to the originals. Grips and weapon sockets are authored separately in Arsenal.

The braid transitions from the head through `neck_01` to `spine_03`. The verifier samples all three woven strands together. The most demanding pose is the sharp left dodge. The braid has no independent collision simulation. Individual hair and fur fibres may cross during extreme twists. The pose checks exclude live input blends, procedural recoil, cloth dynamics and post-import blink corrections.

For Eudokia the verifier also projects 82 scalp vertices and 30 braid-root vertices onto the outer cloth from two fixed directions. The tightest depth margins in the rest pose improved from −0.729 to 2.407 mm at the scalp and −6.738 to 6.554 mm at the braid. Those tests cover the two previously exposed areas. The scarf tail and moving braid use the game’s secondary rig.

Use the shared Blender queue for every visual check. Split large batches into one or two fighters per invocation to leave the queue available to other artists. Conventional camera angles are 0° front, +90° fighter’s right, −90° fighter’s left and 180° rear.

```powershell
$Queue = '..\Threejs\tools\blender.mjs'
$Review = 'Tools/Portraits/review.py'
& $Node $Queue $Review -- thekla eudokia --before --final --label Original --angles 0 45 90 -45 -90 --size 686 --extent .383 --lower .014 --samples 6
& $Node $Queue $Review -- eudokia --before --final --label Baseline --angles 0 32 --size 548 --extent .311 --samples 8
& $Node $Queue $Review -- eudokia --wardrobe --final --label Film --angles 0 32 --size 548 --extent .311 --samples 8
& $Python -B -X utf8 'Tools/Portraits/pose_study.py' @Fighters
foreach ($Hero in $Fighters) {
    & $Node $Queue $Review -- $Hero --wardrobe --final --label Matched --angles 0 45 90 -45 -90 180 --size 686 --extent .383 --lower .014 --samples 6
    & $Node $Queue $Review -- $Hero --pose --final --label Combat --angles -60 28 155 --size 780 --extent .73 --lower .124 --depth .012 --samples 8
}
& $Python -B -X utf8 'Tools/Portraits/verify.py' --motion --samples 33 --plates
```

`--plates` checks that all camera views and portraits are present, non-blank, distinct and correctly sized. It also compares the pupils and adjacent whites in the two fixed front views of Eudokia. The [plate report](checks/plates.json) records median luma in 5 × 5 pixel squares on a scale of 0 to 255. These values describe the Blender renders. The live game uses different lighting, eye reflections and anti-aliasing.

`--final` uses CPU Cycles with denoising. Omit it for an EEVEE check. Use `--shaved` with the wardrobe view to inspect the exposed scalp. Use `--draft` consistently on both pose staging and rendering to inspect an unpublished overlay. Pass `--idle --grade 2` or `--idle --grade 3` to pose staging to check a helmet and other upgraded gear. Each pose stage replaces that fighter’s temporary static snapshot. Regenerate the default pose before updating the comparison viewer.

```powershell
$Reference = 'F:\game-making-skills\skills\create-character-reference\scripts\reference_pack.py'
foreach ($Hero in 'ragna','niketas','irene','yusuf') {
    & $Python -B -X utf8 $Reference verify "Art/Portraits/$Hero"
}
```

The `work` folder is disposable after all checks. Keep `out`, the script sources, the matched camera and combat views, the motion report and the art galleries. The reference packs and comparison viewer are development assets outside the content tree.
