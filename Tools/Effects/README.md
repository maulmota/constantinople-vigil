# Vigil combat effects

The combat renderer lives in `Source/Vigil/VigilEffects.cpp` and its adjacent
inline files. The game uses cooked Unreal materials, a shared dynamic mesh and
a pool of six movable lights. Neither Python nor a particle plugin is needed
when playing.

## Rebuilding the artwork

From the Unreal project directory, the following checks the supplied texture
source and rebuilds the Unreal material graphs. The atlas check needs Python,
NumPy and Pillow. The import uses the editor's embedded Python.

```powershell
python -B Tools/Effects/atlas.py --check
.\Tools\Build.ps1 -Task Materials
```

Run `python -B Tools/Effects/atlas.py` after changing the flame or texture
functions. The generator uses a fixed seed. It tests the repeat boundary,
feathering, live coals, soot, tile gutters and alpha masks before saving.
The material job recompiles the editable graphs in an offscreen renderer.
The import prints `VIGIL_FX_IMPORT_OK` after saving all three.

## Geometry and rendering

* The units in the simulation are metres. Rendering uses Unreal centimetres.
  Actor sockets and the camera already use centimetres. The renderer samples
  the displayed water height, which can ease toward the simulation height.
* UV0 addresses a padded 248 by 248 tile on a 2048 by 2048 atlas. Tiles 0 to 31
  form the oil flame cycle. Tiles 32 to 39 hold drifting smoke. The remaining
  tiles carry coverage masks, cloth, stone, glaze and metal. Slot 60 holds
  the star glint. Slots 61 to 63 supply the lead, bevels and engraving for
  Thekla's dome and hand ward. UV1.x sets the
  emissive gain. UV1.y sets opacity for veils and metalness for opaque chips.
* The scene proxy receives immutable geometry once per displayed frame. Its
  three layers are opaque geometry, alpha compositing and additive light.
  Each layer stays below 65,536 vertices. Three storage slots can be reused
  after the rendering and planar reflection views release their references.
* Loot tesserae have a hammered gold face, an amber underside and four cut
  edges. Each uses 20 opaque vertices and 60 indices. A bevel briefly glints
  when it catches the light. The geometry checks spin a tile through 24 poses
  and draw a full Hoard payout alongside a danger lane at every quality.
* Sole and paw shadows precede everything else. Incoming attacks draw last
  with space reserved in both transparent layers. The reflection omits those
  two groups. Incoming lines and arcs query the simulation for hard cover.
* The warning inlay repeats every 45 cm. Each chevron points 24.5 cm into
  the danger zone. Guardable attacks have a single ivory rim. Unblockable
  attacks have a second red rim 8.8 cm inside the first and repeated crosses.
  The burning river retains both edges until the final damaging tick. Flame
  density falls inside the warning and between the camera and each fighter
  or boss.
* Melee sweeps sample the actor's moving weapon. An arrow is visible while
  the animated bow exposes its nock. Projectiles leave the measured socket,
  converge to the simulation path and finish at the impact event. Distance
  controls this adjustment, so two renders of one simulation tick keep the
  same position and a straight trail.
* Blade and arrow trails keep their full duration at high refresh rates.
  If the fixed history fills, the renderer combines closely spaced samples
  along straight runs and preserves sharp turns such as a deflected arrow.
  The geometry checks exercise 60, 120, 240 and 480 frames per second.
* Martim's spear lights only the active part of his third sweep. Its
  270 cm arc covers 170 degrees normally or 195.5 degrees with Wide.
  A hostile Echo keeps the 170-degree span. The 24 and 30 fps checks vary
  the offset of the first frame and verify both ends and the moving edge.
* A small mint enamel ring appears around the local fighter's feet if a
  second member of the party chose the same class. The mirror omits this
  marker. Each player sees only their own ring.
* Fire bends at its base onto the current liquid surface. The two sections
  share texture coordinates at the fold. Large bursts dim near every boss,
  including the Empress's doubles, so her gold reflection stays readable.
  The doubles leave no movement wake. Only the real queen catches the light.
* The Bellfounder's first toll fills three lanes outward. The echo travels
  back along the same grooves as two ivory and gold bands close around his
  lip. The bands use the animated rim plane. A successful interrupt drops
  the marks as bronze flakes and removes both the lanes and the second toll.
* The practice post sheds curved straw, dust and wood chips from the moving
  target. Its plinth has a single contact shadow. Practice drops no reward
  motes. Intermission clears the combat effects and their lights.
* The Horologist uses the same 30-degree dial step, shadow shape and
  timing as the host. A safe crescent takes precedence over every overlapping
  beam. Each active star repeats the eight petals and centre pin on the brass
  shutters. Facing the boss, the left shutter goes dark first on both
  the breastplate and the floor. The plaque moves 15 cm nearer the camera
  at middle distances while the safe zone stays fixed. Starting from
  the first tick of `hour_noon`, inspect offsets 39, 63, 105, 145, 167 and
  177 for the turning shadow, initial hold, two stars, last star, final
  active frame and the exposed tooth after a successful jam.
* Yusuf's active reservoir follows the fitted valve. A brine jet leaves
  the lance muzzle and follows the shot path. The standard follows its
  live bearer at 4 m radius, including the last correction after crowd
  separation. The planted version covers 5 m.
* During the final blow, the presentation copy advances for 0.6 s after
  an ordinary watch or 1.4 s after a boss. Clear all threats, retain the
  final weapon trail and collect the visible tesserae at the moving left
  hand. The visual pickup never writes currency. Give practice runs the
  same impact without money. Floor contacts follow the falling joints
  and fade with breakup between death ticks 51 and 81.
* At dawn, the view copy carries a local presentation time from 0 to 5 s.
  Clear the combat mesh, old flares and particle history at the cut. Keep
  shadows attached to the posed crew. A skipped scene must give the same
  clean result. Ordinary results use a negative presentation time.

## Verification

`Tools/Build.ps1 -Task Test` includes the native effects checks. They cover
warning orientation, cover by a dropped column, Wildfire over the burning
river, settled debris on receding water, Drowned entrances, Empress decoys
and stone eruptions, local party markers, jet impacts, the flame fold,
Bellfounder strikes and interruption, practice target materials, immutable
packet reuse, valid vertices, UVs and indices, every shot family, simultaneous
fields and cleanup after the encounter. The final blow test repeats the
opening snapshot, injects stale hazards and skips frames during delivery.
It checks both cut lengths, practice, contact fade and moving targets. No
graphics device is needed for these CPU checks.

For a 60 Hz capture, start at the actual death tick. In Gilded or Burning,
inspect the Bellfounder's mallet at +33, the Empress's right hand at +50
and the Sounder's oars at +56. In Drowned with the mirror at 22 cm, the
corresponding contact ticks are +29, +41 and +37. Use the closest visible
pose if the presentation rate differs. Check the hand before the cut at
+32 after an ordinary fight or +72 after a boss.

Pass `-VigilFXStats` to a rendered run to log peak vertices in each layer,
peak particles and dropped patches every five seconds. This option also
reports non-finite vertices or invalid indices. For visual inspection, use
the existing combat proof cameras. Check shield contacts in Gilded, arrow
nocks and water contacts in Drowned, then fire against a red lane in Burning.

## Reviewing all 21 abilities

```powershell
.\Tools\Playtest.ps1 -Mode Drill -Label AbilityReview
python -B Tools/Effects/audit_drill.py Saved/Proof/AbilityReview
```

This offline review lasts 126 seconds. Each six-second encounter starts
with a fresh set of fighters, full fervour, a fixed seed and an empty night
identifier. It cannot award credit to a fighter. Input on the 60th tick of
each encounter uses the normal Q, E or R command. The normal simulation
handles aiming, reactions, collision, damage, healing and field timing.
The sequence checks ability presentation under controlled conditions.
An ordinary Play run covers earning and spending fervour across a Watch.

The audit reads the recorded camera and hand positions after animation and
inverse kinematics. It checks for a capture after each skill command in its
intended arena state, rigid weapon lengths, grip positions, the two hands on
the lance and the distance between the left hand and shield or votive bell.
The bow limbs bend and the axe edge sits off the shaft, so those checks
account for each weapon's shape. Heights are centimetres above the stone
floor. Tip and offhand coordinates are pixels from the upper left of each
image. Use them to inspect contact and flame placement in the captures.
For a packaged run, pass `Saved/NativeQA/Saved/Proof/AbilityReview` instead.

| Fighter | Q start | E start | R start |
| --- | --- | --- | --- |
| Martim | 0 s · Shield Rush | 6 s · Plant the Standard | 12 s · Harvest |
| Eudokia | 18 s · Roll Shot | 24 s · Mark | 30 s · Rain on the Golden Horn |
| Thekla | 36 s · Spill Oil | 42 s · Gold Leaf | 48 s · Raise the Dome |
| Ragna | 54 s · Keel Splitter | 60 s · Iron Oath | 66 s · Shipbreaker |
| Niketas | 72 s · Needle Step | 78 s · Mirror Guard | 84 s · Silk Cut |
| Irene | 90 s · Peal | 96 s · Vespers | 102 s · Great Bell |
| Yusuf | 108 s · Brine | 114 s · Flashpoint | 120 s · Wildfire |

The shot clock uses simulation ticks. For a closer look at one action, pass
`-VigilDrill=wildfire` directly to a QA launch, or use the following command
from the project directory. The river warning begins on tick 1, the jet hits
on tick 88 and the river lights on tick 91. The remaining pulses sweep across
the live lane. The border and crosses must stay legible through the spray.

```powershell
.\Tools\Playtest.ps1 -Mode Game -Label RiverReview -Seconds 5.9 -Shots '0.7,1.32,1.6,2.08,2.55,3.3,4.1' -Extra '-VigilDrill=wildfire -VigilFXStats'
```

Use a hero ID such as `toxotes` for that hero's three encounters. A single
skill ID repeats every six seconds. The native tests exercise the same
fixture and verify the contacts, counters, triple shots, healing, ignition,
terminal shatter and overlapping river damage window.

Thekla holds a heavy attack after raising her dome. To review the staff
flames, release, projectile and shatter separately, use the following run.

```powershell
.\Tools\Playtest.ps1 -Mode Game -Label StaffReview -Seconds 5.9 -Shots '2.9,2.99,3.09,3.32,5.2' -Extra '-VigilDrill=raise_dome -VigilFXStats'
```

## Water and Glass boon review

Run the two six-second encounters together for a continuous sound check.
Use `-VigilDrill=water` or `-VigilDrill=glass` to repeat either scene alone.
The simulation uses real attacks, an incoming overhead strike and a timed
guard. Both encounters leave the player profile untouched.

```powershell
.\Tools\Playtest.ps1 -Mode Game -Label ChordReview -Seconds 11.9 -Shots '1.34,2.54,2.76,3.06,3.56,7.34,7.45,7.66,8.59,8.68,8.83' -Extra '-VigilDrill=chords -VigilFXStats'
```

The native suite prints `VIGIL_CHORD_CUE` for each expected event. Match
these clocks to the corresponding hit, guard and release sounds. The Glass
clock begins six seconds later in the combined review.

| Cue | Scene tick | Combined time |
|---|---:|---:|
| Cool Blood restores eight stamina | 71 | 1.183 s |
| Undertow pulls the target | 148 | 2.467 s |
| Water Echo returns | 178 | 2.967 s |
| River Step begins | 200 | 3.333 s |
| Perfect guard releases three Clear Pane shards | 79 | 7.317 s |
| Clear Pane strikes | 96 | 7.600 s |
| Critical hit releases two Starfall shards | 154 | 8.567 s |
| Starfall strikes | 166 | 8.767 s |

## Alternate weapon drills

Run the three six-second encounters in order. The captures are spaced to
allow frame readback while keeping the release, recovery and ignition in view.

```powershell
.\Tools\Playtest.ps1 -Mode Game -Label WeaponReview -Seconds 17.9 -Shots '1.17,1.43,2.49,4.25,4.51,7.15,7.49,7.71,7.98,8.38,10.25,13.22,13.47,13.74,14.42,16.24,16.50' -Extra '-VigilDrill=armaments -VigilFXStats'
python -B Tools/Effects/audit_drill.py --armaments Saved/NativeQA/Saved/Proof/WeaponReview
```

The audit checks the recorded joint positions against the authored model
dimensions and projects two useful points onto each screenshot. Martim's
points are the adze and forward hand. Eudokia's are the rail exit and string.
Thekla's are the tracing fingertip and right page corner. The grip column
shows separation from the haft, lever or binding in centimetres. The span
column measures the distance along the haft, remaining rail or page spread.
Read the images as well to check for occlusion or an effect obscuring a hand.

| Fighter | First ability | Ordinary strike | Heavy strike |
|---|---|---|---|
| Martim | Shoulder Break starts driving at 1.200 s and launches at 1.350 s | Adze at 2.483 s | Floor impact at 4.250 s |
| Eudokia | Pinning Roll fires at 7.450 s and the windlass catches at 7.767 s | Bolt at 8.383 s | Quarrel at 10.250 s |
| Thekla | The page opens at 13.233 s and ignites at 13.733 s | Glyph at 14.400 s | Palimpsest at 16.250 s |

The native checks log `VIGIL_ARMAMENT_CUE` with both scene and combined
times. To inspect a single weapon, substitute `mattock`, `crossbow` or
`codex` for `armaments`, use a 5.9 second capture and subtract the scene's
start time from its shot list. The automated audit expects the combined run.

## Paired wave and guard contact photographs

Use `-VigilTickShots` with the reproducible Drowned Sounder practice run.
The first warning opens at tick 300. At 319 the raised pennant and clear
water are on the right. At 375 and 465 (6.25 s and 7.75 s) check the oar
tips on the surface. At 385 and 475 (6.4167 s and 7.9167 s) inspect the
moving crest at melee range for repeating seams. In the solo lock replay,
the first crest should be breaking at tick 389 and gone by 393. At 400
check that the new warning is clear all the way to the lower left of
the screen. With a teammate still ahead the first wave must retain both
forks and a clear opening. Check the scull at ticks 736, 748 and 764.

For the Gilded guard post test, check tick 134 for the ivory sweep, 135
and 142 for the held parry and 316 for the red overhead contact. The padded
tip should be 255 cm from the axle at height 115 cm on each contact.


## Close checks for attack clarity

Compare the same attack age, hall and view in both runs. On flooded floors
look for broken incoming foam confined to the danger lane. On marble the
dark wash should separate the ivory cuts from window reflections. The
Sounder's rolling water must reach its leading edge with no dark gap.
A damaging wave throws water from the struck fighter's legs to the waist.
A successful guard keeps its own contact effect.

For the crossbow, inspect a launch in profile. Check the physical string,
38 cm quarrel and paired feather wakes. The two wakes start behind the
shaft, remain shorter than 42 cm and disappear at impact. The first mattock
trace starts on the first committed cutting tick, after the outward turn.
When a column obscures a locked opponent, preserve the plinth and gold
seams while checking the opponent's outline through the upper stone.


## Keeper of Lost Names

Check the real Watch XII rehearsal before using the close views. The
physical snuffer contacts the low pendant at 6.598 m. In phase two the
reflected hood rises from the surface 18 ticks earlier than its own contact.
Broken wisps rise from the floor and gather under each dark lamp. Check
that the walking silhouette stays black as it crosses the plume. Its flame
descends from the first lamp and settles with its centre 54 cm above the
visible floor or water and its tip at 88 cm.

During the carry the smaller flame follows the fitted shoulder through a
roll. A thin inlay marks the 2 m return radius at each dark lamp, with gaps
over incoming attacks and active fire. Either lamp completes the rescue.
Once the name is home the inlay and both plumes should disappear.

Check the guardable sweep and oil circles against pale marble at ticks 720
and 1140 of the Gilded lock replay. Look for a dark fill and pale teeth.
The unguardable tamp retains its red double stroke.

Only the offline capture path accepts these close views on a presentation
copy. The table gives offsets in simulation ticks from each view's start.
Use them to check occlusion and pose alignment. Use ordinary play to check
progress, sound events and timing.

| View | Sample ticks | Inspect |
|---|---|---|
| keeper_pair | 0, 9, 18, 29, 42 | First contact and the second hood emerging and withdrawing |
| keeper_smoke | 0, 24, 48, 68 | Soft rising wisps at both lamps, landing on the visible surface |
| keeper_walk | 0, 13, 25, 50, 112 | Bent knees, alternating steps and silhouette inside the wick |
| keeper_carry | 12, 48 | Flame clear of the weapon, quiet return marker |
| keeper_marker | 12, 48 | One smoking lamp behind the fighter on the left, visible HUD |
| keeper_drop | 18, 24, 48 | Transfer from shoulder to ground without a duplicate flame |

## Burning party readability

Use the four-hero Keeper replay at ticks 1881 and 3398 in Development. The first view crosses Martim and Ragna during the snuff. The second includes a heavy blow and sustained fire. Keep the same replay, camera and tick in all three captures.

| Command-line option | Expected result |
| --- | --- |
| Default | Fire settles near the legs of clustered heroes. A soft key catches the far shoulders. |
| `-VigilNoCoolRim` | Same fire and selected action lights. No shoulder light. |
| `-VigilLegacyMelee` | Original flame heights and full action-light budget. |

Check the colour of the floor, arm clearance, red warning edge, and the ally's face when standing directly behind the player. In solo combat or another nave the options should make no difference. These two switches are absent in Shipping.
