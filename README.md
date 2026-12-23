# Constantinople: Vigil for Unreal Engine

[Play the Windows game](../../Play%20Vigil%20%28Unreal%29.cmd) · [Controls, co-op and saves](Playing.md) · [Credits](CREDITS.md) · [Development log](Progress.md)

The first edition is the [Three.js game](../Threejs/README.md). This edition runs a native Unreal C++ module. The standalone player uses cooked local content, a fixed-step simulation, native rendering, audio mixing and input, local profiles and optional multiplayer. A browser and Node are unnecessary to play a solo night or directly connect two game clients.

## Screenshots

<p align="center">
  <a href="Docs/Screenshots/chain-warden.jpeg"><img src="Docs/Screenshots/chain-warden.jpeg" width="49%" alt="Martim raises his shield against the Chain-Warden in the flooded nave on Watch IX"></a>
  <a href="Docs/Screenshots/gilded-watch.jpeg"><img src="Docs/Screenshots/gilded-watch.jpeg" width="49%" alt="Eudokia draws her bow to cover her party during Watch IV in Gilded"></a>
  <br>
  <a href="Docs/Screenshots/burning-nave.jpeg"><img src="Docs/Screenshots/burning-nave.jpeg" width="49%" alt="A river of fire crosses the marble floor of Hagia Sophia in the Burning nave"></a>
  <a href="Docs/Screenshots/choose-eudokia.jpeg"><img src="Docs/Screenshots/choose-eudokia.jpeg" width="49%" alt="The fighter selection screen shows Eudokia with her composite bow and three archer skills"></a>
</p>

*Captured in [V18 for Windows](https://github.com/maulmota/constantinople-vigil/releases/tag/v18). Select any screenshot to open it at full size.*

## Play

Use the launcher above, or run `Playtest/Windows/Vigil.exe` with its supporting directories intact. The launcher accepts a JSON save from the original game. Open `/to-unreal.html` at the exact address where you played the local browser game, download the save and drop it on the Windows launcher. It imports a copy into a new slot. The two games do not share a live roster, a server or an ongoing night.

Open **Set the Watch** to choose a campaign. **Original** uses the first three classes, nine Watches, the Chain-Warden at III, VI and IX and the original pool of blessings, chords and oaths. Pick the tab with N, Y or the mouse. **Expanded** offers all seven classes, twelve Watches and eight bosses. Quick solo uses Expanded.

Both campaigns support one to four players in Gilded, Drowned or Burning. The first three fighters retain their original kits. Ragna, Niketas, Irene and Yusuf bring the roster to seven. Practice opens from the narthex, uses your equipped gear and has no rewards or losses. [Playing.md](Playing.md) explains the controls, classes, difficulty, gear and checkpoints.

Theodote’s Armoury lets Martim, Eudokia and Thekla refit an equipped weapon for free. A mattock, crossbow or codex changes the model in hand, attacks, timing and first skill. Each kit has a separate animated actor and can be copied by an Echo.

The host can change all four boss encounters independently. The Bellfounder, Sounder, Horologist and [Keeper of Lost Names](Tools/Keeper/README.md) give each boss Watch a second route. You can rehearse any of the eight fights from Practice.

On a LAN, have a Windows host open a company and give the displayed address to its guests. Everyone must have matching builds. For five-letter invitations, see [Optional rooms](Tools/Rooms/README.md). No public endpoint is configured. Direct sessions rely on a reachable host and do not migrate a running simulation between machines.

## Share

`.\Release\Installer.ps1` turns the installed game into one file that friends can run. `.\Release\Save.ps1` saves this folder to the public GitHub repository. [Release](Release/README.md) explains both.

## Source and assets

- [Vigil.uproject](Vigil.uproject) opens the Unreal project. The engine Entry level is the starting world. Play the game to see the nave and fighters. The controller creates them when a local viewport is ready.
- [Source/Vigil](Source/Vigil) holds the 60 Hz simulation, enemy and class behaviour, native controller, interface, rendering, audio, profiles, tests and host-authoritative co-op. [Integration](Integration.md) gives the state transitions. [Profile API](ProfileAPI.md) describes save transactions.
- [Nave](Tools/Nave/README.md), [actors](Tools/Actors/README.md), [armoury](Tools/Arsenal/README.md), [portrait studies](Tools/Portraits/README.md), [monsters](Tools/Monsters/README.md) and [effects](Tools/Effects/README.md) document preparation, animation, material and contact checks. Local generators use source assets and authoring tools. Do not export source-only material as part of the game.
- [Interface](Tools/Interface/README.md), [audio](Tools/Audio/README.md) and [multiplayer snapshots](Tools/Wire/README.md) have their own build and test instructions. Keep the cooked actor registry, interface atlas and PCM bank together with the version of the runtime that reads them.

## Build on this workstation

Run the PowerShell scripts from this directory. The tested toolchain is Unreal Engine 5.9 at `F:\UE_5.9`, Visual Studio 2026 Build Tools, MSVC x64 and Windows SDK 10.0.26100.0. Pass `-Engine` to change the engine path. Asset authoring also uses Blender and the existing Node toolchain in `../Threejs/node_modules`. Use one Unreal build or editor commandlet at a time.

```powershell
.\Tools\Build.ps1 -Task Editor
.\Tools\Build.ps1 -Task CheckActors
.\Tools\Build.ps1 -Task Test -Balance -Reference
.\Tools\Build.ps1 -Task Package
```

Use `-Task RebuildAssets` after preparing source models if you need the full import. For a single prepared actor, use `-Task Actors -Actors martim`. Run `-Task CheckActors` after importing. `-Task Materials` rebuilds the material assets. `-Task Nave` reimports just the nave, reusing unchanged masks and cubemaps. Package compiles the Windows player and stages a candidate in `Saved/StagedBuilds/Windows`. Both `Stage` and `Package` check the game binary before cooking. Rebuild the editor after changing native code. The build script records each target’s source hashes in `Saved/BuildLogs`. It invalidates generated Vigil objects for changed sources even when a copied file has an old timestamp. Any header or inline change refreshes the whole game module. The commands check free space on the project volume.

## Test and release

Choose fresh proof labels for each candidate. A minimal local pass follows.

```powershell
.\Tools\Playtest.ps1 -Build Package -Mode Logic -Label Rules
.\Tools\Playtest.ps1 -Build Package -Mode Hands -Label Keyboard -Mute
.\Tools\Playtest.ps1 -Build Package -Mode HandsPad -Label Controller -Mute
.\Tools\Playtest.ps1 -Build Package -Mode UI -Label Screens -Mute
.\Tools\Playtest.ps1 -Build Package -Mode Practice -Label Training -Hero martim
.\Tools\Playtest.ps1 -Build Package -Mode Drill -Drill armaments -Label Weapons -Extra "-VigilTickShots -VigilAudioProof"
.\Tools\Playtest.ps1 -Build Package -Mode UI -Label Refit -Mute -Extra "-VigilUIRefit"
.\Tools\Playtest.ps1 -Build Package -Mode Play -Label FirstNight -Seconds 75 -Extra "-VigilPhaseShots -VigilAudioProof"
.\Tools\Coop.ps1 -Build Package -Party 2 -Full -StartAfter 15 -Seconds 100 -PktLag 60 -PktLoss 3 -CheckEffects
.\Tools\Coop.ps1 -Build Package -Party 4 -Relay -DropDuringWave -DropAt 27 -Full -StartAfter 19 -Seconds 105
.\Tools\Coop.ps1 -Build Package -Party 4 -Relay -Full -Watch 9 -Boss -Bellfounder -Sounder -Horologist -Refits -CheckEffects -StartAfter 20 -Seconds 150 -Timeout 390
.\Tools\Promote.ps1 -VerifyOnly
```

The controller checks deliver key, mouse and Xbox-layout input through Unreal without moving the Windows cursor. Network checks run separate game processes on loopback. They exercise real transport and room recovery. They do not establish WAN reachability or test a physical controller. Inspect the native captures, run the relevant drills and audio checks, and test with real players before distribution.

Logs and checksums go to `Saved/BuildLogs`. Packaged captures and recordings go to `Saved/NativeQA/Saved/Proof`, with menu captures under `UIReview`. Test profiles use separate slots. `Tools/Promote.ps1` compares evidence to the exact player binary and cooked containers before replacing `Playtest/Windows`. It refuses to discard an active, modified, unmarked or linked package, or one containing runtime saves. After promotion, run `Tools/TestLauncher.ps1 -Render` to check import, rejection, restart and the title via the Windows bootstrap. QA material is disposable apart from evidence needed for the active review. Back up player saves separately.
