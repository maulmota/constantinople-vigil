# Vigil interface

Vigil draws its menus and combat overlay with Unreal Canvas. The menu system reads the controller’s current frame, sends confirmed actions to the controller, and never advances the simulation. Controller focus and mouse interaction use the same controls. The viewport client supplies text input for names and connection addresses.

## Controls

| Action | Keyboard or mouse | Controller |
| --- | --- | --- |
| Browse or adjust | Arrow keys, WASD, Tab and Shift + Tab | D-pad, left stick and shoulder buttons |
| Select or go back | Enter or left click, Escape or right click | A, B |
| Turn a fighter | Drag the model or use Z and C | Right stick |
| Face forward | Double-click the model or press X | R3 |
| Inspect a face in fighter selection or the mirror | V or the View face button | Y |
| Page through equipment | Wheel or page buttons | Page buttons |
| Store or take loose gear | Drag between pack and chest or use the buttons | Choose Store or Take with A |
| Type a fighter name or host address | Keyboard, Ctrl + V, Backspace and Enter | On-screen keys, X to erase and Y to accept |
| Choose during a watch break | Number keys or select a card | D-pad and A |
| Switch between Expanded and Original in Set the watch | N or click either tab | Y or choose a tab with the D-pad and A |
| Cycle the protected item | P | Y |
| Pause or open the online menu | Escape | Menu |

The mirror handles up to twelve fighters, six per page, and shows the live model during equipment selection, appearance changes and build management. Face, skin, hair and voice rows bring the head into view. Build and dye rows return to the full figure. Dragging a numeric settings control previews the value and writes it only on release. Rebinding a conflicting key exchanges the two bindings. The settings screen lists combat inputs and all seven kits supply their own descriptions.

Co-op accepts a host address and optional port. When the controller has a room service configured, the same field also accepts five-letter room codes. Select the invite above the roster to copy it. A direct address remains valid even when room codes are available. Start night takes focus once when the last fighter readies. The host can still move to the invitation or stand down.

Switching windows or disconnecting a controller cancels an unfinished drag. The slider keeps its saved value, gear stays in its original bag and the fighter stops turning. An open confirmation or text entry remains on screen.

If Vigil cannot open the active profile, the title offers Retry load, a different saved profile and Quit. When no other profile is available, New profile asks before creating a separate slot and leaves the original files alone. If a later save fails, use Retry save at the top of a hub screen. When the original profile changed on disk, choose Save a copy and confirm. Vigil keeps your edits in a new profile, leaves the original alone and continues in the new one. Until the edits are saved, Vigil keeps them in memory and prevents switching profiles. If only the backup fails, the header reports that the main save succeeded.

The Armoury offers Weapon refit on both the Buy and Sell and improve tabs. Equip a primary weapon first. Martim can switch between his spear and mattock, Eudokia between her bow and crossbow, and Thekla between her staff and codex. The left side shows the weapon currently in hand. The comparison shows the paired weapon, attack changes and the new first skill. Refit for free switches that same weapon in place, preserving its grade, rank and binding. Select it again to restore the original. The shop shows the four grades of the equipped family.

The crossbow reload meter appears below the reticle after a shot. The center mark lights when the string latches. An ordinary bolt or heavy quarrel permits a dodge from then on. Pinning Roll must finish reloading.

The Practice station in the middle of the narthex starts an offline bout with the current fighter, gear and talents. Use one of two training posts or face any of the eight bosses in a nave and difficulty of your choice. These selections remain separate from the next night. Practice grants no XP or gear and leaves the fighter’s night record unchanged.

Choose Guard to practise against a moving padded staff. Block the ivory sweep or raise your guard just before contact for a perfect guard. A red overhead slam cannot be blocked. Dodge or leave its path. Archers and alchemists aim with the guard input, so dodge both swings with those fighters. The bottom panel follows the actual windup, then reports the outcome of the stroke. Step out of reach to take a break.

Set the watch opens in Expanded mode. Choose the boss independently for Watches III, VI, IX and XII. Press Left, Right or Select, or click a row. Play alone and Host co-op use all four choices. The room shows the chosen bosses to the company. Quick solo always uses Expanded with the default bosses, Gilded and Lamplight.

Choose Original for the first nine-Watch night. The Chain-Warden returns at Watches III, VI and IX. The final victory ends the night at dawn. Changing the format preserves your state, difficulty and Expanded boss choices. Every player in an Original room must choose one of the first three classes in Fighters. The Kontaratos takes his spear, the Toxotes her bow and the Kandelaptes her staff. A refit remains in the Armoury and returns automatically after the night.

Original draws nine blessings in three groups. Collect all three in a group to awaken its chord. Bonfire chains burning deaths, Golden Hour heals the party on each gold shatter and Every Bell rings enemies within six metres of a stagger. After the six oaths, Keep the vigil adds 10% each time.

| Watch | Original route | Alternate |
| --- | --- | --- |
| III | Chain-Warden | Bellfounder |
| VI | Porphyry Empress | Sounder of the Bosporus |
| IX | Quadriga | Horologist |
| XII | Echo | Keeper of Lost Names |

The Keeper takes a name from a hanging lamp. Walk into the pale flame after it lands, then run under either smoking lamp before time runs out. The return happens on contact. A lamp beside a fighter’s name identifies the carrier. A small lamp at the edge of the screen points to the flame or to the nearest destination if a column hides it. Returning the name restores the light and opens the Keeper to a heavy blow. After a failed return, avoid the burst and relight dark lamps normally.

The Sounder raises the oar on the safe side. Pass through the gap in the first wave, then change sides for the second. When both oars drop together, move out of the middle to avoid the breaker. The combat display keeps damage numbers and ally labels clear of the raised blade and its pennant.

When the Horologist strikes noon, step into any dark crescent. Stand still until the last star goes out. The fifteen teeth show the company’s best progress. One fighter can stop the clock for everyone. The panel then counts down the three-second opening and disappears if the boss is executed. If you arrive late, staying in the shade or leaving the dial still avoids the flash. After the eclipse, watch for a second sweep.

The post measures the last hit, total damage, hits and damage per second. Damage over time counts. Each combo runs from its first through its last damage tick, with a minimum of one second for the rate. After five seconds without a hit the next strike starts a new combo. The stagger bar shows when to execute. Pause with Escape or Menu to review your moves, retry or leave. Ending practice returns directly to its setup screen.

When more than one game profile is available, open Settings and choose Saved profiles on the Gameplay tab. The list appears outside a night and asks for confirmation before switching. The game loads the chosen fighters, equipment and settings and returns to the title.

On the first night the prompts for movement, attack, guard, dodge and lock-on disappear individually as the fighter performs them. Red warnings cannot be guarded. When a target is staggered, the gold bar drains as the opening closes. A prompt appears only when a heavy blow can execute the target. Hold the attack key or RT and release it while the opening lasts. The Bellfounder’s first toll and the glowing rim also have timed prompts.

Watch rewards, confirmations and results ignore the first 280 milliseconds of input to avoid carrying an attack or dodge into a decision. In Expanded solo, take as long as you need. Back closes a confirmation without making a choice. In Original and in all co-op nights, you have 20 seconds for a blessing and 35 seconds to swear an oath or ring out. The blessing timer remembers the last card opened. Staying to swear an oath always requires a vote. When the host has finished but the rest of the party is still fighting, the default is Watch on. Ending the room requires confirmation.

The oath cards compare the next Watch with ringing out now. A signed change accounts for the boss bonus you give up when you stay. Clear the next Watch to bank that forecast plus new finds. Falling costs the whole haul except the item in the purse and earned experience.

The boss’s name, health, phase and stagger share the top of the screen, leaving the floor clear for attacks and reflections. Each Echo keeps its own segment. The Empress and both doubles share one bar.

Finish the night at Watch IX or later to see the sunrise. Original always ends at IX. In Expanded, the room must finish together for the sunrise to appear. If your companions decide to stay, you can watch them after you ring out. Only the Watch XII victory extinguishes the hanging lamps.

The sunrise lasts five seconds. Press Enter or A to see the summary after the initial input guard. Attack and dodge bindings can skip after 1.5 seconds. Reduced motion opens the summary immediately. A fresh press is needed to leave the summary. Gear, level, earned tiles, XP and banking use the existing night receipt. Each row compares the item against worn gear. If you fall, a single copy from your purse appears first and carries the Kept label.

Rapid hits against the same target share a total for 10 simulation ticks. Allied hits have a smaller total with an 18-tick window. Repeated damage such as burning groups for 32 ticks from the first hit. Each ordinary foe shows one outgoing number at a time. Bosses also have room for the party total. Healing and incoming damage remain separate, and an execution keeps its own feedback. The renderer keeps labels clear of animated heads, the archer’s glass eye and the reticle. The Quadriga’s missing heads free up space. The same placement rules apply when watching a companion.

## Assets

The stock portraits, painted mosaics, narthex, item illustrations and icon vocabulary come from the project's first Three.js build. The nave-state artwork comes from the arena art directory in Game idea. The four added portraits come from Art/Portraits in the Unreal project. Arsenal renders supply the seven primary weapons, the duelist’s buckler, the cantor’s bell and the common flask. In item lists, the four new classes use their actual weapon model renders and a socket keyed to the grade.

The four new bronze seals are rendered from vector dies in coins.cjs. The renderer samples a raised metal surface, an irregular riveted rim, shading, wear and occlusion. The sixty expansion tiles pair a base mark with a second inlaid effect symbol. Their keys are checked against more_talents.json. The game uses local Windows typefaces if available and otherwise uses the Unreal core font.

In Expanded, all five materials can appear after Watch I. Three different blessings of the same material awaken its chord. Further blessings still work. Pause lists every name, keeps the three gems lit and explains the active chord alongside the party’s oaths and loot bonuses. Your fighter’s seal marks a signature blessing. It appears as the second choice after Watch III. You may see it again if you leave it. Narrow Choice reduces future blessing offers to two cards. It leaves oath votes unchanged.

| Fighter | Signature | What to watch |
| --- | --- | --- |
| Martim | Carry the Standard | The moving banner has a 4 m reach. |
| Eudokia | Open Eye | Dodge at the last moment to mark an attacker. |
| Thekla | Spare Oil | The small counter on the first skill shows available charges. Its ring fills as one charge returns. |
| Ragna | Paid Back | Strike to heal appears beside the flasks after trading blows. The line drains over three seconds. |
| Niketas | Borrowed Blow | Riposte ready shows when a parried blow can be returned. |
| Irene | Call and Response | Peal heals nearby companions for each foe rung. |
| Yusuf | Two Tanks | Dodge to switch jets. Read Fire jets or Brine jets beside the flasks. |

The original vector contours in roundels.cjs and inlays.cjs supply the artwork. The renderer in mosaic.cjs lays courses of stone and glass along those contours, then applies the gold, blue and garnet borders. Each painting has a simpler gold seal for the small combat display.

## Rebuild and check

Run the following in the Unreal project directory after updating source imagery or skill definitions. Node and sharp are only needed for asset work, and the packer can use either a local sharp installation or the workspace runtime cache.

```powershell
node Tools/Interface/pack.cjs
node Tools/Interface/verify.cjs
```

The packer writes the runtime texture pages and the rectangle manifest into Content/Interface. This directory must be staged as UFS. Keep Review.txt in the directory when refreshing the textures. The packer only replaces files whose bytes have changed, and publishes whole images so the editor never reads a partial page. The verifier checks every rectangle for valid bounds, nonempty pixels and overlap. It then checks all skill IDs, item definitions, 105 talent tiles, 27 blessings and 17 oath cards including the fallback. It also compares small mosaic thumbnails, all seven signature owners, the five chord groups and the loot percentage of every oath with the game rules.

## Live menu check

Append these options to a graphical game launch. Pick a new label for each resolution and a separate test profile. Avoid combat launch options, UI hiding and direct page selection in the same run.

```text
-VigilUIReview=Check1080 -VigilProfile=UIQA -VigilUIExit -ResX=1920 -ResY=1080 -Windowed
```

Review.txt contains rows with a displayed action, the expected page and optional focus, and an optional capture name. Each requested screen settles for at least four draws and 0.43 seconds. Title and close-up captures wait 1.2 seconds. Editor captures also wait for asset compilation. The run checks active control identities, safe bounds, focus, missing sprites and screenshot output. The main sequence is restricted to reading, opening and dismissing. It cannot select a saved build, confirm a purchase, start a night or join a server. The exit switch is optional.

Only the separate weapon exercise can modify a profile. The playtest launcher prepares a new disposable UI_Refit_ slot with a random GUID suffix, three starter fighters and no night history. With -VigilUIRefit and -VigilUIReview=Refits, the sequence compares the four stocked grades, fits each weapon, checks the model and first skill, restores the weapon, then moves to the next fighter. It admits six refits and three fighter switches in a fixed order. Every step verifies the fighter, equipped copy, grade, rank, binding, funds and active set. It finishes with Martim and the three original kits restored. Check the result with node Tools/Interface/verify.cjs Saved/UIReview/Refits --refit.

Before opening the menu sequence, the review feeds eight synthetic hit and heal events into a private display frame. It expects six separate totals, including one for the local two-hit burst and a smaller combined total for two allies. A second check sends three ticks of burning to each of two enemies and expects two totals. Both checks discard the numbers before rendering the first frame.

Inspect Saved/UIReview/Check1080/Report.txt and the PNGs. To compare every navigation step with the current fixture and check image dimensions, nonblank captures and both gradient boundaries across the seven fighters, run the following.

```powershell
node Tools/Interface/verify.cjs Saved/UIReview/Check1080
```

To include the seven fighter close-ups, add -VigilUIFaces to the review launch. The optional rows in Review.txt toggle View face and move through the roster without choosing or changing a fighter. Include --faces when checking this run.

The seven full figures and close-ups must show the selected fighter with their skin textures resident. The review allows eight seconds for streaming. A close-up then holds for a full second with the eyes in frame. The report records that interval, the normalized screen coordinates of the posed fighter’s portraitEyes socket and the facing angle in degrees. Both checks reject eyes outside 58–75% of the width or 33–53% of the height. The game also checks clearance from the roster and caption. A framing failure still leaves a screenshot for inspection.

Add -VigilUIStudy alongside -VigilUIFaces to capture two more views of Eudokia and Yusuf turned by 30 degrees in opposite directions. Check this run with --faces --study. The study option alone leaves the ordinary route unchanged.

~~~powershell
node Tools/Interface/verify.cjs Saved/UIReview/Faces1080 --faces
~~~

For a separate recovery check, use -VigilUIRecovery alongside -VigilUIReview=Recovery and a valid test profile. The recovery rows present an empty roster, a failed read, a secondary slot, an unsaved edit, an unavailable backup and a concurrent edit on disk. The sequence cancels and then confirms Save a copy. All five changes are acknowledged against an in-memory copy. This checks the real menu and its safeguards. The controller never receives a request to write, retry or switch, and storage behavior is tested separately.

~~~powershell
node Tools/Interface/verify.cjs Saved/UIReview/Recovery --recovery
~~~

For a separate reward review, append -VigilUIRewards to a launch with -VigilUIReview=Rewards. The 27 captures include all seven signatures, two-card blessing hands, the gold and glass support effects, both kinds of confirmation, a four-person party at 120% interface scale and a deliberately oversized pause sample with 21 blessings. In 155_boss_premium, leaving banks 444 tesserae. The three oaths project 430, 440 and 450 before new finds. The changes should read −14, −4 and +6. The display samples leave the camera and simulation in the hub. No choices are submitted or saved.

For a separate dawn layout review, use -VigilUIDawn and -VigilUIReview=Dawn in an isolated test slot. Validate with node Tools/Interface/verify.cjs Saved/UIReview/Dawn --dawn. The 19 actions and 17 captures cover all skip controls, repeated presses, results from Watches IX through XII, an early party exit and three pages of rewards. In 151_purse_kept, only the first pair of gauntlets is protected. The duplicate on 152_purse_repeat should read Lost. These in-memory samples use the hub camera. A real victory is needed to see the crew and light.

~~~powershell
node Tools/Interface/verify.cjs Saved/UIReview/Rewards --rewards
~~~

For a single menu, launch with a separate profile and -VigilPage=fighters, narthex, night, practice, coop, settings, mirror, customise, armoury, market, stash or talents.

## Weapon grades

The four new fighters and the three refit weapons use four different renders each. The inventory, shop, refit and fighter preview all resolve the weapon’s grade. Upgrading an individual copy’s rank does not change its grade. The atlas builder reads icon_0.png through icon_3.png from the corresponding Arsenal output folder. Verification compares all combinations at 80 pixels, close to the actual shop size. The original spear, bow and staff retain their painted item art.

## Assists, controller bindings and captions

On the Assists tab, adjust Camera shake and Controller vibration separately. Reduce motion disables shake. Set Controller vibration to zero to turn off the motors. The 120_assists review image should show a disabled shake slider and a working vibration slider at 65%.

Open Settings → Controller to swap any two combat buttons. Pick the action first, then its new button. The three skill combinations at the bottom show the effect on both halves of each chord. A and B keep their normal menu roles. Reset controller leaves keyboard bindings and camera preferences intact.

The default heavy input is T or RT. Holding the mouse strike also charges a heavy. With Toggle heavy charge on, the mouse strikes only. Tap the separate heavy input once to start charging and again to release. Guard or dodge cancels. Toggle interaction turns a rescue or lamp relight into a single press. Another press stops it. Losing the target releases the interaction.

Under Gameplay, choose separate speeds for the mouse and right stick. Stick dead zone affects both sticks. While locked on, flick the right stick or roll an unassigned mouse wheel to switch targets. Find the next target follows a defeated enemy with another visible target. It starts off.

Gentle timing gives solo players 50% longer to make a perfect guard or a last-second dodge. Practice counts as solo. A badge below the purse or practice counter shows when the wider windows apply. Hosting a company leaves this assist inactive.

Add -VigilUIAccess to a separate review run. Check its report with the --access switch. The script opens the seven-tab Settings screen at 120% type size. It swaps both halves of the first two skill combinations on a private copy of the settings, cancels a controller reset, then restores the original layout. No keyboard or controller preference is saved. In 156_clock_jam, the dials have expired and the panel should show one second and five teeth left.

Use -VigilUIOrigin alone with an isolated review slot. Check the report with --origin. The exercise drives the setup tabs by key, pad and virtual mouse, verifies the Expanded choices on return, opens the roster shortcut, checks guest and company notices, confirms the original Golden Hour wording and reaches the Watch IX summary. It uses a private roster at 120% type size. No room opens and no refit or receipt reaches disk.

The two combat samples draw muted warnings against a stationary background. Check for a left-hand red strike with the Gentle timing badge, then a rear-right call for help with no solo badge. The fixture checks six bearings and two rotated cameras. During play, captions use the camera when the sound starts. A nearby source, a global sound and the Empress while split have no direction label. Threats and calls for help take priority over ordinary action. Captions and gentle timing both default to off.

The flight sample checks three blue needles beside the party distances. From bottom to top they should aim rear left, behind and rear right. A single ivory shaft with a gold head should point rear right. The fixture sends a close pair along that bearing and a friendly arrow along the opposite one. It also checks the 1.3 second and 2 m limits, passes behind the camera, flash set to zero, and reduced motion.

## Checks during play

Turn away from an archer 12 to 15 m away. A pale wind-up chevron gives way to a gold arrow for an approaching shot passing within 2 m. Once the projectile passes you, comes into view or changes sides after a reflection, the arrow disappears. Living allies outside the frame have small blue direction needles beside their distances. The top of the needle dial points ahead.

Fervour above 60% gradually warms the corners. Low health takes precedence. Perfect dodges give the scene a brief blue tint. Reduce motion keeps only steady edge colour. Flash intensity at zero removes the colour changes. HUD bars, text and directions remain visible at both settings.

On a separate playtest launch, add -VigilPhaseShots to capture the co-op lobby, blessing cards, oath choice and results as the game reaches each phase. These images appear under Saved/Proof with the other combat shots. At the oath choice, check the semantron above Ring out and the lamp above the oath cards. After a short co-op run, check that the result shows the local fighter’s Watch, gear, protected item and level change.

To check focus handling on a test profile, start a slider drag, switch windows before releasing the mouse and then return. Confirm the original setting remains. Repeat while moving loose gear to the chest. Open a confirmation, disconnect a controller, then reconnect it. The same confirmation should remain open and the selected action should require a fresh press.

