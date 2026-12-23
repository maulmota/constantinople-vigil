# Sounder of the Bosporus

The Sounder is a saltwood pilot fixed to a stepped galley. Brass clinch nails hold the ash blades together. The three gauge marks on each blade remain legible across the nave. The safe side alone presents a full ivory pennant and a raised, feathered blade. Its opposite drives the pressure wave. The pilot plants the falling tip for the entire active window.

The model and manifest are in [sounder](../../Models/sounder). The [52-view gallery](../../../../Saved/Next/Sounder/Proof/Review/index.html) records a complete body and head turnaround, detailed fittings, and action poses. The illuminated pilot and surface maps come from [the mask workshop](../Mask/look.py). The [verification report](measurements.json) identifies the exact GLB and its timings.

## Model contract

Metres, +Y up, +Z forward. The pilot’s right is negative X. Each oar measures 3.05 m with 2.35 m outboard. The two locks stay 1.65 m apart and stand 1.04 m above the floor during attacks. A nested wrist solve keeps the four fingers and thumb around each grip, which sits 0.535 m inboard. The hand positions are solved at 60 Hz. Raw interpolation can deviate by 1.251 mm halfway between keys. The actor layer can seat the palms on the grip sockets during blending.

| Clip | First contact | Active | Recovery | Motion |
| --- | --- | --- | --- | --- |
| sounder_port | 1.25 s | 0.15 s | 0.10 s | Safe on +X. The −X blade plants |
| sounder_starboard | 1.25 s | 0.15 s | 0.10 s | Safe on −X. The +X blade plants |
| sounder_port_end and sounder_starboard_end | 1.25 s | 0.15 s | 1.60 s | Opposite signal after the first stroke, then both oars dip |
| sounder_breaker | 1.40 s | 0.15 s | 1.20 s | Both tips plant at once |
| sounder_scull | 1.05 s | 0.50 s | 1.20 s | Both blades sweep through 135° at 0.42 m above the floor |

The first gate transitions directly to the opposite ending clip. The pose matches exactly on every joint. The two touches are at ±2.60 m on X and 1.3159027247 m on Z. Each scull rotates uniformly from 15° to 150° about its own lock. The walk drive cancels the 2.4 m/s forward travel from ticks 11 through 67. The cast runner under the hull remains grounded even when the boat pitches.

The attachment points head, chest, keel and bow are shared. Use R and L suffixes on hand, grip, lock, blade, top, ridge, heel and vane. The blade point is the distal water contact, top and ridge follow the upper edge, heel the lower edge. Vane follows the tip of the signal yard.

## Rebuild and check

Run from this model directory. The builder uses the existing monster mesh writer and armory reader in the project tools. It has no Unreal runtime dependencies. The default build writes to the adjacent proof folder. Only the stage switch replaces the actor source files in the shared Models folder.

```powershell
$py = 'F:/constantinople/.venv/Scripts/python.exe'
$node = '../../../../../Threejs/node_modules/node/bin/node.exe'
$env:OPENBLAS_NUM_THREADS = '1'
& $py -B sounder.py --stage
& $py -B verify.py --report --rebuild
& $node ../../../../../Threejs/tools/blender.mjs ./proof.py -- combat body head detail --revision Review --size 1024
& $py -B gallery.py
```

The verifier independently reads the finished GLB, checks its 21 embedded maps, measures both blade profiles, evaluates 3,248 key and half-key poses, checks the floor and the travel of both grips, and compares a fresh export byte by byte. The Blender gallery checks the imported bones against the GLB again. The three gameplay lighting states, native animation blend and fight camera require separate game checks.
