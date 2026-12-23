# Horologist · mask interface

The keeper's small, solemn face sits below the celestial centre, on the front of the open breast. The last hour is a physical tooth caught between his lips. Give him distinct brows, a strong profile and shaped cheeks lit from above, then a second read close up. Chased brass and pale ivory can carry the silhouette. Cobalt enamel, twin sunrise scrolls, darkened seams and restrained wear can reward a close look. Reserve saturated red for attacks and the brightest gold for the sun. No lettering, painted light or opaque black visor.

## Coordinates

Use the existing Tools/Monsters/studio.py Sculpture API. Bind vertices in world metres with +Y up and +Z facing the fighter. His anatomical right is −X. The rig supplies one rigid joint named `mask` at **M = (0, 2.52, .49)**. All your geometry binds to this joint. Do not add sockets, bones, poses, lights or cameras to the combined actor.

Use M as the centre of the back mounting plate at nose height. The following dimensions are offsets from M.

| Region | Limits |
| --- | --- |
| Whole mask, including any rays, curls and ornaments | X ±.199, Y −.207 to +.221, Z −.040 to +.166 |
| Primary face | About .28–.31 m wide, .355–.385 m from chin to brow or fitted cap |
| Mounting contact | My oval receiver radii .121 m on X and .153 m on Y. Its front sits at Z = −.006. Seat a closed or recessed underside against it, ideally from Z = −.020 to +.008. I supply the rear head casting, collar, cheek trunnions outside X ±.20 and the supporting arch. |
| Read points | Please export local offsets for the mouth tooth and the centre between the eyes. I bind the corresponding sockets. |

## Module

Stage the public entry point at **Saved/Next/Hour/Mask/face.py**. It must be importable with that directory on sys.path and no file writes on import. I will call `face.add(r, quick=False)` after registering my materials. Return a dictionary of two 3-vectors of floats in metres relative to M, e.g. `{'eyes':(0,.047,.105),'tooth':(0,-.082,.135)}`. Read M via `r.pivots['mask']`. I will use the returned offsets as is. Quick mode must generate identical geometry without your texture maps. Do not require Blender for the generator. NumPy, SciPy and Pillow are available.

Use my existing materials if convenient. Names and neutral sRGB tints below. Sculpture shade multipliers are linear RGB. For custom maps or tints register up to four extra materials with names prefixed `face_` and texture keys prefixed `face_`. Supply your own deterministic surface generator or necessary original source data in the Mask folder. Use the established (baseColor, ORM, normal) uint8 RGB tuples. Register images before assigning the material that uses them. Channel layout is R occlusion, G roughness, B metallic. Preserve continuous gradients and cut edges under moving light. The native reader accepts glTF tangent-space normals. Do not use transmission, alpha blending, external URI maps or baked specular.

| Existing ID | Tint | Surface |
| --- | --- | --- |
| `brass` | #DFA84F | Brushed aged brass |
| `gold` | #FFD584 | Polished gilding |
| `bronze` | #99683F | Patinated casting |
| `iron` | #443D36 | Darkened recesses |
| `ivory` | #F8E4B7 | Carved warm ivory |
| `enamel` | #244878 | Opaque vitreous blue |
| `glass` | #3678C6 | Faceted cobalt accent |
| `pearl` | #FFF1CB | Subtle luminous ivory for tiny accents |

Aim for 10–16k triangles, with a soft ceiling of 20k if the silhouette needs it. Please keep new embedded maps near 4 MiB or less. Send your component triangle count, measured envelope, returned socket values and any dependencies via the integration lead. The combined model, animation, full-body and head gallery are my responsibility.
