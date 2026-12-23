# The interface

One class, `FVigilMenus`, draws every menu and the combat display with Unreal Canvas. There is no UMG. It is declared in `VigilMenus.h` and split over two files:

- `VigilMenus.cpp`: menu pages, focus, actions, colours in use, and most text.
- `VigilHUD.cpp`: drawing helpers, the combat display, captions, and the tool that walks and captures menus.

The current page redraws itself from scratch every frame and registers its controls as it goes. There are no widgets to create, update or destroy.

[Pages](#pages) | [How a page works](#how-a-page-works) | [Combat display](#combat-display) | [Style](#style) | [Where the text lives](#where-the-text-lives) | [See a change](#see-a-change) | [Rules](#rules)

## Pages

A page is a name, not an enum. `DrawMenu()` picks the function that draws it.

| Page | Function | What it is |
| --- | --- | --- |
| `title` | `Title` | Main menu. Also where an unknown page name ends up |
| `fighters` | `Fighters` | Choose or create a fighter |
| `narthex` | `Narthex` | The hub, with seven stations |
| `night` | `Night` | Set up a night: campaign, nave, difficulty, bosses |
| `practice` | `Practice` | Choose a boss or a training post |
| `coop` | `Company` | Host or join a party |
| `waiting` | `Waiting` | Co-op lobby |
| `mirror` | `Mirror` | Roster and saved builds |
| `customise` | `Customise` | Dyes and appearance |
| `armoury` | `Armoury` | Buy and sell gear |
| `refit` | `Refit` | Fit an alternate weapon |
| `market` | `Market` | Silks and charms |
| `stash` | `Stash` | Move items between the pack and the shared chest |
| `talents` | `Talents` | The talent mosaic |
| `settings` | `Settings` | Tabs `game`, `assist`, `display`, `audio`, `controls`, `gamepad`, `credits`. Save slots are the section `profiles` |
| `boon`, `choice` | `Offers` | Pick a blessing, then ring out or take an oath |
| `result` | `Results` | End of a night |
| `pause` | `Pause` | Pause menu. In practice, `PracticeBreak` |
| `fight` | none | No menu. The combat display runs instead |

In `practice` and `pause`, the section `guide` shows the move list (`MoveList`).

Narthex stations: Basil opens `night`, Practice opens `practice`, Theodote opens `armoury`, Zoe opens `talents`, Miriam opens `market`, the chest opens `stash` and the bronze mirror opens `mirror`.

## How a page works

```cpp
if (Button(TEXT("visit armoury"), TEXT("Armoury"), {x,y,w,h}, Primary)) { /* highlighted, not clicked */ }
```

- **A control is an action string and a box.** `Button` draws one. `Hit` registers one that you draw yourself. Both return whether the control is highlighted this frame, not whether it was pressed.
- **`Execute()` runs the action** when the player presses it. It splits the string into a verb and an argument, such as `visit` and `armoury`. A new verb needs a case there.
- **`Change()` is the only way to alter the game or a save.** It calls `AVigilController::Menu`, which validates the request. It refuses everything during a menu review.
- **Focus is stored as the action string,** never as an index, so a list can reorder without moving the player's selection to a different item. Keep each string unique on its page.
- **`Enter()` opens a page** and sets its first focus and section. `Go()` does the same and clears the history. `Back()` returns to the page before.
- **`Ask()` opens a confirmation.** Use it for anything that spends or destroys.
- **`Prompt(keyboard, pad)` picks the wording** for the device in use, and `Bind(action)` gives the player's own key.
- `Cue()` plays an interface sound. `Toast()` shows a short notice.

Helpers for drawing: `Image`, `Fit`, `Badge`, `Fill`, `Line`, `Border`, `Panel`, `Gem`, `Rule`, `Arc`, `Fade`, `Label`, `Caps`, `Paragraph`, `Keycap`, `Banner`, `Bar`, `Money`, `Header`, `Footer`, `Highlight`. Use these before writing new ones.

## Combat display

`Fight()` in `VigilHUD.cpp` runs these parts. `Combatants` draws the party list before the enemies' bars.

| Function | What it draws |
| --- | --- |
| `BossPlate` | Boss name, health and stagger, at the top |
| `Combatants` | Health bars over enemies |
| `Feedback` | Damage and healing numbers |
| `Threats`, `Needle` | Warnings from off screen |
| `Party` | Allies' health and state |
| `Vitals` | Your health, stamina, fervour and flask |
| `Skills` | Skill keys, costs, cooldowns and blessings |
| `CountIn` | The countdown between waves |
| `Aiming` | Reticle and lock-on |
| `FirstNight` | First-night tutorial prompts |
| `ExecutionHint`, `NoonHint`, `NameHint`, `NameMarker` | Prompts for executions, the Horologist and the Keeper |
| `PracticeOverlay`, `DefenceOverlay` | Practice totals and guard feedback |

`Observe` and `Push` read events from the frame and remember them for the functions above. `Listen` chooses a caption for each important sound, and `Subtitle` draws it.

`Occupied` is the list of boxes already taken this frame. Numbers, prompts and captions use it to avoid covering things. `RescuePanels` is a shorter list of solid panels. `NameMarker` uses it in the Keeper fight, to tell when a lost name or its lamp is hidden behind the display.

**These boxes are typed by hand.** If you add, move or resize a fixed element, update its boxes at the top of `Fight()`, and the edge tests in `Threats()` that keep warnings off it.

## Style

From the canon's [07 Look and sound](../../../Game%20idea/07%20Look%20and%20sound.md#interface): quiet, thin and warm. Engraved gold lines on dark glass, with generous space. The room is the star. In the narthex, the interface should feel like objects on a stone table.

- **Layout.** Health and stamina low on the left with the party above them, skills low on the right, Watch and carried loot at the top. Menus sit in a centred 1920 x 1080 area. In combat the margins move out to the real screen edges (`Screen`).
- **Scale.** Players can set the interface from 80 to 120%. In menus this changes only the type, so check that text still fits at 120%. In combat it scales the whole display.
- **Colours.** Use the names in `VigilUI`, not new hex values: `Paper` and `Parchment` for text, `Leaf`, `Lit`, `Gold` and `Bronze` for gold, `Shadow` and `Night` for backgrounds, `Jade` for gains, `Rose` for losses.
- **Colour-safe mode.** When `bColourBlind` is on, `Jade` becomes `Lapis`, and `Rose` becomes `Gold` or amber. Do the same wherever red or green carries meaning.
- **Reduced motion.** Check `bReducedMotion` before adding a flash or movement.
- **Type.** `Read` for body text, `Strong` for small labels, `Name` for titles and buttons, `Quote` for italic lines, `Figure` for numbers.
- **Buttons.** `DefaultButton`, `Primary`, `Quiet`, `Selected`, `Destructive`, `Tab`, `Tile`.
- **Voice.** Short, plain sentences. No mock-medieval speech.

## Where the text lives

| Text | Where |
| --- | --- |
| Fighter names, classes and descriptions | `Heroes[]` in `VigilMenus.cpp` |
| Boss and practice advice | `Trials[]` in `VigilMenus.cpp` |
| Naves | `Naves[]` in `VigilMenus.cpp` |
| Blessings and oaths | `OffersById[]` in `VigilMenus.cpp`. Four blessings work differently in the Original campaign, and `OfferEffect()` holds their wording |
| Chords | `Chords[]` in `VigilMenus.cpp` |
| Alternate weapon handling | `Handling()` in `VigilMenus.cpp` |
| Display name for an id | `Human()` in `VigilMenus.cpp` |
| Skill names and descriptions | `Kit()` in `VigilSkills.cpp` |
| Items and talents | `Content/Rules/*.json` |
| Captions | `Listen()` in `VigilHUD.cpp` |
| Boss names, callouts and prompts in combat | `VigilHUD.cpp` |

A skill's icon is `i_<move id>`, unless `SkillIcon()` maps it to another name.

## See a change

One page:

```powershell
.\Tools\Playtest.ps1 -Mode Fighters -Page armoury -Label Shop1 -Mute
```

`-Page` accepts `fighters`, `narthex`, `night`, `practice`, `coop`, `settings`, `mirror`, `customise`, `armoury`, `refit`, `market`, `stash` and `talents`.

Every page:

```powershell
.\Tools\Playtest.ps1 -Mode UI -Label Menus1 -Mute
```

This walks `Content/Interface/Review.txt` in a throwaway profile and captures each stop. A line is `action | expected page/focus | capture name`. Lines that start with a tag, such as `#rewards`, run only with the matching option. Add steps there when you add a page or a control.

Extra walks, passed through `-Extra`: `-VigilUIFaces`, `-VigilUIStudy`, `-VigilUIRefit`, `-VigilUIRecovery`, `-VigilUIRewards`, `-VigilUIDawn`, `-VigilUIAccess` and `-VigilUIOrigin`. The [interface guide](../Tools/Interface/README.md) says what each covers and how to check its report.

The combat display needs a fight. Practice is solo, so use `-Mode Play -Party 4` for the party list. [AGENTS.md](../AGENTS.md#commands) lists which mode shows what.

## Rules

- Every page must work with mouse, keyboard and controller.
- Never advance the simulation or write a save while drawing.
- Read the game from the frame. If the display needs something new, the simulation has to put it there.
- Threat red is only for attacks that cannot be blocked.
