# Native fighter and creature pipeline

Vigil uses native skeletal meshes, skeletons, texture assets, material instances and motion banks. A poseable mesh component drives each body, including the equipped weapon, costume pieces, animated eyes and finger poses. The Windows build only loads cooked Unreal assets. The browser model files, Node.js, Python and the intermediate files below are offline authoring inputs.

## Reproduce a full import

Run these commands in PowerShell from the Unreal project root. The original Three.js project's installed dependencies provide Node 24, three and meshoptimizer. Texture conversion uses Pillow. Set $env:VIGIL_PYTHON to a Python executable if the shared virtual environment is elsewhere. The build script targets the installed Unreal 5.9 editor.

~~~powershell
$Node = '..\Threejs\node_modules\node\bin\node.exe'
& $Node Tools\Actors\prepare.mjs --all
& $Node Tools\Actors\verify.mjs --report
& .\Tools\Build.ps1 -Task Editor
& .\Tools\Build.ps1 -Task Actors
~~~

The actor commandlet writes a fresh import to Content\Actors. Keep generated assets under this directory separate from hand-edited copies. A full import also regenerates the master materials. Check the saved packages in a fresh editor process before issuing an actor receipt.

~~~powershell
& .\Tools\Build.ps1 -Task CheckActors
& $Node Tools\Actors\receipt.mjs ActorCheck --report
~~~

The receipt checks every serialized motion bank against the staged bytes, verifies mesh, skeleton and material references, compares source and imported triangle counts, and records native arm-solver errors. It writes Checks\actors.json after a successful log and asset audit. Use --list-unused to identify superseded texture hashes and material slots. The list is informational. Verify all project references before removing an asset.

To iterate on individual fighters, run all three steps for the same IDs. The first two commands take one space-separated argument per ID. The build script takes one comma-separated string.

~~~powershell
& $Node Tools\Actors\prepare.mjs martim chain_warden
& $Node Tools\Actors\verify.mjs martim chain_warden
& .\Tools\Build.ps1 -Task Actors -Actors 'martim,chain_warden'
~~~

## Authoring inputs

- The first Three.js game supplies the original eight model directories in ..\Threejs\public\models. Martim additionally uses the production face atlas in ..\Threejs\source\martim\Body04\Textures when present. Authoring teams can regenerate uncompressed base GLBs with the command below. These are optional for actor import.
- Tools\Portraits\out supplies a skinned face and a face.json list of donor surfaces to remove. Use matching donor joints and bind space. Retain the lash margins and upper/lower lash ordering expected by lids.mjs.
- Tools\Arsenal\out supplies dress.glb, filter.mjs, grips.json, rigid props and replacement clips. The importer applies named clip overrides last. Props attach to a named parent bone. Grip offsets and rotations are in that parent's local glTF coordinates. Material names and UV0 atlas tiles identify cloth, trim, buckles and steel. The first six equipment slots use two bits apiece in weapon, head, body, hands, feet and charm order.
- Tools\Monsters\Models supplies the four added creature and boss rigs with embedded motion and contact metadata. Echo reuses the chosen hero's motion and mesh assets.
- Mesh positions transform from glTF metres to UE centimetres by (Z, -X, Y) times 100. The animation pass uses the same basis, preorders parents and retains the original inverse bind poses. Winding already changes under this reflection. Texture conversion reverses the green tangent-normal channel once.

~~~powershell
& $Node Tools\Actors\decode.mjs
~~~

## What the checks measure

Each .vga file holds the skeleton, indexed material sections and a VGM4 motion bank. Each .vld file is paired to the entire source mesh and rig by length and CRC32. A stale or partially exported level fails import. Each reduced level retains all bones and material slots. Every vertex comes from an original 96-byte position, normal, colour, UV and weight record. The Gilt Hound's moving mosaic retains its original geometry. The Quadriga uses only the far reduction. The remaining characters have two reductions.

The offline verifier independently decodes the binary. It checks key order, finite values, normalized weights, all loadouts, grips, markers, sockets and dimensions. Aperture tests use quantized skin weights and three camera angles per eye. Each reduced mesh is tested from three angles at idle and at a strike. Reported silhouette error is the number of differing covered pixels divided by the union of both silhouettes. This 183-pixel-tall projection measures shape, independent of textures and lighting. The dynamic chain and hidden grade-zero gear are checked by skin binding separately. The verifier reports raw support-hand drift before the runtime arm solver. The commandlet runs the actual C++ solver and logs corrected values under VIGIL_GRIP_CHECK.

The current local fighter and every menu preview remain full resolution. The selector uses camera distance, body height, target lock, quality and hysteresis. Selection changes geometry only. The same skeleton, poses, grip correction and contact timing apply throughout. For measurements, compare the same packaged build, settings and seed.

~~~powershell
& .\Tools\Playtest.ps1 -Mode Crowd -Build Package -NoCaptures -Seconds 17 -Label CrowdFull -Extra '-VigilActorStats -VigilActorsFull'
& .\Tools\Playtest.ps1 -Mode Crowd -Build Package -NoCaptures -Seconds 17 -Label CrowdAdaptive -Extra '-VigilActorStats'
& $Node Tools\Actors\compare.mjs CrowdFull CrowdAdaptive --report
~~~

VIGIL_ACTOR_PERF records the observed per-component levels and estimated triangles before culling every 180 frames. Its CPU times cover the actor update on the game thread. The independent frame measurements include the rest of the game and rendering. The comparison script drops the first window and incomplete crowds, checks matching settings and package receipts when present, and records medians across retained CPU timing windows. GPU time and GPU triangle counts require separate renderer profiling.

## Visible equipment verification

The fixture generator writes three synthetic browser-format save files under Import. The following QA run assigns imperial, gilded and worked gear to the original three heroes and mixed grades to all four additions. It uses a new isolated save name on every run. Compare the seven fighter cards to a run with gear-plain.json or gear-imperial.json.

~~~powershell
& $Node Tools\Actors\loadouts.mjs
$Slot = 'Gear_' + (Get-Date -Format 'yyMMddHHmmss')
& .\Tools\Playtest.ps1 -Mode UI -Build Package -Label $Slot -Extra "-VigilImport=$PWD\Tools\Actors\Import\gear-dressed.json -VigilImportSlot=$Slot"
& $Node Tools\Actors\equipment_check.mjs $Slot --report
~~~

The equipment check reads the explicitly imported QA slot and the matching review log. It verifies the saved item grades, counts triangles on each visible attachment control and fingerprints the seven character captures. Inspect the captures for issues such as a helmet intersecting the face or an item blocking the eyes.

The optional framing check samples 24 phases of each idle cycle with the four gear grades and three 16:9 camera positions. It traces five sightlines per pupil against the weapon and equipped pieces. It reads the current yaw from VigilView.cpp. Supply overrides in radians to test an edit first. The check models the settled head turn and reports possible obstructions for visual review. It omits eye saccades, cloth movement and custom body proportions.

~~~powershell
& $Node Tools\Actors\verify.mjs --framing --report
& $Node Tools\Actors\verify.mjs --framing martim melodos --yaw=martim:.35 --face-yaw=melodos:-.04
~~~

## Alternate weapons

The fighter's original class still owns the face, body, clothing, flask, dyes and non-weapon upgrades. A matching weapon set selects another skeletal mesh and motion bank. Each one contains the new weapon, its moving components and three cumulative weapon upgrades. Echoes select the same bank using the copied build and original hero name.

| Hero | Set | Actor package | Right hand | Left hand |
| --- | --- | --- | --- | --- |
| Martim | mattock | martim_mattock | Rear grip | Slides along the haft |
| Eudokia | crossbow | toxotes_crossbow | Trigger | Draws the cocking lever |
| Thekla | codex | kandelaptes_codex | Traces each glyph | Holds the spine |

Martim reserves a shorter execution at close range. For his default proportions the tucked strike lands 1.31 m ahead and the extended strike reaches 1.59 m. The renderer picks one at the start of the execution using the reserved victim's surface and a 1.44 m threshold. It keeps that choice through recovery.

Both of Eudokia's loadouts use the same skin and 140 original eyelash strips. Each four-corner strip follows one lid based on its root distance. The packet verifier checks all four corners together and excludes the translucent strips from the depth test for a closed eye.

The preparation script reads the matching folder under Tools\Arsenal\out. A component called `lever` becomes a joint called `V_P_lever`. Local translation, rotation and scale channels in the motion file drive these joints. A child can refer to a parent listed later in the manifest. The importer checks for cycles and missing parents. Use the hero's normal import as well when a shared costume or face changes.

~~~powershell
$Node = '..\Threejs\node_modules\node\bin\node.exe'
& $Node Tools\Actors\prepare.mjs martim_mattock toxotes_crossbow kandelaptes_codex
& $Node Tools\Actors\verify.mjs --report --framing
& .\Tools\Build.ps1 -Task Actors -Actors martim_mattock,toxotes_crossbow,kandelaptes_codex
& .\Tools\Build.ps1 -Task CheckActors
& $Node Tools\Actors\receipt.mjs ActorCheck --report
~~~

The verification report records both palms and the contact point on every active tick, in centimetres forward, right and up from the fighter. It measures visible geometry for all four grades, the steel bow tips against both ends of the moving string, the ready bolt and its reload, page spread and mattock ground impact. The editor also checks the imported weapon clocks against the combat definitions.

## Narthex practice

The cedar practice figure follows the same skeletal mesh and animation path as the fighters. [Its authoring guide](Post/README.md) covers the modeled parts, directional reactions, independent checks and Blender proofs. The solo practice loader requests only the selected target. The Echo reuses the selected hero's motion bank.

## Bellfounder

The sculpt and twelve embedded actions come from Tools\Foundry\Models\bellfounder. The optional Watch III selection preloads this actor in place of the Chain-Warden. The mallet is attached to the hand, with separate controls for the head centre, axial tip and contact surface. The offline checks measure both hand and head attachment distances at 120 Hz. They check the two tolls against the tilted bell rim, the continuity between those clips, the sweeping arc at each active tick and the floor hit at 3.35 m. The native commandlet also checks the contact transforms on the imported skeleton.

## Sounder of the Bosporus

The optional Watch VI encounter loads the Sounder from Tools\Foundry\Models\sounder. Its pilot has two independently hinged oars. In the glTF model, port is positive X. In game coordinates, the port gate lies to the pilot's left along negative Y. The sleeve markers and raised pennant identify that safe gate. The opposite oar enters the water. Sounder clips ending in `_end` extend recovery on the second stroke. Both pairs meet at identical poses so a crossfade cannot move the safe gate.

The offline checks inspect both palms and oarlocks at 120 Hz, the height of the warning at 0.3 seconds, the breaker, both gate sequences and the full scull sweep. The native checks repeat the contact positions after import and measure residual drift after the two-bone hand correction. To check a revised model, pass `sounder` to the same preparation, verification and selective import commands used for the other actors.

## Irene's robe

The cloak and robe use authored fold bones. Irene's long robe also has a fitted set of per-key radial offsets in Cloth\melodos.json. These supplement the underlying Arsenal animation without adding a runtime solver. A source hash prevents stale corrections from silently applying to different movement. Regenerate when the robe, shoes or motion changes. The optional authoring pass needs NumPy, SciPy and embreex in addition to the normal Arsenal tools.

~~~powershell
& $Node Tools\Actors\decode.mjs toxotes
& F:\constantinople\.venv\Scripts\python.exe -B Tools\Actors\Cloth\author.py
& $Node Tools\Actors\prepare.mjs melodos
& $Node Tools\Actors\verify.mjs melodos
~~~

The solver casts rays at the height of each lower-leg or boot vertex in the pelvis frame. It tests the outside of the skirt and leaves the open hem free. Cloth\fit.json reports each clip's peak penetration at the sampled keys. The normal packet verifier projects the saved geometry into the camera from QueenLow frame 07 and compares the trailing foot against the skirt at the middle of Irene's left dodge. This regression check uses the full local mesh with the original footwear. Neither test accounts for every possible gameplay blend, body proportion or gear combination.

## Horologist

The optional Watch IX encounter loads Tools\Hour\Models\horologist. The model carries the brass needle, crank handles, three shutters and two orbiting bodies on the imported skeleton. The short recovery uses `hour_sweep_pair` and goes directly into `hour_return` at the same mechanical stop. The second phase uses `hour_noon_reverse`. These two presentation aliases leave the simulation IDs intact.

The packet verifier measures both palms at 120 Hz. It checks the heel, lens and needle at all 28 samples in each sweep and all six sight samples. It also checks the complete stop through the paired recovery and return warning. The editor repeats the test against the live combat angles and writes `VIGIL_HOUR_CHECK` to the actor log.

## Yusuf's paired reservoirs

The Two Tanks boon adds a rigid pair under the siphon. The importer reads its three additional shapes and grip definitions from Tools\Arsenal\Expansion\out\alchemist. The fire and brine indicators are two mutually exclusive children of that pair. The selected position follows the replicated combat state for both Yusuf and his Echo. Drinking folds the whole assembly away with the siphon, including the two socket markers used by the effects renderer.

The packet verifier checks the two port centres 20.6 cm apart, their front hand and head clearance and both valve attachments. The editor exercises 96 combinations of actor identity, boon, selection, flask use and equipment grade and writes `VIGIL_TANK_CHECK`.

## Keeper of the lamps

The Watch XII alternative reads Tools\Keeper\Models\keeper. The right hand carries a single rigid snuffer from the first frame to the last. The second hand shares the lower wrap on sweeps and downward strikes. The host supplies all travel, including four 24-tick steps backwards after the lamp goes out.

Three pairs of cloth panels open from the animated pose according to the shared slit fraction. Only the neck follows a live wandering name. After pickup, effects can request shoulderR, shoulderL and nameFlame from any hero. The last point follows the free shoulder and accounts for nearby arms, the longbow and the shields. Enemy joints with their own shoulder markers keep their authored positions.

The offline checker follows the snuffer through every motion at 120 Hz, then compares the sweep, tamp, three oil drops and overhead hold against the authored marks. It also checks the supporting foot through 4.60 m of travel and the seam into the waiting loop. The editor compares the actual simulation stroke angles, checks the six cloth joints and gaze limits and records VIGIL_KEEPER_CHECK. A selective import requires only the keeper packet.

## Physical spear and close guards

The seven sets of top-grade greaves in Tools\Arsenal\Fidelity\Trim\out supply a fitted metal leaf for each leg. The three alternate weapons inherit their class greaves, so a change to this trim needs all ten playable kits. The importer also reads Tools\Arsenal\Fidelity\Fit\martim.json to roll the shield grip clear of the tunic and leading knee on the first thrust and both long and short heavy lunges. Only the left wrist track changes. The fingers, shield and grip remain together.

Martim's default weapon uses the 2.60 m spear, motion overrides and attachments from Tools\Arsenal\Fidelity\out\martim. The original shield, flask and costume remain in the base outfit. The mattock has its own grip, attacks and idle stance. To replace just the spear use the actor ID martim. The wardrobe preview check includes all four spear grades, three body proportions and three aspect ratios. It also inspects the two front placements at Dawn.

Both thrusts, the guarded thrust, the heavy and the execution have tucked variants. A close target shortens the exposed shaft by sliding it through the fist. The front binding stays at least 64 cm ahead of the palm. At rest the arm draws back beside the tunic. In a tightly guarded attack the point remains on the weapon side of the shield. The equipment code applies each translation to the pennant and all metal fittings once. Grip error is measured perpendicular to the shaft, since axial travel is intentional.

The ordinary sweep spans 170 degrees. The player's wide talent adds 12.75 degrees of turning at each end and uses the animated ankles as anchors. The Echo takes thirteen ticks for the same ordinary sweep. The native VIGIL_SPEAR_CHECK tests the standard and enlarged arcs, short and full windups, grip safety, tier positions and close impacts against targets 53 cm ahead.

## Pose timing and impact response

The animation clock adds the presentation fraction after subtracting whole ticks. Attack marks stay on their combat ticks. Hitstop holds the contact pose and local pause retains the last displayed bones. Use -VigilWholePoses for a whole-tick comparison or -VigilStaticHits to disable the directional hit and gait layer independently.

An impulse on a hero or ordinary creature bends different joints according to impact position, direction, guard and mass. A damped spring releases each joint while the underlying attack continues. Foot placement restores the original sole positions. A jointed two-hand grip lets the reacting elbow turn about the shoulder-to-wrist line. The torso and arms yield to the authored strike through the contact interval. Boss actions and the practice post retain their own authored responses.

The actor commandlet compares matched clean and struck versions of each rig using the same animation time. VIGIL_POSE_CHECK reports hand, ankle and release deviations. VIGIL_DYNAMICS_CHECK samples the first twelve ticks after an Oarsman is struck sixteen ticks into the overhead attack. It checks spine and head motion, light and heavy contacts, blocks, perfect guards and a pause midway through the response.

## Rest after the last watch

The display crew keeps its own idle motion and weapon attachments. From 0.5 to 1.5 seconds of Dawn the hips rise over the planted feet, the arms settle and the eyes lead a turn toward the apse. Each kit has its own carry. A shared hand transform preserves the reach of a two-handed weapon. Eudokia turns the bow in her palm so the string clears her cuff, and Thekla sets the staff ferrule down.

The scene coordinator may also supply TimeAtRest on a stationary, noncombat render copy. Its default of −1 disables the pose. The ordinary fighter preview, host simulation, damage timing and action clips are unchanged. The runtime pose requires no asset imports. Run CheckActors after rebuilding and check the ten VIGIL_REST_CHECK records for wrist range, foot movement, weapon height, two-handed grip and gaze.

## Intermediate storage

Decoded and Import can be regenerated from the inputs above. Keep them until dependent authoring work, commandlet imports and fixture tests have completed. Content\Actors is the editable asset library and is required for cooking. A packaged game needs only its own staged files.
