# Vigil profile integration

Include `VigilProfile.h` for all the plain C++ types below. Keep one `FVigilProfile Profile;` per local player. Call `Profile.Load();` once, then read `Profile.Current()` and `Profile.ComputeStats()`. Call `Command` from the narthex or settings, and `ApplyNight` once per final result. Both save automatically. Capture the roster index `Profile.Active` when a night starts. Reacquire fighter and item references after changes.

## Public surface

```cpp
// FVigilProfile
static constexpr int32 MaxRoster = 12;
bool Load();                     // true for fresh, primary or recovered
bool LoadForSlot(FString Slot);
static TArray<FString> ListSlots();
static FString PreferredSlot();
FString CurrentSlot() const;
bool SwitchSlot(const FString& Slot);
bool RememberSlot() const;
bool ImportBrowserJson(const FString& Json, const FString& NewSlot);
bool Save();
static bool SelfTest(FString& Report);
static FName WeaponId(FName Hero, int32 Grade, FName WeaponSet = NAME_None);
bool Command(FName Command, const FString& Arg = FString());
bool ApplyNight(const FVigilNightResult& Result, int32 Fighter = INDEX_NONE);
const FVigilFighter& Current() const;
FVigilBuild ComputeStats() const;       // active fighter
FVigilBuild ComputeStats(const FVigilFighter& Fighter) const;
TMap<FName,int32> Attributes(const FVigilFighter& Fighter) const;
int32 XPNeeded() const;
int32 Points() const;
int32 Spent() const;
int32 Fee() const;
static FName WeaponId(FName Hero, int32 Grade); // 0..3
const FVigilItem* Definition(FName Id) const;
const TArray<FVigilTalentPath>& PathsFor(FName Hero) const;
TArray<FString> LooksFor(FName Key) const; // choices for active fighter
FVigilStock Stock() const;
int32 SellPrice(const FVigilGear& Gear) const;
int32 ImproveCost(const FVigilGear& Gear) const;
TMap<FName,int32> ItemStats(const FVigilGear& Gear) const;
bool CanWear(const FVigilItem& Item) const;
bool CanLoad(int32 Index) const;
bool SelectHero(FName Hero);            // switch to existing or create default

// Public data for reading
int32 Active, Tesserae, NextId, Revision;
TArray<FVigilFighter> Roster;
TArray<FVigilGear> Stash;
TArray<FString> Dyes, Receipts;
TArray<FVigilItem> Items;
FVigilSettings Settings;
FVigilNightResult Last;                // Last.Id.IsEmpty() before first result
FString Message;                       // feedback on most recent command
bool bSaveFailed, bRecovered, bBackupFailed;
```

| Type | Public fields |
|---|---|
| FVigilFighter | `FName Hero`, `FString Name`, `int32 Level, XP`, `TArray<FVigilGear> Bag`, `TMap<FName,int32> Equipped` (slot to UID), `TArray<int32> Tiles` (3 counts), `TMap<FName,FString> Look`, `TArray<FVigilLoadout> Builds` (3) |
| FVigilLoadout | `bool bSaved`, `Equipped` and `Tiles` as above |
| FVigilGear | `int32 UID, Rank`, `FName Id`, `bool bBound` |
| FVigilItem | `FName Id, Slot, Hero, Trait, Primary, WeaponSet`, `FString Name, Grade, TraitText`, `int32 Price, Tier` (1..4), `TMap<FName,int32> Stats`. Hero is NAME_None for shared items |
| FVigilTalentPath | `FString Name`, `TArray<FVigilTalent> Tiles` |
| FVigilTalent | `FName Id`, `FString Label, Text` |
| FVigilStock | `FName Charm`, `FString Dye`, `int32 DyePrice` |
| FVigilNightResult | `FString Id` (unique per fighter entry), `FName Outcome` (fell, dawn, rang_out), `int32 Banked, Lost, XP, Watch, PreviousLevel`, `FName Killer`, `TArray<FName> Drops`, `FName Purse` (optional protected drop, must occur in Drops) |
| FVigilSettings | `float Sensitivity, Master, Music, Effects, Ambience, Shake, Flash, Freeze, UIScale, MotionBlur, StickSensitivity, DeadZone, Rumble`, `bool bInvert, bDamageNumbers, bEnemyBars, bReducedMotion, bColourBlind, bToggleGuard, bToggleCharge, bToggleInteract, bGentleTiming, bCaptions, bAutoRelock`, `FName Quality`, `TMap<FName,FName> Keys` (action to UE key name) and `PadKeys` (default combat button to physical button) |

## Command arguments

Use zero-based indices and decimal gear UIDs. A space separates arguments. For example, `Profile.Command(TEXT("look"), TEXT("hair Red headcloth"))`. False means rejected. On a disk error successful mutations stay in memory with `bSaveFailed` set.

| Command | Arg |
|---|---|
| hero | kind, selects first matching fighter or creates one |
| active | roster index from 0 through 11, limited to existing fighters |
| create | kind followed by optional name, e.g. `varangian Ragna` |
| rename | full name |
| look | face, build, skin, hair, voice or dye followed by value |
| dye | owned dye or this class's starting dye |
| buy | item ID or current silk dye name |
| refit | empty, reverses the active weapon form on supported classes |
| equip, remove, sell, improve, store, take | gear UID |
| tile | path and tile index, e.g. `1 0` |
| respec | empty |
| save, load | build index 0..2 |
| setting | original key and value, e.g. `uiScale 1.1`, `reducedMotion 1`, `quality high`. Omit value to toggle a bool |
| bind | action and UE key name, e.g. `dodge SpaceBar` |
| padbind | default and physical combat button names, e.g. `Gamepad_RightTrigger Gamepad_FaceButton_Top`. Exchanges the current assignments |
| resetsettings, resetkeys, padreset, resetlook | empty. Restore all settings, keyboard and mouse only, controller combat buttons only, or this fighter’s look |

There are 15 keyboard and mouse actions and 10 remappable controller buttons. The dedicated `heavy` key defaults to T. Old slots that already use T keep their original action. Older profiles inherit stick sensitivity from mouse sensitivity. The accessibility settings are `toggleGuard`, `toggleCharge`, `toggleInteract`, `autoRelock`, `gentleTiming`, `captions` and `rumble`. The first six default to off. Vibration is independent of motion settings and defaults to 1.

Weapon prefixes by hero are martim weapon, toxotes bow, kandelaptes staff, varangian axe, spatharios sabre, melodos mace and alchemist siphon. Other slots are head, body, hands, feet and charm. Append 0..3 for Plain through Imperial. Load `Content/Rules/{items,refits,talents,more_talents}.json` as UFS. Use `-VigilProfile=TestA` for an isolated save.

A refit changes the equipped piece's rule ID in place. The catalogue retains its first 48 entries and appends 12 paired alternatives. `FVigilBuild::WeaponSet` is `NAME_None` for original gear. Martim accepts `mattock`, Toxotes accepts `crossbow` and Kandelaptes accepts `codex`. The alternate name is also its weapon prefix. `WeaponId` takes the zero-based grade, so drop generation passes the owner's kind, grade and set. Unsupported combinations return `NAME_None`. A refit retains UID, grade, rank, bag order, binding and all multipliers. Saved builds refer to the same UID. Night receipts retain the original awarded IDs.

The roster holds 12 fighters, leaving four places after a full eight-fighter browser import. The starting dyes for new fighters are Madder for Varangian, Indigo for Spatharios and Toxotes, Tyrian for Melodos and Pine for Alchemist. The mirror uses `LooksFor(TEXT("dye"))`, which includes the active class's starting dye. The shop uses `Dyes`, the shared collection. Buying a silk unlocks it for every class. Loading an older save preserves the selected colours and all shared unlocks. An explicit `resetlook` restores the current class defaults.

## Profile selection

`Load()` uses an explicit `-VigilProfile=Name` first, then `PreferredSlot()`. Test sessions should call `LoadForSlot` with an isolated name. Use `LoadForSlot` at initialization only. It can start a new slot and replaces the current in-memory state even when loading fails.

`ListSlots()` returns `Default` first, even before the first save. The remaining entries are sorted and deduplicated across primary and backup files. A backup by itself is selectable. Damaged files remain visible so a failed selection can report the problem. Temporary files and invalid names are ignored. The prefixes `QA_`, `Inputs_`, `UI_`, `UIQA` and `Test` are reserved for test profiles, case-insensitively. They remain accessible by explicit name for QA and are excluded from the player list, switching and remembered selection.

Call `SwitchSlot` outside an active night. It loads and validates a separate candidate under the destination lock. Only `Default` may start fresh. A failed switch updates `Message` and leaves the active profile, its flags, and all files unchanged. Switching and importing both refuse to discard pending changes that have only reached memory. A recovered switch waits for the next successful save to repair the mirror.

Only `RememberSlot()` writes `Saved/SaveGames/VigilPreferredSlot.txt`. Call it after a successful, player-confirmed import or switch, outside QA. Check the return value separately. A failed preference write leaves the newly selected profile open. Loading, saving, switching and importing never write this setting themselves. The file contains only the slot name. A missing, malformed, test or deleted selection resolves to `Default` without rewriting anything. Existing but damaged slots follow normal recovery.

## Save and recovery

Slots accept 1–48 ASCII letters, numbers, underscores or hyphens. The default is `Default`. Each slot keeps `Saved/SaveGames/Vigil.<slot>.json` and its `.bak` mirror. The game validates the two copies and chooses the newest valid revision. A slot lock serializes edits across running instances. If the active fighter changes in another instance, reselect before buying or equipping. Night payouts use the original fighter index.

The controller combines the 32 hexadecimal night GUID digits, an underscore and the runtime fighter ID for each entry. For example, `78577d1019376476ac7cdef1467c3322_33` and `78577d1019376476ac7cdef1467c3322_34` can each pay once, even for the same roster index. Replaying either receipt after a reload grants nothing. Keep the whole ID when matching results. Older plain-text receipt IDs remain valid.

If neither existing file validates, the game leaves both files intact and offers a temporary session. `bSaveFailed` means changes may be in memory only. `bBackupFailed` means the latest revision reached one file. `bRecovered` means the mirror supplied the loaded state. Use `Save()` to retry a failed write. If another instance moved ahead during that failure, reload the slot before making further changes.

The first build's three loadouts store gear UIDs and talent counts. They keep references to sold or stored pieces. A loadout is unavailable while even one UID is missing. A second copy of the same item has a different UID. `EffectiveMotionBlur()` and `EffectiveShake()` on settings return zero during reduced motion and retain the saved slider values.

Each fighter starts with a bound weapon and coat. A rank adds one point to the piece's primary attribute. Improving costs 20, 40 and 60 tesserae. A sale returns half the base price rounded down plus 8 per rank. Every second level earns one tile, up to ten at level 20. Respec is free below level 5 and costs 5 per spent tile from level 5 onward. Falling keeps XP and at most one copy of the purse item. Ringing out or reaching dawn keeps the full list, including duplicates.

## Import a browser profile

Export the raw JSON object at the original game's local storage key `vigil.profile.v1` to a UTF-8 file. Choose an unused player slot. Pass the import options once.

```text
-VigilImport="C:\Saves\vigil-v1.json" -VigilImportSlot=FromBrowser
```

The controller remembers a successful player import. Launch normally afterward or use `-VigilProfile=FromBrowser` for an explicit override. Imports refuse to replace an existing primary, backup or temporary file, including damaged copies. The controller accepts exports up to 8 MiB and reads the serialized file without accessing the browser.

Only browser import repairs settings. Common browser codes map to UE keys. A missing, unsupported or reserved key falls back to its action's default. All actions sharing a duplicate key reset together. If a restored default displaces another remap, that action resets too. Independent remaps and valid key swaps survive. The importer clamps both sensitivities to 0.1–3, stick dead zone to 0.04–0.35, UI scale to 0.8–1.2 and other sliders to 0–1. Invalid individual setting types and unknown presets use their defaults. Native loads still reject invalid bindings, duplicates and out-of-range values. Both paths validate progression, equipment, XP, currency, dyes, receipts and the roster limit before committing any changes.

## Verification

From `Builds/Unreal`, run `node Tools/Profile/check-migration.mjs` for an offline check of `Tools/Profile/browser-v1-full.json`. The fixture derives from the original serializer sample and contains eight fighters, 26 unique gear IDs, partial XP, two receipts from one night, sub-minimum sensitivity, conflicting keys and valid swaps. The script reads only the fixtures and the local item catalogue by default. Use `--write-fixture` to regenerate the derived sample.

To compare an isolated QA import, pipe the JSON from its first saved revision into the same script. It compares every progression field and checks the exact expected repairs, allowing only float precision and UE key-name casing differences. The command below assumes a fresh test slot called `QA_FullRoster`.

```powershell
Get-Content -Raw -LiteralPath 'Saved/SaveGames/Vigil.QA_FullRoster.json' | node Tools/Profile/check-migration.mjs --native
```

From the workspace root, run the read-only comparison with the first build's Node executable.

```powershell
& 'Builds/Threejs/node_modules/node/bin/node.exe' 'Builds/Unreal/Tools/Profile/check.mjs'
```

This executes the original profile logic in memory, compares the 32 legacy items and 45 tiles, checks new class gear and the 105-tile network order, and verifies expected XP and combat values in the native test. It checks that all 15 actions reach the controller and the menu names each saved setting. The original `hands3` ID now displays as Gauntlets of Blachernae. Its stats and price are unchanged.

`FVigilProfile::SelfTest(Report)` redirects the calling thread's entire save store to a fresh `Saved/ProfileQA_<GUID>` directory for the test, including `Default` and the preference. It exercises a full eight-fighter import, setting repair, strict native rejection, all four added classes, a thirteenth-fighter refusal, silk ownership, distinct re-entry receipts and repeated delivery. It compares file contents, sizes and modification times across failed switches and read-only recovery.

In a source checkout the same test also imports two JSON files. `Tools/Profile/browser-v1.json` was written by the original serializer and has three fighters, 3,372 tesserae, two receipts, a stash item and a saved six-piece build with gear mask 3803. `Tools/Profile/browser-v1-full.json` adds the edge cases above and verifies that both imported receipts remain paid. The packaged test exercises these behaviours in memory and in its isolated directory without depending on the Tools folder.

The controller calls this test with `-VigilTests`. Adding `-VigilLabel=ProfileCheck` puts the combined report in `Saved/Proof/ProfileCheck/Tests.txt`. Look for the `profile/` lines. The test removes only the temporary files it created.
