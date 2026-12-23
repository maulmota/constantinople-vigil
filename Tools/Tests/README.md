# Vigil gameplay checks

From the Unreal project root, use an existing Development build.

```powershell
.\Tools\Playtest.ps1 -Mode Logic -Build Editor -Label Gameplay
```

The Logic mode requests both `-VigilTests` and `-VigilBalance`. The report goes to `Saved/Proof/Gameplay/Tests.txt`. For a short run use `-VigilTests -VigilLabel=Quick` without `-VigilBalance` on the game command line. The controller also runs its integration checks and emits `VIGIL_TESTS_PASS` only when the combined run succeeds.

## What runs

- `VigilTests::Run(Report, false)` replaces the report and returns the gameplay result. The fixtures isolate combat clocks, seven weapon kits and 21 skills, encounter rules, wave and Watch transitions, personal XP and rewards, votes, the purse and both dawn exits. Some fixtures deliberately arrange objects or resolve all remaining foes together to isolate a transition.
- The opening kill for each kit and the two independent 900-tick replays use the real simulation. For a given seed the replay compares gameplay state and event order on the same build. Session identifiers and presentation clocks are excluded.
- `VigilTests::Run(Report, true)` adds 36 ordinary-play samples. All fighters start with base builds. During combat each fighter supplies only `VigilBot::Command(Frame, Id)`. The sampler selects the first actual boon and oath offers and rings out at the target Watch. It consumes transient events once per step. The bot itself never selects menus, votes or camera angles.

## Reading the samples

The matrix covers three Gilded Lamplight openings and a direct Warden fight per kit, three party challenges, direct Empress, Quadriga and Echo fights, then two four-player runs from Watch 1 to 12 on seed 7. A boss-only start has no boons from earlier Watches. The two full runs share a starting seed. Combat, offer draws and later spawns can diverge.

- Times use the 60 Hz simulation clock and include count-ins. Boss time starts at the boss wave and accumulates across Watches.
- Damage totals use hit and damage-over-time event values. They can include overkill. `fullHits` counts contacts by fully charged heavy attacks. `perfect` combines perfect guards and perfect dodges. `peak` counts live hostiles, excluding the spawn queue.
- `xp` and `bank` refer to player one. `paid` counts members with a positive bank and `partyBank` is their sum. A fallen player can earn XP while teammates bank rewards.
- The two `WATCHES 4-8` rows report party totals for that interval. `entered` includes a partially completed Watch. `fireTicks` measures damage from fire ticks, including burning and floor heat. `healing` includes all sources. `vespers` counts successful casts.
- A defeat is valid evidence. Invalid commands, broken state, excessive live enemy counts, no damaging contact or a timeout fail QA. The opening kill has a 60-second limit. Single-Watch samples allow 300 seconds and continuous samples allow 2,700 seconds.

These are comparisons under a fixed bot policy. They do not estimate human win rates. Re-run the same build, seed, kits, difficulty and nave when investigating an outlier.

## Check a full night

Use an isolated test slot and start at Watch I. Campaign runs the Windows game or editor with the rendering device disabled. It requests a full night and advances at a fixed 60 Hz without waiting for wall time. Use Play for audio and screenshots. A fall also produces a valid receipt. Require `--full` to verify a win at the last Watch. For a specific early exit pass, for example, `-Extra "-VigilRing=3"` and expect `--outcome rang_out`.

```powershell
.\Tools\Playtest.ps1 -Mode Campaign -Build Package -Label OriginalSolo -Original -Weapon mattock
python Tools/Tests/check_campaign.py OriginalSolo --format original --gear mattock --party 1 --full
.\Tools\Playtest.ps1 -Mode Campaign -Build Package -Label Crew -Party 4 -Hero martim -State gilded
python Tools/Tests/check_campaign.py Crew --format expanded --party 4
```

The checker looks for a single start, a continuous sequence of combat and hand decisions, the declared bosses on the right Watches, the party's temporary kits, a durable receipt and a settled Dawn on victory. It verifies XP and banked or lost tesserae against the last live ledger. The game makes the decisions automatically and saves the result in a separate test slot.

## Check motion across frame rates

Capture the same action at 60, 120 and 240 Hz. Compare the actual contacts and ticks before measuring hand, foot and weapon movement between ticks.

```powershell
foreach ($Rate in 60,120,240) {
    .\Tools\Playtest.ps1 -Mode Practice -Build Package -Target keeper -Hero martim -Mute -NoCaptures -Seconds 8 -Width 1280 -Height 720 -Quality medium -Label "Pose$Rate" -Extra "-VigilLockReplay -VigilRenderProbe -benchmark -FPS=$Rate"
}
python Tools/Tests/check_motion.py Pose60 Pose120 Pose240
```

## Verify the seven signature blessings

Run from the project root. These start four real processes using isolated test profiles. The first group checks the five-letter room service. The second uses a direct loopback game with packet emulation. Both select the offered class blessing through normal host decisions. Enemy waves and the result can differ between runs.

```powershell
.\Tools\Coop.ps1 -Party 4 -Full -Refits -Relay -Boss -Bellfounder -Sounder -Horologist -Signatures -CheckEffects
.\Tools\Coop.ps1 -Party 4 -Full -Refits -SecondCompany -Boss -Bellfounder -Signatures -CheckEffects -PktLag 45 -PktLoss 3
```

The default test requires every member to bank. `-ExpectFallen melodos,spatharios,martim` requires those three specific deaths on the last Watch, their correct XP and lost money, and a surviving alchemist with the correct payout. A dropped process, an interrupted receipt or a different mix of outcomes fails. Add `-VerifyRun Coop_261223_115623_218f76cb` to the second command with that expected roster to recheck the v12b evidence without touching any saves, launching a game or rewriting logs. Use the same switches as the original run.

The verifier compares snapshots from the last full-party combat and results screen. A host can continue once every guest has closed their window, so its last sample can be a solo screen. A recheck does not replace the live report.

## Compare the combat camera

Record the same boss, fighter, state, seed, dimensions and times on each build. Use a new label for the second run. The benchmark clock fixes the tick spacing and disables audio. Use a separate, real-time run with `-VigilAudioProof` for the mix.

```powershell
.\Tools\Playtest.ps1 -Mode Practice -Build Package -Label FoundBefore -Target bellfounder -Hero martim -Mute -Seconds 38 -Shots '2.8,4.3,5.6,6.1,7.3,8.5,10.5,11.55,12,12.65,14,15.5,16.8,17.5,18.4,19,19.7,20.4,21.5,24,25,28.6,31.2,34,36' -Extra "-VigilTickShots -VigilLockReplay -benchmark -FPS=60"
$Proof = 'Saved\NativeQA\Saved\Proof'
python -B Tools/Tests/compare_camera.py "$Proof\FoundBefore" "$Proof\FoundAfter"
```

The comparison rejects differences in frame identity, actor state and resolution. It projects the centres of the locked fighter and boss into both views. For each target within five metres, it reports horizontal separation and the shortest horizontal distance from the eye to the hero. Inspect the captures for weapon silhouettes, the boss's windup and the nearest pier as well.

## Lamp visibility

Use `-Mode View -Angle lamps` for a matched pair of chandeliers. The left one goes out at three seconds. The `lamp_lock` and `lamp_near` studies use normal lock-on with a Bellfounder standing under the lamp, 8.5 m and 2.5 m from Martim. The display-only studies never alter a live night.

```powershell
foreach ($Nave in 'gilded','drowned','burning') {
    foreach ($Angle in 'lamps','lamp_lock','lamp_near') {
        .\Tools\Playtest.ps1 -Build Package -Mode View -Angle $Angle -Label "${Angle}_$Nave" -Hero martim -State $Nave -Shots '2.6,4.5' -Seconds 5.3 -Mute -Extra "-benchmark -FPS=60"
    }
}
```
