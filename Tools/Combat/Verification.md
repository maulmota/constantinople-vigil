# Combat verification

## Native scenarios

Run the project's standard development test on an up-to-date editor build.
The first gameplay check invokes VigilCombat::Check in the actual game module.
Its deterministic scenarios cover all seven classes, the 60 Hz contact clock,
movement, cancellation, parries, team shields, rescue, executions, armour,
projectile paths, elemental reactions, talents and both river hazards.

From the Unreal project directory, use PowerShell.

```powershell
.\Tools\Build.ps1 -Task Test
```

## Replay the first Three.js build

The additional test reads answers from the original TypeScript simulation.
It has no network or package installation step. It uses the first build's
existing Node and tsx executables. Run these commands from the Unreal
project directory with a freshly compiled development editor module.

```powershell
$env:TSX_DISABLE_CACHE = '1'
& '..\Threejs\node_modules\node\bin\node.exe' `
    '..\Threejs\node_modules\tsx\dist\cli.mjs' '.\Tools\Combat\Reference.mts'
if ($LASTEXITCODE) { throw 'Failed to record Three.js combat reference' }
$Project = (Resolve-Path -LiteralPath '.\Vigil.uproject').Path
& 'F:\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' $Project `
    -game -unattended -nullrhi -nosound -nosplash -NoP4 -NoLiveCoding `
    -stdout -FullStdOutLogOutput -VigilTests -VigilCombatReference -VigilLabel=Reference
if ($LASTEXITCODE) { throw 'Native reference test failed' }
Get-Content -LiteralPath '.\Saved\Proof\Reference\Tests.txt' -TotalCount 4
```

The first disposable file Saved/CombatReference.tsv contains 57 cases, each with
a hero, distance, starting fervour and 240 frames of inputs and expected
values. The native comparison runs the real Input and Step functions. It
reports the first divergent field and the total mismatch count. Generate the
file again whenever the original rules or reference scenarios change. It
is unnecessary for play or for the standard suite.

All three original heroes use the same nineteen scenarios. They cover
walking, turns, sprinting, dodging, healing, tapping, charging by holding the
mouse button, direct heavy attacks, close and guarded strikes, combos,
the three active skills, mixed attacks and movement while firing.

The 328,320 comparisons cover the action ID, start time, wind-up, active and
recovery ticks, position, velocity, yaw, stamina, charge, fervour, shield,
flask and combo counts, health, shots, target health, cumulative hits, field
count, both condition masks and target stagger. Numeric tolerance is 0.001
in native units. Yaw differences wrap around a full turn.

A second file, Saved/CombatReference.tsv.edges, adds 538 cases and 68,869
frames. The 70 fields include shot direction and velocity, actual hit
location, freeze and grace clocks, guarded and perfect reactions, individual
skill cooldowns, field centres, affected enemies, lamp masks and assisted
revival. Both files together cover 595 cases, 82,549 frames and 5,149,150
comparisons. Regenerate the pair together, then remove them after testing.

The tests use the first build's range with no talents or base critical
chance. They keep opponents idle between contacts while preserving physics,
conditions, knockback and execution reservations. Some cases inject original
enemy attacks through the damage resolver after a specified step. A second
fighter can be downed, an additional target can compete for aim and a
Sentinel can be placed at a known distance from a stationary spear. Other
cases deliver commands at 20 or 30 Hz to the 60 Hz simulation.

The first simulation stores wet rivers on the night. The native simulation
stores two tide fields. The recorder counts those bands as fields and
compares the water height and condition masks. Rain, dome and oil placement
count as releases, using the same first tick as the native swing cue.

Fourteen comparisons of design changes and numerical precision remain
separate. Append `--contrasts` to the recorder command for these traces.
They illustrate the final flask tick, repeated steam, the narrow clearance
between a column and the wall, and a rain pulse directly under a target.
The exact replay never changes its tolerance to account for these cases.
This test isolates player rules. It cannot verify AI tactics, network
performance, a complete night, physical controllers, graphics or audio.
