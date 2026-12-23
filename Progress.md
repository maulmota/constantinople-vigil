# Windows playtest record

Updated 23 December 2026. The [player guide](Playing.md) covers the installed game. The [build guide](README.md) covers the Unreal source and development tools. This edition follows [the original Three.js game](../Threejs/README.md). Threejs-Opus is a separate project.

## Installed Windows game

The Keeper of Lost Names update (v16b) is installed in Playtest/Windows. The browser game remains playable separately. Export from the same local address and port you used to play, then drop the JSON on the launcher in the arena folder. The Windows game opens a new slot.

Seven fighters can cross twelve Watches in Gilded, Drowned and Burning. The original three fighters can each change their weapon at Theodote’s Armoury. Refits replace attacks and the first ability without consuming the underlying item. The roster has 21 original ability slots plus three alternate abilities, 105 talent tiles, 60 items, 27 blessings and 16 oaths plus the Keep Vigil fallback. Practice includes a damage post, a timing drill and eight bosses. Watches III, VI, IX and XII each have an independent alternate boss in solo play and co-op.

### The Keeper of Lost Names

- The Keeper’s snuffer, retreat and falling flame use the same positions and release times as the encounter. The moving black figure in the flame contrasts with soft grey smoke in the room. A second dark lamp gives the carrier a second route in phase two. Either return relights both lamps.
- In v16b the standalone build passed Logic, keyboard and virtual controller input, 100 menu steps with 46 captures, and 111 portrait steps with 55 captures. FrameCarryV16b follows Eudokia’s 1.25 second return. FrameTwoLampV16b follows Thekla in Drowned with reduced motion. FrameShareV16b shows the party’s catch at tick 4329 and return at 4419. These are local bot runs. The two full rehearsals recorded 30 seconds of audio each. The four-fighter Burning run, NamesV16b, reached Dawn at tick 5593, banked 877 tesserae and awarded 400 XP.
- The first three fixed-rate captures requested sound in Unreal’s silent benchmark mode. The frame tests were repeated separately from audio. HeardCarryV16b, HeardTwoLampV16b and HeardShareV16b recorded 12.48, 13.45 and 14.29 seconds through the live mixer with no clipped samples. The playtest tool now rejects incompatible options.
- Network trials used the same rules and schema before the final visual pass. In Coop_261223_130926_fc3a1e89, four room processes agreed on 1,109 events, 298 hits and one kill. In Coop_261223_131322_633c7774 three direct processes with 60 ms simulated lag and 3% loss agreed on 1,506 events, 394 hits and one kill. No missing event was reported. Both reached Dawn with 400 XP and 487 tesserae. These are applications on one computer.
- Saved/LauncherQA/c3502fde1e18 exercised the installed copy with a browser save, damaged file and relaunch. Eight fighters, 26 distinct gear IDs, the unaffected settings and two receipts survived. The old generated Windows package was removed after verification.

### Weapons and warnings

- The v15 Windows build passed LogicV15, both input paths, the UI and equipment checks, a three-fighter Burning run and three paired boss rehearsals with standard and reduced motion. StaveV15 banked 454 tesserae after Watch III. Its 30-second mix peaked at 0.662 without clipped samples.
- DrillV15, ArmV15 and ToolStudyV15 passed the attachment checks across 59 captures. The close views cover the mattock reversing and landing, the crossbow firing and reloading and the open codex during a cast. The face study checked nine close-ups. The 720p accessibility run checked 22 actions and 11 views.
- Saved/LauncherQA/6e72f1701d17 exercised the installed launcher, including a browser import, rejection of a bad file and a fresh launch. The eight fighters, 26 gear IDs and both receipts survived.
- In FoundEdgesV15, six median ratios between the diagonal marks and their surrounding strips ranged from 2.36 to 3.01 after masking the projected fighters. The reduced-motion run ranged from 2.54 to 2.94. On the Sounder’s three tested waves, standard contrast moved from 1.48, 1.71 and 1.89 to 2.41, 2.34 and 3.27. These are measurements of in-game floor markings at selected angles. Later frames in the previous version's combat replay diverge, so the full runs cannot be treated as identical camera paths.

### Controls and co-op

- V14b adds a dedicated heavy attack, toggle charge and interaction, ten remappable combat buttons, stick settings, directional captions, independent controller vibration, target switching and optional solo timing assistance. The original defaults and older bindings are preserved. The setting guide is in [Playing](Playing.md).
- A packaged guard test exposed inconsistent rounding of the 175 ms Quick Parry window. The conversion now follows the first game’s half-up rule at 60 Hz. The editor passed 248 checks and LogicV14b passed in the packaged player. The input harness passed 194 assertions and 40 charge and release cases. AccessKeysV14b, AccessPadV14b, HandsV14b and PadV14b passed through Unreal input. The accessibility pages passed 22 actions and 11 captures each at 1280×720 and 1920×1080.
- Before the reconnect fix, one room guest missed four effects. In a separate direct test another guest missed seven. The corrected four-process room test in Coop_261223_123445_dca376de rejoined a fighter mid-wave. All four agreed on 630 events, 115 hits and 42 kills. In Coop_261223_123709_9c2c42ea, all three direct clients agreed on 552 events, 114 hits and 33 kills with 80 ms of simulated lag and 4% loss. Every player received one receipt for 240 XP and 139 tesserae. Longer interruptions can still skip stale effects.
- Saved/LauncherQA/b7ce8c54471d passed the browser migration, damaged file and reload checks through the installed player. It preserved eight fighters, 26 item IDs and both receipts for one night.

### Sunrise

- V13 shows the surviving crew under the apse at the end of Watch XII. The camera eases toward the windows as daylight spreads over the marble. The scene can be skipped. Reduce motion opens the settled result immediately. The card pages through recovered gear in groups of three.
- FireV13 captured a four-player Burning win at tick 5,200 with 291 hits, 400 XP and 877 tesserae. Its 27-second stereo recording began at the last blow and peaked at 0.473 with no clipping. DawnSkipV13 and DawnQuietV13 reached the same three-player result at tick 3,786 with 159 hits and three kills. The former skipped after 1.7 seconds at 1280×960 and the latter used reduced motion at 1920×810.
- DawnV13, BaseV13 and FacesV13 passed 207 menu actions with 107 verified images. The three skip inputs, long earnings lists and reduced motion were covered. The original 57 combat fixtures still agreed across 328,320 fields. Saved/LauncherQA/974faed7b785 verified the installed save transfer, rejection of a damaged file and a clean reload of the imported roster.

### Blessings and executions

- V12b adds seven class blessings, five material chords, new oaths and execution poses. Each fighter gets their own signature as the middle offer after Watch III. Solo decisions have no timer.
- The editor passed 234 checks including 148 gameplay checks. The original combat comparison covered 57 cases, 13,680 frames and 328,320 fields with zero differences. That comparison is a set of fixtures, not a claim of identical gameplay throughout. The actor registry passed 48,311 sampled poses. Dual reservoir checks covered 96 combinations. The alchemist has 158,199, 73,119 and 37,727 triangles across his three levels of detail.
- The packaged gameplay suite passed. In Saved/NativeQA/Saved, BaseV12b covered 92 actions and 44 captures, RewardV12b covered 36 actions and 26 captures, and DrillV12b and ArmV12b checked 42 held-weapon views. OpeningV12b paid 270 XP and 214 tesserae in Drowned. CinderV12b reached dawn at Watch XII in Burning. CisternV12b shows Yusuf earning Two Tanks and switching from fire to brine and back.
- In Saved/BuildLogs/Coop, Coop_261223_114606_6a68bfbf matched 1,951 events, 381 hits and 79 kills across four loopback room processes using refits. All four saved 910 XP and 655 tesserae after Watch IV. Coop_261223_115623_218f76cb used the other line-up with 45 ms simulated lag and 3% loss. Only Yusuf survived, banking 788 tesserae. Three fighters lost 239 each and retained their personal XP. The all-survivor condition failed. The separate mixed-outcome check verified the three deaths, individual receipts, 3,251 events, 720 hits, 96 kills and no missed events. Across the two runs, all seven signatures were visible on every client during combat and at settlement.
- Saved/LauncherQA/f5c8a3b198c1 passed import, damaged input rejection and reload in the installed game. The dual-writer test in 1bdad32e54dc checked 34 nights and revision 69. The build scripts now check source contents before compilation because replacing files with older timestamps had allowed a stale object into the first candidate. It was never installed.

### The Horologist

- The v11 editor passed 138 gameplay checks and 221 checks across all suites. The actor check examined 23 rigs, 1,196 clips and 48,311 sampled poses. The Horologist’s 17 clips include a planted sweep, its return, the dial, an eclipse and a jam. The new bank holds 295 cues and 1,099 takes.
- In Saved/NativeQA/Saved/Proof, HourLockV11 ended in victory at tick 7,709 in Drowned. HourTeamV11 used Thekla’s codex and three allies in Burning, banking 400 XP and 736 tesserae at Watch IX. Both 30-second stereo recordings passed without clipping. DrillV11 passed all 25 captures over 21 skills. ArmV11 passed 17 across three refits. The v10b camera distances and projected gaps held across 65 matched v11 frames.
- In Saved/NativeQA/Saved/UIReview, HourV11 passed 92 actions and 44 captures. FacesV11 passed 103 actions and 53 captures. RefitV11 passed 47 and 18. Both HandsV11 and PadV11 traversed the alternate boss choices and returned from practice.
- Four Windows processes played Watch IX with all three alternate routes and weapon sets selected in Coop_261223_111202_10cbb613. They agreed on all 957 events, 232 hits, one kill and the reward of 400 XP and 409 tesserae. Three more ran directly with 45 ms lag and 3% loss in Coop_261223_111522_4b971549. They agreed on 724 events, 148 hits, one kill and the same reward. Both were loopback runs.
- Saved/LauncherQA/8ee2ff676144 used the installed game to import, reject a damaged input and reopen the transferred roster. The original eight fighters, 26 gear IDs, progression, both receipts and unaffected settings verified.

### Evidence from v10 and v10b

The following folder names are relative to Saved/NativeQA/Saved unless otherwise noted.

- The v10 editor passed 138 gameplay checks. The registry held 22 rigs, 1,179 clips and 42,272 pose samples. The refitted grip checks on the mattock and crossbow pin were within 0.01 mm.
- UIReview/RefitV10b and SmallRefitV10b each completed 47 actions and 18 captures at 1920×1080 and 1280×960 respectively. FacesV10 covers the portrait inspector. HandsV10b and PadV10b use Unreal input injection.
- Proof/ArmV10b and ToolStudyV10b show the same implements from the player’s view and a side view. The mattock clears the floor by 0.2 cm at tick 255. The crossbow string travels 29.9 cm. These are measurements of the cooked animated assets.
- Proof/MirrorV10b ended Watch XII at tick 4,010 with three fighters in Burning, 400 XP and 877 tesserae. The same seed and equipment produced the same outcome in v10.
- In 65 pairs of captures from FoundLock, EmpressLock and SoundLock, 59 locked targets were within five metres. Before the camera change 46 of these shots placed the two projected centres within 40 horizontal pixels at 1080p. Two did afterward. This measures separation, not full silhouette visibility. The shortest horizontal camera arm in the Empress run changed from 0.66 m to 4.93 m. See [the comparison tool](Tools/Tests/compare_camera.py).
- In Saved/BuildLogs/Coop, Coop_261223_104052_bad6b930 used four Windows processes with refits over the room service. All recorded 1,673 events, 274 hits and four kills at Watch XII, banking 400 XP and 487 tesserae. Coop_261223_104415_44fc17c9 used three processes at 45 ms simulated lag and 3% loss. All recorded 648 events, 110 hits and 38 kills.
- The installed launcher test in Saved/LauncherQA/5a0c8425d002 imported the original v1 fixture, rejected the damaged file and reopened the new slot. The v9b fixture in ec1acce82d5f also preserves two receipts sharing one night ID, 26 distinct gear items and eight fighters.

### Prior boss and recovery checks

- V9b added the Sounder and guard drill. The four-player Watch VI room test in Coop_261223_102512_c930497d disconnected and rejoined a guest. The group banked 400 XP and 331 tesserae. Coop_261223_101638_16812dbf carried both alternate routes and matched 794 events and 223 hits.
- V8b exercised an unplanned host exit in Coop_261223_100650_5bd95177. V8 tested the two-player Bellfounder route in Coop_261223_094431_82481b2b, with 391 matching events. V7 introduced the Bellfounder, and its first route check lacked the guest’s selection in the log. The subsequent tests read the route from each participant.

## Earlier verified checkpoints

- V4 passed the first packaged import, keyboard, controller, menu, balance, game and four-player checks.
- V5 reduced the package and enhanced actor detail, lighting, camera, input and sound. HallV5 matched 1,189 geometric landmarks in the six Three.js views with 0.1–0.3 px median displacement at 1080p. The paired 22-actor benchmark in Tools/Actors/Checks/crowd.json recorded 993,184 triangles with all detail and 859,487 with adaptive detail. Frame medians were 9.27 ms and 8.94 ms on this workstation. The measurements describe one scene.
- Four v5 processes joined the optional room service, with one mid-wave reconnection at its existing seat. All earned one receipt for 240 XP and 139 tesserae. See Saved/BuildLogs/Coop/Coop_261223_083046_09a24cd0.
- V6 introduced practice, Unreal’s installed-project save marker, event sequence numbers and recent-event recovery in direct snapshots. Two players agreed on all 370 events at 60 ms simulated lag with 3% loss (Coop_261223_084921_55d5c309). Four agreed on all 780 events at 45 ms and 3% loss (Coop_261223_085140_183eebcd). V6 practice and the 73-step menu run passed.

## Verification and storage

Each release is checked against executable and content hashes before installation. The release script refuses to replace a modified or in-use copy. Only generated, superseded builds and working data are retired. The live game, player profiles, authoring inputs and useful comparison captures stay in place.

Automated input and loopback sessions do not establish the feel of a physical gamepad, public Internet connectivity or how first-time players judge encounter difficulty.
