# The Bellfounder

**Step between the lit lanes. Strike the glowing rim to silence the echo.**

The Bellfounder is an optional Watch III opponent. Standard nights retain the
Chain-Warden. His 4.12 m bronze casting has a flared lower rim, 1.1 m from the
centre and 1.3 m above the floor. A weapon can strike it from any side.

## Reading the fight

Three narrow strips mark the first toll. They track the target for 0.3 seconds,
then stay fixed for the remaining 1.2 seconds. A fighter can walk between the
strips, take cover behind a pier or block the pulse. A short diagonal step
backwards opens more space when pressed against the bell.

After the first toll, the mallet recoils. The lower rim opens 0.2 seconds later
and remains vulnerable for 1.35 seconds. The same three lanes light up again.
A direct weapon strike or projectile interrupts the echo, clears the warnings
and drops the Bellfounder for 2.2 seconds. A splash, a burning patch or a
lingering status cannot silence him. Each pulse tests the centre of the
fighter's feet exactly once. A safe gap on the first beat stays safe on the
second, even if the Bellfounder changes targets.

His mallet crosses from his right shoulder to just past the centre. Step
towards his unarmed side to evade it. For the red overhead strike, move off
the line of the blow and its travelling shock. Below half health, the time
between pairs of tolls shortens. The visible attack timings stay the same.

| Move | Wind-up | Contact | Recovery | Base damage | Floor warning |
| --- | ---: | ---: | ---: | ---: | --- |
| `foundry_toll` | 1.50 s | 0.10 s | 0.10 s | 15 | Three strips, each 15 m × 1.2 m at −42°, 0°, +42° |
| `foundry_echo` | 1.35 s | 0.10 s | 0.95 s | 20 | Identical strips, no retargeting |
| `foundry_sweep` | 1.00 s | 0.35 s | 0.90 s | 15 | Moving arc from −105° to +15° with a 4.4 m radius |
| `foundry_crush` | 1.25 s | 0.15 s | 1.20 s | 26 | Red line, 9 m × 1.8 m |

The first two contact windows describe animation. Only their first tick deals
damage. The mallet sweep uses the moving weapon arc. The overhead attack uses
the usual red line contact and guard rules. Base health is 3,120 and stagger
capacity is 420 before scaling.

## Mallet and rim

The [motion source](../Foundry/motion.py) measures the weapon from the
surface of its 31.5 cm radius mallet head. During the toll, the hanging
casting leans into the blow. The mallet meets the rim 1.177 m above the
floor at local X −1.061 m, Z +0.800 m. The light bands follow three
moving rim sockets. The cue event carries the resting 1.3 m height as
a fallback. The [rig](../Foundry/rig.py) rotates the strike socket
around the ball so the same hand grip works for all four clips.

The outer surface reaches 4.4 m during the sweep. It starts 98.7 cm above
the floor, drops to 90.6 cm at the −45° midpoint, and rises to 98.7 cm
at the end. The overhead blow puts the ball's centre 31.5 cm above the
floor and 3.35 m in front of the caster. The bottom of the ball touches
the floor, where the shock travels onward. The combat checks use the
projected arc and strip. These measurements describe the authored poses.

## Integration

`VigilEnemies::Check` exercises both attacks and their counters. It checks the
gaps, the last legal interrupt tick, rejection of a late hit or splash, the
safe shoulder, the red line, and one ordinary light attack from each of the
seven kits after a 450 ms reaction. The three ranged kits also have trials at
7.9 m for the siphon and 13.9 m for the bow and staff.

The window is open while the live boss is in `foundry_echo` and the current
tick is earlier than `ActionTick + Windup`. The presentation can read that
state directly. `bellOpen` fires once on entering the answer window and
`bellSilenced` fires once if a fighter interrupts it. Each event identifies
the boss as its source and carries the rim's centre, height and radius.
The silence event also identifies the successful fighter. Each lane carries
its own warning. Each audible beat has one `swing` event.

## Development tests

[Encounter data](Proof/Bellfounder.csv) records 448 boss-only trials of the
C++ simulation under MSVC AddressSanitizer. They used a standalone substitute
for Unreal's core types. The simulations ran at 60 Hz. The input rate in the
table describes how often the bot supplied a fresh command. These checks
measure simulation rules and timing. They cannot establish human difficulty,
network latency, audio quality or the final rendered appearance.

| Difficulty | Party and command rate | Clears | Mean combat time | Silenced / openings | Largest hit |
| --- | --- | ---: | ---: | ---: | ---: |
| Lamplight | Solo, 60 Hz | 84 / 84 | 73.22 s | 283 / 537 | 20 |
| Dusk | Solo, 60 Hz | 84 / 84 | 86.14 s | 334 / 619 | 26 |
| Midnight | Solo, 60 Hz | 84 / 84 | 107.87 s | 388 / 774 | 31 |
| Eclipse | Solo, 60 Hz | 84 / 84 | 128.62 s | 482 / 926 | 36 |
| Lamplight | Four players, 30 Hz | 84 / 84 | 71.32 s | 496 / 515 | 20 |
| Lamplight | Four geared players, 20 Hz | 28 / 28 | 58.63 s | 131 / 139 | 20 |

Each 84-run set covers all seven kits and all three naves with seeds 103, 134,
165 and 196. Parties start with the listed fighter and use the next three
kits in roster order, wrapping after Yusuf. The final set uses the Gilded
nave, Gilded gear and six talents per fighter. The other sets use base kits.
Times exclude the countdown. The bot saw all warning data and executed a
very consistent defence. A boss death or an ordinary stagger can also
prevent a prepared echo from sounding.

[Footwork data](Proof/BellfounderFootwork.csv) tests 57 walks out of the
central lane on Dusk. The controls delayed movement and the answering light
attack by 300, 450 or 600 ms each. Neither guard nor dodge was used. All 57
walks avoided damage. The longest staff shot, fired at 13.9 m after a 600 ms
delay, missed the cutoff. The other 56 attacks silenced the echo.
