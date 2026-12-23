# The Keeper of Lost Names

The alternate Watch XII fight uses a physical candle snuffer and the nave's hanging lamps. See [the player guide](../../Playing.md#choose-the-bosses) for the encounter. The cooked player uses Unreal assets only.

## Art sources

[Model/keeper.py](Model/keeper.py) builds a skinned figure and mounts the flared iron hood from [Snuffer/snuffer.py](Snuffer/snuffer.py) on the staff. The shaft, its grip and the hood move with the hands. The cloth weights compress the skirt between the waist and the hem when the figure kneels. The split coat reveals a separate lit channel.

The [binary model](Models/keeper/model.glb) and its [motion and marker data](Models/keeper/model.json) are the complete actor input. The release has 120,332 triangles at full detail, 47 source joints, 17 clips, 27 markers, 14 materials and 15 maps. The native import adds the common skeleton root. The source uses metres with Y up and +Z forward.

Run the following in PowerShell from the Unreal project directory. Python needs NumPy, SciPy and Pillow. The generator replaces the source pair. A draft run with `--draft --quick` writes a separate untextured study.

~~~powershell
$Python = 'F:/constantinople/.venv/Scripts/python.exe'
$Node = '../Threejs/node_modules/node/bin/node.exe'
& $Python -B Tools/Keeper/Model/keeper.py
& $Node Tools/Actors/prepare.mjs keeper
& $Node Tools/Actors/verify.mjs --report
& ./Tools/Build.ps1 -Task Editor
& ./Tools/Build.ps1 -Task Actors -Actors keeper
& ./Tools/Build.ps1 -Task CheckActors
& $Node Tools/Actors/receipt.mjs ActorCheck --report
~~~

## Contact and timing

[VigilKeeper.h](../../Source/Vigil/VigilKeeper.h) holds the shared lamp centres, timing, reach and visual offsets. At 60 ticks per second the first lamp goes out at 108 and its reflection at 126 in the second half of the fight. The primary snuffer tip reaches the pendant at 6.598 metres. The Keeper backs away 4.60 metres in four steps, starting at 132. The name falls at 180, lands at 228 and begins to walk at 255. Coming within 1.15 metres picks it up. Returning within two metres of either extinguished lamp restores the light and opens a three-second stagger.

In the sweeping attack the shaft and the wider metal hood trace separate swept capsules. The offset of 25 centimetres to the side is intentional. A circular floor impact follows the same offset at the tip. Oil leaves the rim at 84, 96 and 108. The hit test, the release, the warning and the audio use the same tick.

## Check the fight

~~~powershell
& ./Tools/Playtest.ps1 -Mode Practice -Target keeper -Hero martim -Label KeeperPlay -Seconds 74 -Shots 4,7,10,12,15,20,30,42,60 -Extra '-VigilTickShots -VigilLockReplay -VigilAudioProof'
& ./Tools/Playtest.ps1 -Mode Practice -Target keeper -Angle keeper_pair -Hero martim -Label KeeperPair -Seconds 5 -Shots 3.5,3.65,3.8,4.2 -Extra '-VigilTickShots -benchmark -FPS=60'
~~~

The first run exercises the fight. The second is a controlled pose study. The camera studies `keeper_pair`, `keeper_smoke`, `keeper_walk`, `keeper_carry` and `keeper_drop` replace only an offline practice display copy and start at simulation tick 210. They show scale and hand placement. Use the live run and the native tests to verify damage, progress and the result.
