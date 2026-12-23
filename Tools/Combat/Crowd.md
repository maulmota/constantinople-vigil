# Four heroes and eighteen enemies

The local development switch `-VigilCrowd` keeps a full ensemble on screen
under the regular third-person camera. Use one process at a time on the same
GPU. Start with a development editor module built from the current source.

Run from the Unreal project directory in PowerShell.

```powershell
$Project = (Resolve-Path -LiteralPath '.\Vigil.uproject').Path
$Editor = 'F:\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe'
foreach ($State in 'gilded','drowned','burning') {
    $Arguments = @(
        $Project, '-game', '-unattended', '-nosplash', '-NoP4', '-NoLiveCoding',
        '-windowed', '-ResX=1920', '-ResY=1080', '-NoVSync',
        '-VigilQA', '-VigilPlay', '-VigilCrowd', '-VigilParty=4',
        '-VigilHero=martim', "-VigilState=$State", '-VigilSeed=275',
        '-VigilSeconds=33', "-VigilLabel=Crowd-$State", '-VigilFXStats'
    )
    & $Editor @Arguments | Out-Host
    if ($LASTEXITCODE) { throw "Crowd run failed in $State" }
    $Proof = ".\Saved\Proof\Crowd-$State\Play.txt"
    Get-Content -LiteralPath $Proof -Tail 4
}
```

The play report records frame times after the first three seconds. Check the
reported actor counts, increasing hit counter, active projectiles, completion
marker, median and p95. Use a second pass with a distinct label and
`-VigilShots=3.5,5.5,9.5` for visuals. Screen capture time contributes to the
sample. Omit `-VigilView` and `-VigilDemo=hall`, which select the empty
architectural views. Keep the renderer enabled. The frame intervals measure
the application's wall clock and include simulation, presentation, HUD and
any OS scheduling delays. They are separate from GPU timestamp queries.

## Comparison with the first build

The original `tools/render-check.mjs --crowd` opens `dev/nave.html`. Its first
view points from (0, 3.35, 19) to (0, 1, 4) at 60 degrees vertical FOV, using
a fixed presentation time of 2.75 seconds. It measures 129 display intervals
and separately samples 60 GPU times after warming up.

Both scenes start on the same floor marks, in metres.

| Layer | Layout |
|---|---|
| Heroes | Four at Z 14.5, spaced 1.62 apart and centred on the nave |
| Enemy rows | Six per row at Z 8, 3 and −2. X runs from −7 to 7 in 2.8-metre steps |
| Enemy kinds | Five drowned oarsmen, five cinder archers, four gilt hounds, three bronze sentinels and one Chain-Warden in the original zero-based slot 15 |
| Red warning | Line at (−2, 10), length 5, width 2.5 and 44 of 66 wind-up ticks elapsed |
| Gold warning | Arc at (1.6, 10), radius 4, 100 degrees and 22 of 42 ticks elapsed |

The original repeats four Martim models. The native pass preserves the four
selected heroes and all equipped models. It uses live animation, input,
guarding, hit reactions, projectile sweeps, supports, warning geometry, lamp
changes and effects. A hound closes on the camera-side hero and the nearest
sentinel steps forward. Their tracks keep the camera clear of the proximity
thresholds that would change its following distance. The two initial warning
shapes retain the browser's example geometry. Other casts use native timing.
The Drowned pass keeps the first tides active, and the Burning pass cycles a
warned hot river at Z 15. Lamp banks alternate briefly at the end of each
12-second motion cycle. These differences make this a reproducible
presentation workload rather than a direct GPU comparison between engines.

## Isolation

The local controller starts the crowd after the four fighters enter the
night. The game mode runs `VigilCrowd::Step` at 60 Hz in place of the normal
input and wave loop. Frame publication and rendering use their ordinary
paths. The crowd clears the night ID, which excludes both settlement and
abandonment from profile saves. It never runs the wave queue, AI decisions,
loot or reward processing. A temporary health reserve during hit resolution
and protection during the hound's otherwise lethal leap keep the 22 original
bodies alive. Scripted marks prevent repeated pushes from spreading the
ensemble beyond the camera. Do not use this scene to assess game balance.

An isolated C++ check exercised all seven local heroes in the three states
with two distinct incoming seeds for 7,200 ticks per run. The 302,400 ticks
kept four live heroes and eighteen live enemies, with no deaths, overlaps,
experience, drops or currency. Paired runs agreed on body actions, positions,
velocities, health, warning count, event count and projectile count. This
check covers simulation repeatability. The rendered pass supplies timing
and visual evidence.
