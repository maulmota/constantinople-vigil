# Vigil combat and animation notes

All lengths are metres and all timing columns are milliseconds. The simulation
rounds each interval separately to the nearest 60 Hz step. Contact happens at
the end of wind-up. A full heavy takes 900 ms to charge. On release the wind-up
shortens by the time held, down to 120 ms. The animation can use a matching
held pose. During a moving attack the head and chest aim independently of the
legs. Definitions for the first three heroes retain their original action IDs.

## Ragna · Varangian

Right hand close to the butt and left hand forward on a long axe. Her main
advantage is being able to trade a hit during the downswing of a heavy. The
blade travels left to right, then back. The third strike descends from above.

| Action | Wind-up | Active | Recovery | Gesture and footprint |
|---|---:|---:|---:|---|
| axe_1 | 300 | 140 | 310 | Left to right waist cut, 1.75 m × 128° |
| axe_2 | 270 | 120 | 320 | Right to left diagonal, 1.78 m × 145° |
| axe_3 | 370 | 140 | 410 | High cut down to ground, 1.80 m × 95° |
| axe_heavy | 520 | 170 | 520 | Both hands high, sweeping diagonal, 1.85 m × 175° |
| haft_check | 190 | 90 | 310 | Shoulder and cross-haft shove out of a brace |
| keel_splitter | 210 | 350 | 340 | Q · Keel Splitter, charge 4 m behind a low head that sweeps up, 25 fervour, 5 s |
| iron_oath | 320 | 17 | 170 | E · Iron Oath, draw haft to chest, brace against damage and draw vigour from hits for 6 s, 35 fervour, 13 s |
| shipbreaker | 730 | 150 | 520 | R · Shipbreaker, axe into the floor, three radial lanes of bronze force, 80 fervour, 20 s |

## Niketas · Spatharios

Right sabre, left buckler. The guard is a parry that treats the next cut as a
counter after perfect timing. Quick cuts from the wrist, one passing thrust,
then a rising cut. Bleeding targets reward movement.

| Action | Wind-up | Active | Recovery | Gesture and footprint |
|---|---:|---:|---:|---|
| sabre_1 | 130 | 90 | 190 | Right to left cut, 1.65 m × 110° |
| sabre_2 | 150 | 80 | 170 | Backhand, 1.65 m × 125° |
| sabre_3 | 200 | 100 | 240 | Rising slash, 1.70 m × 145°, applies bleeding |
| sabre_heavy | 360 | 110 | 350 | Deep stepping thrust, 1.90 m × 0.85 m |
| buckler_check | 130 | 70 | 220 | Close guard bash, hand protected |
| needle_step | 90 | 260 | 230 | Q · Needle Step, 4 m lunging stab with 260 ms evasion, 20 fervour, 4 s |
| mirror_guard | 100 | 550 | 180 | E · Mirror Guard, parry from any direction, counters once with a 3.2 m cut, 30 fervour, 9 s |
| silk_cut | 260 | 730 | 280 | R · Silk Cut, three turning cuts, first at 260 ms, others at 590 and 920, 80 fervour, 19 s |

## Irene · Melodos

Right hand on a short resonant mace, left bearing a votive bell. A prayerful
brace with forearms crossed is her guard. Every third blow rings the target,
increasing stagger. Allies can be revived while she fights with Vespers.

| Action | Wind-up | Active | Recovery | Gesture and footprint |
|---|---:|---:|---:|---|
| mace_1 | 210 | 100 | 270 | Inward swing, 1.50 m × 110° |
| mace_2 | 190 | 100 | 270 | Reverse, 1.50 m × 130° |
| mace_3 | 300 | 110 | 350 | Ground blow with ringing shock, 2.15 m × 150° |
| mace_heavy | 450 | 130 | 430 | Mace raised overhead then driven into a 2.4 m ring |
| bell_check | 180 | 80 | 260 | Left hand strikes the bell, close shove |
| peal | 250 | 120 | 300 | Q · Peal, forward bell stroke, 7 m × 90° bronze cone and Rung, 25 fervour, 5 s |
| vespers | 400 | 17 | 220 | E · Vespers, lift bell high, 4 m restorative field lasting 6 s, 40 fervour, 14 s |
| great_bell | 640 | 17 | 450 | R · Great Bell, mace to bell, three ground pulses at one-second intervals, 80 fervour, 22 s |

## Yusuf · Alchemist

Fire lance braced with two hands. A support hand bears the barrel and a rear
hand pumps the jets. Right hold narrows the cone and extends range. A close
right-hold attack uses the butt. Water sets up a steam reaction with fire.

| Action | Wind-up | Active | Recovery | Gesture and footprint |
|---|---:|---:|---:|---|
| jet_1 | 170 | 70 | 210 | Short forward fire jet, 8 m |
| jet_2 | 150 | 70 | 210 | Second pump, 8 m |
| jet_3 | 250 | 90 | 330 | Burner catches, three fanning jets, 9 m |
| fire_pot | 420 | 70 | 450 | Lift lance, launch one arcing fire pot with 2.5 m splash |
| stock_check | 180 | 100 | 260 | Swing the butt of the lance, 1.12 m swing plus a 20 cm step |
| brine | 230 | 130 | 250 | Q · Brine, water spray, 7 m × 85° cone soaks and pushes, 20 fervour, 5 s |
| flashpoint | 360 | 17 | 280 | E · Flashpoint, spark at nozzle flashes all wet or burning bodies in 12 m, 35 fervour, 10 s |
| wildfire | 470 | 2400 | 320 | R · Wildfire, aimable sustained jet with twelve pulses, 80 fervour, 21 s |

All heroes use guard, charge, execute, dodge, flask, revive, down, hit and
locomotion as in the original. Extra friendly projectile IDs are `fire_jet`,
`fire_pot`, `bronze_wave`. Extra fields are `vespers`, `great_bell` and
`wire`. Iron Oath is a body effect. Echoing status effects use the original
condition bits. Elements are fire, water, light, bronze and glass.

## Contact calibration

The native weapon rig was measured in motion. Physical reach below is radial
distance from the body centre before adding target radius and the attacker's
actual forward step. Additional reach is deliberately small, allowing for
coarse body collision and motion between samples. Magic has its own range.

Martim's long spear matches the first game's reach at each active sample.
The table uses metres along the thrust axis or the sweep radius. Action
ages start at zero. The full charge shortens the heavy wind-up to seven ticks.

| Martim | Original and native reach | Tip height | Active ticks | Step |
|---|---:|---:|---:|---:|
| First thrust | 2.70 | 1.15 | 11–15 | 0.45 |
| Second thrust | 2.80 | 1.15 | 10–14 | 0.50 |
| Sweep | 2.70 | 1.05 | 16–22 | 0.30 |
| Heavy | 3.20 | 1.15 | 25–31 or 7–13 | 1.20 |
| Guard thrust | 2.70 | 1.15 | 11–15 | 0.45 |

The sweep travels from −85° to +85° on seven active ticks. A Sentinel's
0.65 m radius lets an unstepped second thrust reach its centre at 3.40 m.
The close grip still shortens the visible weapon for a nearer contact.

Ragna's measured axe edges reach 1.58–1.66 m. Niketas reaches roughly 1.6 m
with a cut and 1.78 m with his thrust. Irene's physical mace strikes reach
1.40–1.45 m. Their close checks have a 1.12 m envelope and a 17–20 cm step.
Yusuf's jets leave 1.47 m forward at a height of 1.20 m. The pot leaves
1.41 m forward and 1.51 m high. A collision sweep shortens the release
distance whenever a target or a stone obstruction is closer than the lip.
The visual trail starts at the moving weapon tip.
