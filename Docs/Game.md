# The game as built

What the Unreal version contains, with the id the code uses for each thing. The [design canon](../../../Game%20idea/README.md) explains why the game is the way it is. [Playing.md](../Playing.md) explains it to a player.

[A night](#a-night) | [Campaigns](#campaigns) | [Naves and difficulty](#naves-and-difficulty) | [Fighters](#fighters) | [Enemies](#enemies) | [Bosses](#bosses) | [Blessings](#blessings) | [Oaths](#oaths) | [Gear and growth](#gear-and-growth) | [Where the numbers live](#where-the-numbers-live) | [Differences from the canon](#differences-from-the-canon) | [Design limits](#design-limits) | [On the way](#on-the-way)

## A night

A night is a run of Watches. An ordinary Watch has three waves. Every third Watch has one wave and then a boss.

After each Watch, every fighter still in the night gets a piece of gear, picks a blessing and makes one choice: ring out and keep everything, or take an oath and go on. An oath makes the night harder for the whole party and raises the payout. Falling loses the money (tesserae) and all the night's gear except the one piece set aside as the purse. Experience is always kept.

In co-op, the oath with the most votes wins. A tie goes to the voter carrying the most tesserae. Players have 20 seconds to pick a blessing and 35 to vote. Anyone who misses the vote rings out. Solo Expanded nights have no timer.

The code calls these phases `hub`, `waiting` (co-op lobby), `breath` (pause before a wave), `wave`, `boon` (blessing), `choice` (ring out or oath) and `over`.

## Campaigns

| | Original | Expanded |
| --- | --- | --- |
| Length | 9 Watches | 12 Watches. Dawn can be claimed from Watch IX |
| Fighters | First three | All seven |
| Weapons | Base weapons only | Base and alternate |
| Blessings | First nine cards, three chords | All cards, five chords |
| Oaths | First six | All |
| Bosses | Chain-Warden at III, VI and IX | A choice of two at each boss Watch |
| Timers | Always on | Co-op only |

`FVigilFrame::Original` selects the campaign. Original reproduces the Three.js game exactly, including its random number stream, so treat it as frozen.

## Naves and difficulty

| Nave | What changes | Payout |
| --- | --- | --- |
| `gilded` | Dry floor, twelve lamps, no hazards | 1x |
| `drowned` | Water rises, slows steps and leaves fighters soaked | 1.4x |
| `burning` | Rivers of fire cross the floor, and healing falls by a quarter | 1.8x |

| Difficulty | Enemy health | Enemy damage | Payout |
| --- | --- | --- | --- |
| `lamplight` | 85% | 75% | 1x |
| `dusk` | 100% | 100% | 1.35x |
| `midnight` | 125% | 120% | 1.8x |
| `eclipse` | 150% | 140% | 2.5x |

Difficulty never changes attack timing. A lit lamp overhead speeds up stamina recovery, so losing lamps matters.

## Fighters

| Id | Person and class | Weapon | Skills on Q, E, R | Alternate weapon and its Q | Signature blessing |
| --- | --- | --- | --- | --- | --- |
| `martim` | Martim Anes, Kontaratos | Spear and round shield | `shield_rush`, `plant_standard`, `harvest` | `mattock`: `shoulder_break` | `carry_standard` |
| `toxotes` | Eudokia, Toxotes | Composite bow | `roll_shot`, `mark`, `rain` | `crossbow`: `pinning_roll` | `open_eye` |
| `kandelaptes` | Thekla, Kandelaptes | Lamp staff | `spill_oil`, `gold_leaf`, `raise_dome` | `codex`: `illuminate` | `spare_oil` |
| `varangian` | Ragna, Varangian | Long axe | `keel_splitter`, `iron_oath`, `shipbreaker` | | `paid_back` |
| `spatharios` | Niketas, Spatharios | Sabre and buckler | `needle_step`, `mirror_guard`, `silk_cut` | | `borrowed_blow` |
| `melodos` | Irene, Melodos | Bell mace and handbell | `peal`, `vespers`, `great_bell` | | `call_response` |
| `alchemist` | Yusuf, Alchemist | Fire siphon | `brine`, `flashpoint`, `wildfire` | | `two_tanks` |

Martim's id is his name. Every other fighter's id is their class. An alternate weapon changes the model in hand, the attacks, the defence and the Q skill. E, R, talents, health and speed stay with the class.

Each class has a three-hit light chain, a chargeable heavy, a close attack made from guard, a dodge, a flask and an execution on staggered enemies. The first three are the Original roster (`Vigil::FirstHero`).

## Enemies

| Id | Name | Role | Appears |
| --- | --- | --- | --- |
| `drowned_oarsman` | Drowned Oarsman | Basic melee | From the start |
| `cinder_archer` | Cinder Archer | Ranged. At most two per wave | From Watch I, wave 2 |
| `gilt_hound` | Gilt Hound | Fast leap | From Watch I, wave 2 |
| `bronze_sentinel` | Bronze Sentinel | Slow and heavy, with a three-hit chain and an unblockable stomp | From Watch I, wave 3 |
| `lamp_moth` | Lamp Moth | Drinks a lamp dark, then shields its allies. Interrupt it. At most one per wave | Expanded, from Watch II |
| `marble_mourner` | Marble Mourner | Freezes while watched and slows anyone near. At most two per wave | Expanded, from Watch IV |

## Bosses

| Watch | Default | Alternate | Flag for the alternate |
| --- | --- | --- | --- |
| III | `chain_warden` | `bellfounder` | `Bellfounder` |
| VI | `porphyry_empress` | `sounder` | `Sounding` |
| IX | `quadriga` | `horologist` | `Hour` |
| XII | `echo` | `keeper` | `Keeper` |

Each boss asks one question. New ones should too.

| Boss | How it is beaten |
| --- | --- |
| Chain-Warden | Dodge the hook sideways. Strike the taut chain to stagger him |
| Bellfounder | Step between the lit lanes. Strike the glowing rim to silence the second toll |
| Porphyry Empress | She splits in three. Only the true one has a gold reflection |
| Sounder | Follow the raised oar through the gap, then change sides for the second wave |
| Quadriga | Bait the charge into a marble pier. Break the horses' bridles to remove attacks |
| Horologist | Stand still in the dark crescent until the last star goes out |
| Echo | A copy of each fighter, with their weapon and blessings |
| Keeper of Lost Names | Catch the walking flame and carry it under a smoking lamp |

Practice offers all eight, plus `practice_post` (damage) and `guard_post` (blocking and dodging).

## Blessings

Each blessing belongs to a material. Three of one material wake its chord for the rest of the night.

| Material | Shared | Signature | Chord |
| --- | --- | --- | --- |
| `flame` | `ember_step`, `lit_edge`, `kindling`, `hot_wine` | `spare_oil` | Bonfire: burning enemies explode on death |
| `gold` | `gold_answer`, `last_leaf`, `gilders_hand`, `assay` | `carry_standard` | Golden Hour: shattering gold heals the party |
| `bronze` | `toll`, `deep_voice`, `aftersound`, `passing_bell` | `paid_back`, `call_response` | Every Bell: a stagger rings nearby enemies |
| `water` | `undertow`, `river_step`, `cool_blood`, `backwash` | `two_tanks` | Reflection: the third light hit repeats |
| `glass` | `cut_glass`, `starfall`, `clear_pane`, `thin_glass` | `open_eye`, `borrowed_blow` | Shardseek: shards seek the most wounded enemy |

Fighters see three cards, or two under Narrow Choice. The draw leans towards finishing a chord. A fighter's own signature is always the middle card after Watch III, and can return later. An Echo carries the blessings of the fighter it copies, so decide what a new one does in an Echo's hands, even if the answer is nothing.

Card text is `OffersById` in `VigilMenus.cpp`. The deck itself is `VigilDeck.h`.

## Oaths

| Kind | Oaths |
| --- | --- |
| Host: more or tougher enemies | `full_benches`, `two_captains`, `stone_nerves`, `quickening`, `twin_hounds`, `long_draw`, `honour_guard` |
| Gift: something for the enemy | `oil_on_water`, `second_breath`, `short_wick`, `all_at_once` |
| Burden: something taken from the party | `dry_throat`, `heavy_hands`, `lamp_tithe`, `shallow_cup`, `narrow_choice` |

Each adds 15 to 25% to the payout. `keep_vigil` adds 10% with no burden, and appears when no oaths are left. Offers mix kinds and reward sizes. The table is `Terms` in `VigilNight.cpp`.

## Gear and growth

- Six slots: weapon, head, body, hands, feet, charm. Weapons belong to one class. The other five slots are shared.
- Every piece exists in four grades: Plain, Worked, Gilded, Imperial. The top two carry a trait. Each copy can be improved three times.
- Four attributes: might, vigour, fervour, grace.
- Three talent paths per class with five tiles each. The level cap is 20.
- Up to twelve fighters per profile, with saved builds, dyes and appearance, and a stash shared between them.
- The narthex is the hub. Basil starts a night, Theodote runs the armoury, Zoe the talents and Miriam the market.

## Where the numbers live

| To change | Edit |
| --- | --- |
| Hero health, stamina, speed, skill cost and cooldown | `Kit()` in `VigilSkills.cpp` |
| Hero attack timing, reach, damage and stagger | `Weapon()` in `VigilSkills.cpp` |
| What a skill does | `MoveFor()` and the functions after it in `VigilSkills.cpp`, plus `VigilBoons.inl` |
| Enemy health, stagger, speed and wave cost | `Find()` in `VigilMonsters.cpp` |
| Enemy attack timing, reach and damage | The move tables at the top of `VigilMonsters.cpp` |
| Enemy decisions | `VigilEnemies.cpp` and the boss `.inl` files it includes |
| Wave size and mix, and when an enemy first appears | `Budget()` and `BeginWave()` in `VigilSim.cpp` |
| Scaling by difficulty and party size | `HealthScale()`, `SpawnHealth()` and `DamageScale()` in `VigilSim.cpp` |
| Payout | `UpdateRewards()` in `VigilNight.cpp`. The interface repeats the sum in `After()` in `VigilMenus.cpp`, so change both |
| Which cards are offered | `DrawBoons()` and `DrawOaths()` in `VigilNight.cpp` |
| Item stats and prices, talent names | `Content/Rules/*.json` |
| What a talent does | Search its id in `Source/Vigil`. The effect is always in code |
| Level curve, item traits, default looks | `VigilEconomy.cpp` |
| Floor bounds, piers and columns | `VigilArena.cpp` |

**The Original campaign shares many of these numbers and is frozen.** Before changing the first three fighters, the older enemies or the first nine blessings, read [Retune an attack](Recipes.md#retune-an-attack).

Code and displayed text sometimes repeat a number. After changing one, search for the old value in `Source/Vigil`, `Content/Rules` and [Playing.md](../Playing.md).

## Differences from the canon

The canon in `Game idea` is shared by every version and holds starting values. This version has moved on in these places:

| | Canon | Here |
| --- | --- | --- |
| Classes | Three, Varangian later | Seven |
| Bosses | Three and the Echo | Eight, two per boss Watch |
| Fighters per profile | Eight | Twelve |
| Signature blessings | None | One per class |
| Boss health bar | Bottom of the screen | Top |

Keep it that way round. Change the canon only for something every version should adopt.

## Design limits

From [02 World](../../../Game%20idea/02%20World.md) and [07 Look and sound](../../../Game%20idea/07%20Look%20and%20sound.md):

- Magic is made of the building: light, glass, gold, wax, water, bronze and ash. A spell is a material behaving impossibly.
- Colour is saved for power. The room is honey, grey and shadow. Saturated colour means magic, threat or reward.
- Readable beats pretty. Wind-ups must be legible in the busiest second of a four-player fight.
- The fight happens in a reflection of the nave. The real church is never damaged, and nothing is looted from it.
- Characters speak plainly. No mock-medieval speech.

## On the way

As of 23 December 2026, other agents were building the items below. Check `Saved/Next` before designing something similar. `Status.ps1` names any new id that has landed in the code but not on this page.

- A third weapon set for the first three fighters: sword and buckler, paired knives, censer (`Saved/Next/Third`).
- A narthex you can walk through, with voiced residents and a wall naming who first beat each boss (`Saved/Next/Narthex`, `Saved/Next/Voices`).
- Thirteen more blessings and two more oaths, which brings both to the canon's 40 and 18 (`Saved/Next/Chalice`).
- A third Watch VI boss, the Peacock of Chalke (`Saved/Next/Chalke`).
- New fighter animation and weapon placement (`Tools/Motion`).
