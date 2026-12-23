# The Host

The enemy simulation lives in [VigilEnemies.cpp](../../Source/Vigil/VigilEnemies.cpp).
[VigilMonsters.cpp](../../Source/Vigil/VigilMonsters.cpp) gives each fighter its
movement, cost, health, poise and attack timings. A move's selection range,
physical reach and displacement are independent. Times in that file use
milliseconds. The authoritative simulation converts each window to 60 Hz ticks.

## Encounter cues

| Encounter | Read | Counter |
| --- | --- | --- |
| Lamp Moth | Drifts to a lit lamp, drinks it dark, then shelters other enemies within seven metres. | Interrupt the drink or kill the moth to restore its lamp. |
| Marble Mourner | Freezes in a clear line of sight. The nearby slowing aura persists while frozen. | Keep it in view. A heavy blow during petrification inflicts double stagger. |
| Watch 3 · Chain-Warden | Alternating sweeps, line slam and a hook that leads a second cast. At half health he sets his chain and floods the nave. | Strike the taut four-metre chain to earn a four-second stagger. Direct body damage strains the same anchor once. |
| Watch 3 · [Bellfounder](Bellfounder.md), optional | Three lit lanes ring twice. The mallet crosses from his right shoulder. | Walk between the lanes. Strike the bright rim within 1.35 seconds to silence the echo. Stand on his left to avoid the mallet. |
| Watch 6 · Porphyry Empress | Columns remain solid for twelve seconds. Gold veins stop at cover. At half health the split clears old marks and seeking locks, and all three queens share the same pose. | Read the floor reflection, then apply a fresh mark. Killing the true queen dismisses both doubles. |
| Watch 9 · Quadriga | The seals on four bronze bridles correspond to attacks. An unbroken team and its car span 7.10 metres. | Bait a charge into a pier or column for a 3.7-second stagger. Strike the axle for extra poise damage or focus a particular bridle to disable its attack. |
| Watch 12 · Echo | A dark-glass counterpart wields each player's weapon and uses that player's acquired boons. | Perfect guard opens a reflection to a counter. Bait its dodge and punish the landing, or use a charged heavy against its short guard. |

### Quadriga contacts

The physical team uses projected sections for the lower bridles, torso, car and
wheels. High shots and strikes during knockdown can reach the four muzzles.
Relative sweeps account for the moving target. A candidate contact becomes
damage only after the combat resolver selects the victim. The axle takes less
health damage and up to twice the stagger. Against a bridle, direct damage gains
13 percent or 22 percent for heavy strikes.

| Branch | Seal | Action lost |
| --- | --- | --- |
| `head0` | Flame | Furnace |
| `head1` | Sound waves | Scream |
| `head2` | Horseshoe | Rear kick |
| `head3` | Fangs | Bite |

The horse carrying the matching seal leads the mouth movement. Each poll turns
independently. Its lower jaw rotates about a local hinge inside the cheek,
keeping the skin over the long jaw connected until the corner of the mouth.
The strongest opening measures 9.37 degrees during Scream.

At 50, 33 and 17 percent health the team must have lost at least one, two and
three heads respectively. A threshold blow aimed at a live head wins. Otherwise
the neck carrying the most accumulated damage breaks. Sustained focus in the
second phase can earn an earlier break. Losing a matching neck interrupts its
attack. The surviving animal sheds the car, moves faster, and can still bite and
bolt. The four possible single-survivor masks are 7, 11, 13 and 14.

The server resolves the same sections against nearby walls, columns and combatants.
After a planted execution forces the team to move, it checks the wheels and
exposed tail against the columns again. A scraping wheel can correct the team's
position. A frontal impact against structural cover earns the stagger.

### Echo

An Echo prefers its original opponent while they are alive and retains a committed
attack if that opponent falls. Each of the seven kits has its own tell windows,
main attack and ultimate. Echoes use the original hero rigs and held equipment.

Physical strikes read their contact geometry from the hero's corresponding weapon
or skill. During a short step the figure advances and the warning shrinks by the
same distance, so the tip stays at the predicted reach. The feet plant before
the last forty percent of the preparation. A lunge then travels during contact.
This distinction also keeps an archer's bow shove at its measured 1.70 metres.

Wildfire reaches nine metres over 40 degrees, or 64 degrees with Sun Fountain.
The warning, flame fan and damage use that opening. As with the player's siphon,
the centre of a target must be in the cone at a pulse, once every twelve ticks.
An Echo can land only one damaging contact per target per cast. A roll between
pulses can leave the flame without a hit the instant immunity wears off.

* Ember Step leaves hostile fire behind a mirrored dodge. Lit Edge burns on heavy
  blows. Kindling increases damage against a burning opponent.
* Gold Answer marks an opponent who strikes into a well-timed guard. Gilder's
  Hand marks on finishers. A strong blow against a marked fighter can shatter
  the gilding. The complete gold set heals the Echoes on a shatter. Last Leaf
  uses the common once-per-watch shield rule.
* Deep Voice increases stamina drain on an ordinary guard. Toll applies Rung.
  Aftersound adds a delayed, separately warned pulse at the caster's position.

## Source assets and regeneration

Each subdirectory in [Models](Models) holds a skinned binary glTF and a matching
manifest. The four individual meshes, their rigging and their animations are
built locally. [anatomy.mjs](anatomy.mjs) reads the original Vigil Toxotes and
Kandelaptes facial topology for the two carved portraits. The sculpt adjustments,
clothes, hair, veils, crown, chariot, horse, moth, ornament, mineral textures and
motion are generated here. The Warden and four original enemies use the existing
Three.js models through the shared actor importer.
The [Bellfounder](Bellfounder.md) has a separate [foundry](../Foundry/foundry.py)
with its own articulated bell, mallet and motion checks.

| Source | Triangles | Joints | Clips | Reduced triangle counts | Unreal poses checked |
| --- | ---: | ---: | ---: | ---: | ---: |
| [Lamp Moth](moth.py) | 33,130 | 18 | 11 | 23,206 / 18,384 | 459 |
| [Marble Mourner](statues.py) | 53,627 | 13 | 10 | 24,116 / 11,729 | 584 |
| [Porphyry Empress](statues.py) | 88,221 | 22 | 12 | 42,203 / 22,566 | 723 |
| [Quadriga](quadriga.py) | 101,888 | 31 | 13 | 70,647 | 796 |

The first three counts describe the source GLBs. The last two come from the
native actor check after import. The Unreal importer adds a root bone and
resamples the authored clips. In total, 2,562 native poses and twelve contact
marks passed the check.

The Empress is carved from polished purple stone. The mineral textures in
[studio.py](studio.py) scatter pale angular crystals through the surface.
Finer grained stone keeps the face and hands legible. The chipped lower edge,
shards and snapped pillars of the crown expose a rougher interior. The gold
borders, diadem and luminous repair lines are raised geometry.

Use Python with NumPy, SciPy and Pillow. Rebuilding the portraits also needs Node,
the sibling Three.js model directory and its installed meshoptimizer decoder.
Run these commands in the directory containing this file. Set `$Python` to the
location of that interpreter.

```powershell
& $Python -B verify.py
& $Python -B verify.py --rebuild
```

The first command checks the binary buffers, embedded images, normals, skin,
bind transforms, loop boundaries, attack marks against the native table,
local jaw axes, which horse leads the attack, clearance at full head extension
and planted hooves. It measures the roughness of the Empress's stone faces,
and counts pale texels after the material tint and before lighting.
[measurements.json](Proof/measurements.json)
records the hashes and sampled measurements. Slip is measured at exported support
keys with authored travel applied. Frame interpolation, animation resampling,
impact pushes and the last horse's accelerated movement can change it in game.
The second command also generates fresh files in a temporary directory and
compares all eight outputs byte for byte.

To intentionally regenerate sources and restage them for Unreal, run the
following commands, then use the project's regular native actor import.

```powershell
& $Python -B moth.py
& $Python -B statues.py
& $Python -B quadriga.py
& $Python -B verify.py
node ../Actors/prepare.mjs lamp_moth marble_mourner porphyry_empress quadriga
```

The GLBs use metres with Y up and Z forward. The importer converts to Unreal
centimetres with X forward and Y pointing along the negative source X axis.
The runtime uses native skeletal assets and pose data.

## Visual and gameplay checks

The [Proof](Proof) frames come from Blender loading the exported GLBs using the
project's shared queue. They check geometry and authored poses under studio
lighting. See the separate Unreal playtest captures for runtime shading and
effects.

```powershell
node ../../../Threejs/tools/blender.mjs proof.py -- quadriga --view front
node ../../../Threejs/tools/blender.mjs proof.py -- quadriga --view muzzle --clip scream --time 1.05
node ../../../Threejs/tools/blender.mjs proof.py -- quadriga --view quarter --clip furnace --time 1.39
node ../../../Threejs/tools/blender.mjs proof.py -- quadriga --view profile --clip chariot_charge --time 1.56
node ../../../Threejs/tools/blender.mjs proof.py -- quadriga --view profile --loss-mask 7
node ../../../Threejs/tools/blender.mjs proof.py -- quadriga --view quarter --loss-mask 14
node ../../../Threejs/tools/blender.mjs proof.py -- marble_mourner --view detail
node ../../../Threejs/tools/blender.mjs proof.py -- porphyry_empress --view quarter --clip sunder --time 1.55
node ../../../Threejs/tools/blender.mjs proof.py -- porphyry_empress --view stone
node ../../../Threejs/tools/blender.mjs proof.py -- lamp_moth --view quarter --clip singe --time .84
```

The [native gameplay tests](../Tests/README.md) invoke `VigilEnemies::Check`.
They exercise Warden anchor contact, pier impact and arcade clearance during
executions, individual Quadriga head and axle selection, attack cancellation,
disappearance of the car, lamps and gaze, column cover, shared facing and
spawn timing for all three queens, mirror cleanup, hostile Ember Step,
timed guard, delayed Aftersound, spear
reach, Wildfire pulses, the single Last Leaf shield and the delayed Twinned
strike after hitstop and displacement.

[encounters.csv](Proof/encounters.csv) records 336 solo encounters under MSVC
AddressSanitizer. Each boss Watch ran on Lamplight in all three states of the
nave, with all seven base kits and seeds 103, 134, 165 and 196. For each
encounter, the harness called `Reset`, `AddHero` and `Start(Watch, true)` on a
fresh simulation. It supplied `VigilBot::Command` every combat tick. No prior
boons carried over. Times include the three-second countdown. The automated
player cleared 316 fights and fell in 20. None reached the 210-second limit.

In all 84 splits the three Empress bodies shared the same spawn tick, action
start and target. For Quadriga, `body_checks` counts ticks checking the entire
physical footprint against the arena and `overlap_mm` records the largest
remaining displacement required by any section. Across 491,294 live ticks
the largest was 2.21 mm. These checks measure the collision model. The rendered
skin and animation can extend beyond it.

[Echoes-12.csv](Proof/Echoes-12.csv) uses the revised weapon contacts. Four
automated players faced their own Echoes at Watch 12 in the Gilded nave on
Lamplight. Each run used Ragna, Niketas, Irene and Yusuf, with commands at
60 Hz. The two builds used the same twelve seeds. Boss time excludes the
three-second countdown.

| Party | Cleared | Mean boss time | Downs | Revives |
| --- | ---: | ---: | ---: | ---: |
| Starting weapons, no talents | 12 of 12 | 125.30 s | 8 | 5 |
| Gilded gear, six talents each | 12 of 12 | 93.99 s | 1 | 1 |

Both datasets were recorded against the C++ gameplay sources using a small
standalone substitute for Unreal's core types. They capture the bot's behaviour
at the time of each test. They do not measure human difficulty, engine frame
rate or network conditions.
