#include "VigilMenus.h"
#include "VigilHUD.h"
#include "VigilController.h"
#include "VigilProfile.h"
#include "VigilCombat.h"
#include "VigilSkills.h"
#include "VigilDeck.h"
#include "VigilDawn.h"
#include "VigilOrigin.h"

#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerState.h"
#include "HAL/PlatformTime.h"
#include "HAL/PlatformApplicationMisc.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

using namespace VigilUI;

namespace
{
    constexpr int32 RosterPageSize=6;
    constexpr int32 SavesPageSize=6;
    constexpr int32 GearPageSize=4;

    VigilUI::FRect StoragePane(bool Chest)
    {
        return {Chest?978.f:86.f,141,856,727};
    }

    VigilUI::FRect StorageRow(bool Chest,int32 Row)
    {
        return {StoragePane(Chest).X+26,259.f+133*Row,632,121};
    }

    struct FFighterText
    {
        const TCHAR* Id;
        const TCHAR* Class;
        const TCHAR* Player;
        const TCHAR* Portrait;
        const TCHAR* Role;
        const TCHAR* Light;
        const TCHAR* Heavy;
        const TCHAR* Close;
    };
    constexpr FFighterText Heroes[]={
        {TEXT("martim"),TEXT("Kontaratos"),TEXT("Martim Anes"),TEXT("martim"),TEXT("Vanguard"),TEXT("Thrust twice, then sweep"),TEXT("Drive the spear through a line"),TEXT("Thrust from guard")},
        {TEXT("toxotes"),TEXT("Toxotes"),TEXT("Eudokia"),TEXT("eudokia"),TEXT("Archer"),TEXT("Fire on the move, then loose a pair"),TEXT("Draw a piercing glass arrow"),TEXT("Shove with the bow")},
        {TEXT("kandelaptes"),TEXT("Kandelaptes"),TEXT("Thekla"),TEXT("thekla"),TEXT("Lamplighter"),TEXT("Cast two embers and a fireburst"),TEXT("Hurl a ball of spreading fire"),TEXT("Sweep with the staff")},
        {TEXT("varangian"),TEXT("Varangian"),TEXT("Ragna"),TEXT("ragna"),TEXT("Axe bearer"),TEXT("Cut twice, then strike from above"),TEXT("Sweep a broad arc with the axe"),TEXT("Drive back with the haft")},
        {TEXT("spatharios"),TEXT("Spatharios"),TEXT("Niketas"),TEXT("niketas"),TEXT("Duelist"),TEXT("Slash, cut back, then draw blood"),TEXT("Step into a narrow thrust"),TEXT("Strike with the buckler")},
        {TEXT("melodos"),TEXT("Melodos"),TEXT("Irene"),TEXT("irene"),TEXT("Cantor"),TEXT("Swing twice and ring the floor"),TEXT("Crush the ground around you"),TEXT("Check with the bell")},
        {TEXT("alchemist"),TEXT("Alchemist"),TEXT("Yusuf"),TEXT("yusuf"),TEXT("Fire keeper"),TEXT("Pump twice, then fan three jets"),TEXT("Launch a bursting fire pot"),TEXT("Shove with the stock")}
    };
    const FFighterText& Info(FName Id)
    {
        for (const FFighterText& HeroInfo : Heroes) if (Id==HeroInfo.Id) return HeroInfo;
        return Heroes[0];
    }
    FName AlternateSet(FName Kind)
    {
        if (Kind==TEXT("martim")) return TEXT("mattock");
        if (Kind==TEXT("toxotes")) return TEXT("crossbow");
        if (Kind==TEXT("kandelaptes")) return TEXT("codex");
        return NAME_None;
    }
    struct FHandling
    {
        const TCHAR* Tap;
        const TCHAR* Charged;
        const TCHAR* Check;
    };
    FHandling Handling(FName Kind,FName WeaponSet)
    {
        if (WeaponSet==TEXT("mattock"))
            return {TEXT("Carve three wide cuts"),TEXT("Slam the floor to stagger foes"),TEXT("Shove with the haft")};
        if (WeaponSet==TEXT("crossbow"))
            return {TEXT("Fire a bolt, then reload"),TEXT("Fire a piercing quarrel"),TEXT("Strike with the stock")};
        if (WeaponSet==TEXT("codex"))
            return {TEXT("Trace glass script, then ignite it"),TEXT("Trace a piercing glass page"),TEXT("Check with a glass plane")};
        const auto& Owner=Info(Kind);
        return {Owner.Light,Owner.Heavy,Owner.Close};
    }
    FString WeaponArt(FName Kind,FName WeaponSet,int32 Tier)
    {
        const int32 Grade=FMath::Clamp(Tier-1,0,3);
        if (WeaponSet.IsNone() && (Kind==TEXT("martim") || Kind==TEXT("toxotes") || Kind==TEXT("kandelaptes")))
        {
            if (!Grade) return TEXT("prop_")+Kind.ToString();
            return TEXT("item_")+FVigilProfile::WeaponId(Kind,Grade).ToString();
        }
        const FName Family=WeaponSet.IsNone()?Kind:WeaponSet;
        return TEXT("prop_")+Family.ToString()+TEXT("_")+FString::FromInt(Grade);
    }
    const FVigilItem* PrimaryWeapon(const FVigilProfile& Account,const FVigilFighter& Owner)
    {
        const auto* Gear=Owner.FindGear(Owner.Equipped.FindRef(TEXT("weapon")));
        return Gear?Account.Definition(Gear->Id):nullptr;
    }
    FName EquippedSet(const FVigilProfile& Account,const FVigilFighter& Owner)
    {
        const auto* Entry=PrimaryWeapon(Account,Owner);
        return Entry?Entry->WeaponSet:NAME_None;
    }
    bool OriginalHero(FName Kind)
    {
        return Kind==TEXT("martim") || Kind==TEXT("toxotes") || Kind==TEXT("kandelaptes");
    }
    const TCHAR* OriginalWeapon(FName Kind)
    {
        if (Kind==TEXT("martim")) return TEXT("Spear and shield");
        if (Kind==TEXT("toxotes")) return TEXT("Bow");
        return TEXT("Lamp staff");
    }
    struct FWeaponCycle
    {
        int32 Count=0, NextIndex=0;
        const FVigilItem* Next=nullptr;
    };
    FWeaponCycle WeaponCycle(const FVigilProfile& Account,const FVigilFighter& Owner)
    {
        // The original family is first in the catalogue, followed by each
        // refit family. Keep the matching grade and show one alternative
        // at a time so another family does not narrow the comparison.
        const auto* Worn=PrimaryWeapon(Account,Owner);
        const int32 Grade=Worn?Worn->Tier:1;
        TArray<const FVigilItem*,TInlineAllocator<3>> Options;
        for (const auto& Entry:Account.Items)
            if (Entry.Hero==Owner.Hero && Entry.Slot==TEXT("weapon") && Entry.Tier==Grade)
                Options.Add(&Entry);
        FWeaponCycle Out;
        Out.Count=Options.Num();
        const int32 Current=Options.IndexOfByKey(Worn);
        if (Current!=INDEX_NONE && Out.Count>1)
        {
            Out.NextIndex=(Current+1)%Out.Count;
            Out.Next=Options[Out.NextIndex];
        }
        return Out;
    }
    constexpr const TCHAR* Actions[]={
        TEXT("forward"),TEXT("left"),TEXT("back"),TEXT("right"),TEXT("sprint"),TEXT("attack"),TEXT("guard"),
        TEXT("dodge"),TEXT("lock"),TEXT("q"),TEXT("e"),TEXT("r"),TEXT("flask"),TEXT("interact"),TEXT("heavy")
    };
    struct FPadRole
    {
        const TCHAR* Button;
        const TCHAR* Label;
        const TCHAR* Purpose;
    };
    constexpr FPadRole PadRoles[]={
        {TEXT("Gamepad_RightShoulder"),TEXT("RB"),TEXT("Strike")},
        {TEXT("Gamepad_RightTrigger"),TEXT("RT"),TEXT("Charge heavy")},
        {TEXT("Gamepad_LeftShoulder"),TEXT("LB"),TEXT("Guard or aim")},
        {TEXT("Gamepad_FaceButton_Right"),TEXT("B"),TEXT("Dodge")},
        {TEXT("Gamepad_RightThumbstick"),TEXT("R3"),TEXT("Lock on")},
        {TEXT("Gamepad_LeftThumbstick"),TEXT("L3"),TEXT("Sprint")},
        {TEXT("Gamepad_DPad_Up"),TEXT("D-pad up"),TEXT("Drink flask")},
        {TEXT("Gamepad_FaceButton_Left"),TEXT("X"),TEXT("Interact or revive")},
        {TEXT("Gamepad_LeftTrigger"),TEXT("LT"),TEXT("Skill modifier")},
        {TEXT("Gamepad_FaceButton_Top"),TEXT("Y"),TEXT("Second skill button")}
    };
    const FPadRole* PadRole(FName Button)
    {
        for (const auto& Role:PadRoles) if (Button==Role.Button) return &Role;
        return nullptr;
    }
    FString PadAssignment(const FVigilSettings& S,int32 Slot)
    {
        const FPadRole& Logical=PadRoles[Slot];
        const auto* Actual=PadRole(S.PadKeys.FindRef(Logical.Button));
        return Actual?Actual->Label:Logical.Label;
    }
    FString PadHint(const FVigilSettings& S,FName Action)
    {
        // The three chords travel with both physical buttons. Face B and
        // D-pad up still mean back and up in menus, whatever they do here.
        constexpr int32 Mapping[]={-1,-1,-1,-1,5,0,2,3,4,7,9,3,6,7,1};
        static_assert(UE_ARRAY_COUNT(Mapping)==UE_ARRAY_COUNT(Actions));
        for (int32 I=0;I<int32(UE_ARRAY_COUNT(Actions));++I) if (Actions[I]==Action)
        {
            if (Mapping[I]<0) return TEXT("Left stick");
            const FString Button=PadAssignment(S,Mapping[I]);
            return I>=9 && I<=11?PadAssignment(S,8)+TEXT(" + ")+Button:Button;
        }
        return TEXT("—");
    }
    constexpr const TCHAR* Slots[]={TEXT("weapon"),TEXT("head"),TEXT("body"),TEXT("hands"),TEXT("feet"),TEXT("charm")};
    struct FNaveText {const TCHAR* Id; const TCHAR* Why; float Multiplier;};
    constexpr FNaveText Naves[]={
        {TEXT("gilded"),TEXT("Dry marble, twelve lamps and no hazards."),1.f},
        {TEXT("drowned"),TEXT("Rising water slows your steps and leaves you soaked."),1.4f},
        {TEXT("burning"),TEXT("Rivers of fire sweep the floor. Healing falls by a quarter."),1.8f}
    };
    constexpr const TCHAR* DifficultyNames[]={TEXT("lamplight"),TEXT("dusk"),TEXT("midnight"),TEXT("eclipse")};
    constexpr const TCHAR* Graphics[]={TEXT("low"),TEXT("medium"),TEXT("high"),TEXT("ultra")};
    constexpr float DifficultyLoot[]={1.f,1.35f,1.8f,2.5f};
    constexpr int32 HPScale[]={85,100,125,150}, DamageScale[]={75,100,120,140};
    struct FTrialText
    {
        const TCHAR* Id;
        const TCHAR* Title;
        const TCHAR* Icon;
        const TCHAR* Watch;
        const TCHAR* Advice;
    };
    constexpr FTrialText Trials[]={
        {TEXT("practice_post"),TEXT("Practice post"),TEXT("i_practice"),TEXT("Untimed"),
            TEXT("Build stagger, then land a heavy blow. Rest for five seconds to restore health and flasks and start a fresh combo.")},
        {TEXT("guard_post"),TEXT("Guard post"),TEXT("i_trial_guard"),TEXT("Untimed"),
            TEXT("Guard just before the ivory sweep lands. Dodge the red slam, then strike back.")},
        {TEXT("chain_warden"),TEXT("Chain-Warden"),TEXT("i_trial_warden"),TEXT("Watch III"),
            TEXT("Dodge the hook sideways. If the chain catches you, strike the taut chain to break free.")},
        {TEXT("bellfounder"),TEXT("Bellfounder"),TEXT("i_trial_founder"),TEXT("Watch III"),
            TEXT("Step between the lit lanes. Strike the glowing rim to silence the echo.")},
        {TEXT("porphyry_empress"),TEXT("Porphyry Empress"),TEXT("i_trial_empress"),TEXT("Watch VI"),
            TEXT("Look down when the court divides. The true Empress casts a gold reflection on the marble.")},
        {TEXT("sounder"),TEXT("Sounder"),TEXT("i_sounder"),TEXT("Watch VI"),
            TEXT("Follow the raised oar through the gap. Change sides for the second wave, then strike.")},
        {TEXT("quadriga"),TEXT("Quadriga"),TEXT("i_trial_quadriga"),TEXT("Watch IX"),
            TEXT("Draw the charge toward a marble pier. Step aside at the last moment and strike during the recovery.")},
        {TEXT("horologist"),TEXT("Horologist"),TEXT("i_trial_hour"),TEXT("Watch IX"),
            TEXT("Stand still in the crescent until the last star goes out. Strike when the clock stops.")},
        {TEXT("echo"),TEXT("Echo"),TEXT("i_trial_echo"),TEXT("Watch XII"),
            TEXT("Face a reflection of your own class. Bait a heavy attack, dodge through it and punish the opening.")},
        {TEXT("keeper"),TEXT("Keeper"),TEXT("i_trial_keeper"),TEXT("Watch XII"),
            TEXT("Catch the walking flame. Carry it beneath a smoking lamp to restore the lost name and stagger the Keeper.")}
    };
    const FTrialText& TrialFor(FName Id)
    {
        for (const auto& Trial:Trials) if (Id==Trial.Id) return Trial;
        return Trials[0];
    }
    constexpr const TCHAR* TalentsFallback[]={TEXT("guard"),TEXT("heavy"),TEXT("gold")};
    int32 NaveIndex(FName Id) { return Id==TEXT("burning")?2:Id==TEXT("drowned")?1:0; }
    int32 DifficultyIndex(FName Id) { for (int32 I=0;I<4;++I) if (Id==DifficultyNames[I]) return I; return 0; }
    FString Indexed(const TCHAR* Verb,int32 I) { return FString(Verb)+TEXT(" ")+FString::FromInt(I); }
    FString Number(int32 I) { return FString::FromInt(I); }
    struct FLocalRecap
    {
        int32 Watch;
        FName Outcome;
        bool Recorded;
    };
    FLocalRecap RecapFor(const FVigilFrame& D,const FVigilNightResult& R)
    {
        const auto* Me=D.Local();
        const bool Recorded=!D.NightId.IsEmpty() && (R.Id==D.NightId ||
            R.Id==FString::Printf(TEXT("%s_%d"),*D.NightId,D.LocalId));
        return {Recorded?R.Watch:Me?Me->SettlementWatch(D.Watch):D.Watch,
                Recorded?R.Outcome:Me?Me->SettlementOutcome(D.Result):D.Result,Recorded};
    }

    bool CheckLocalRecap()
    {
        // No receipt yet, or a receipt for the previous seat in this room.
        // A companion reaching dawn cannot upgrade an earlier settlement.
        FVigilFrame D;
        D.NightId=TEXT("LocalReview"); D.LocalId=2; D.Watch=12; D.Result=TEXT("dawn");
        auto& Me=D.Bodies.AddDefaulted_GetRef();
        Me.Kind=TEXT("martim"); Me.Id=2; Me.RungOut=true; Me.RungWatch=8;
        FVigilNightResult R;
        R.Id=TEXT("LocalReview_1"); R.Outcome=TEXT("dawn"); R.Watch=12;
        const auto Early=RecapFor(D,R);
        if (Early.Recorded || Early.Watch!=8 || Early.Outcome!=TEXT("rang_out")) return false;
        Me.RungWatch=10;
        if (RecapFor(D,R).Outcome!=TEXT("rang_out")) return false;
        Me.RungDawn=true;
        D.Result=TEXT("fell");
        if (RecapFor(D,R).Outcome!=TEXT("dawn")) return false;
        Me.RungDawn=Me.RungOut=false; Me.Out=true; Me.RungWatch=6;
        D.Result=TEXT("dawn");
        const auto Fallen=RecapFor(D,R);
        if (Fallen.Watch!=6 || Fallen.Outcome!=TEXT("fell")) return false;
        R.Id=TEXT("LocalReview_2"); R.Watch=9; R.Outcome=TEXT("rang_out");
        const auto Receipt=RecapFor(D,R);
        return Receipt.Recorded && Receipt.Watch==9 && Receipt.Outcome==TEXT("rang_out");
    }

    bool IsRoomCode(const FString& Value)
    {
        if (Value.Len()!=5) return false;
        for (const TCHAR Ch:Value)
        {
            const TCHAR Letter=FChar::ToUpper(Ch);
            if (Letter<TEXT('A') || Letter>TEXT('Z')) return false;
        }
        return true;
    }
    FString Mult(float N) { return FString::Printf(TEXT("×%.2f"),N); }
    FString GradeName(const FVigilItem& Item,int32 Rank) { return Item.Name+(Rank>0 ? TEXT(" +")+Number(Rank):FString()); }
    FString TileId(int32 Path,int32 I) { return FString::Printf(TEXT("tile %d %d"),Path,I); }
    FString ShortName(const FVigilProfile& Data,FName Id)
    {
        const FVigilItem* D=Data.Definition(Id);
        return D?D->Name:Human(Id);
    }
    const FVigilFighter* Saved(const FVigilProfile& Data,FName Hero)
    {
        if (Data.Roster.IsValidIndex(Data.Active) && Data.Current().Hero==Hero) return &Data.Current();
        return Data.Roster.FindByPredicate([Hero](const FVigilFighter& F){ return F.Hero==Hero; });
    }

    // The server decides which rewards are available on this Watch. These
    // IDs also select each mosaic, its confirmation and its smaller HUD seal.
    struct FOffer
    {
        const TCHAR* Id;
        const TCHAR* Group;
        const TCHAR* Title;
        const TCHAR* Description;
        int32 Bonus=0;
    };
    constexpr FOffer OffersById[]={
        {TEXT("ember_step"),TEXT("Flame"),TEXT("Ember Step"),TEXT("Leave a trail of fire behind each dodge.")},
        {TEXT("lit_edge"),TEXT("Flame"),TEXT("Lit Edge"),TEXT("Heavy blows ignite foes. A heavy that already ignites burns for 2 s longer.")},
        {TEXT("kindling"),TEXT("Flame"),TEXT("Kindling"),TEXT("Deal 25% more damage to burning enemies.")},
        {TEXT("gold_answer"),TEXT("Gold"),TEXT("Gold Answer"),TEXT("Gild on a perfect guard or a last-second dodge with bow, crossbow or siphon.")},
        {TEXT("last_leaf"),TEXT("Gold"),TEXT("Last Leaf"),TEXT("Gain a 40-point shield below 30% health, once per Watch.")},
        {TEXT("gilders_hand"),TEXT("Gold"),TEXT("Gilder’s Hand"),TEXT("The third blow of a chain gilds one enemy.")},
        {TEXT("toll"),TEXT("Bronze"),TEXT("Toll"),TEXT("Heavy hits ring foes. They take 35% more stagger for 5 s.")},
        {TEXT("deep_voice"),TEXT("Bronze"),TEXT("Deep Voice"),TEXT("Fill the stagger bar 20% faster.")},
        {TEXT("aftersound"),TEXT("Bronze"),TEXT("Aftersound"),TEXT("Fully charged heavies send out a ring of sound.")},
        {TEXT("undertow"),TEXT("Water"),TEXT("Undertow"),TEXT("Your third light hit soaks one foe for 6 s and pulls them 1.2 m. Bosses resist the pull.")},
        {TEXT("river_step"),TEXT("Water"),TEXT("River Step"),TEXT("Dodge 12.5% farther on dry ground and 25% farther while soaked.")},
        {TEXT("cool_blood"),TEXT("Water"),TEXT("Cool Blood"),TEXT("Hit a soaked foe with your weapon to regain 8 stamina, once every 2 s.")},
        {TEXT("cut_glass"),TEXT("Glass"),TEXT("Cut Glass"),TEXT("Add 8 percentage points to your weapon’s critical hit chance.")},
        {TEXT("starfall"),TEXT("Glass"),TEXT("Starfall"),TEXT("A weapon critical hit fires two shards for 5 damage each, once per second.")},
        {TEXT("clear_pane"),TEXT("Glass"),TEXT("Clear Pane"),TEXT("A perfect guard or last-moment dodge fires three shards for 5 damage each, once every 2 s.")},
        {TEXT("hot_wine"),TEXT("Flame"),TEXT("Hot Wine"),TEXT("Finish a flask to deal 25 fire damage and push back foes within 3.5 m. Bosses stand firm.")},
        {TEXT("assay"),TEXT("Gold"),TEXT("Assay"),TEXT("Shatter gold to deal 20 extra damage to that foe, once per foe every 5 s.")},
        {TEXT("passing_bell"),TEXT("Bronze"),TEXT("Passing Bell"),TEXT("An execution readies your first skill and gives 15 fervour, once every 5 s.")},
        {TEXT("backwash"),TEXT("Water"),TEXT("Backwash"),TEXT("Hit an already soaked foe with a skill to cut its cooldown by 1.5 s, once per cast.")},
        {TEXT("thin_glass"),TEXT("Glass"),TEXT("Thin Glass"),TEXT("Deal 15% more weapon damage within 4 m. Take 10% more damage from attacks.")},
        {TEXT("carry_standard"),TEXT("Gold"),TEXT("Carry the Standard"),TEXT("Your standard follows you for 9 s. Its reach falls from 5 m to 4 m.")},
        {TEXT("open_eye"),TEXT("Glass"),TEXT("Open Eye"),TEXT("A last-moment dodge marks the attacker for 4 s, once every 10 s.")},
        {TEXT("spare_oil"),TEXT("Flame"),TEXT("Spare Oil"),TEXT("Your first skill holds two charges at the usual cost. They refill one at a time.")},
        {TEXT("paid_back"),TEXT("Bronze"),TEXT("Paid Back"),TEXT("Trade blows, then land a weapon hit within 3 s to heal 40% of the wound, up to 25 health.")},
        {TEXT("borrowed_blow"),TEXT("Glass"),TEXT("Borrowed Blow"),TEXT("Your next riposte adds the damage you parried, up to 30 extra damage.")},
        {TEXT("call_response"),TEXT("Bronze"),TEXT("Call and Response"),TEXT("Peal heals you and allies within 8 m for 3 per foe rung, up to 12 health.")},
        {TEXT("two_tanks"),TEXT("Water"),TEXT("Two Tanks"),TEXT("Each dodge switches your ordinary jets between fire and brine. Skills keep their element.")},
        {TEXT("full_benches"),TEXT("Host"),TEXT("Full Benches"),TEXT("Face 30% more enemies."),20},
        {TEXT("two_captains"),TEXT("Host"),TEXT("Two Captains"),TEXT("An extra elite rises in every Watch."),25},
        {TEXT("oil_on_water"),TEXT("Gift"),TEXT("Oil on the Water"),TEXT("Fallen enemies leave pools of fire."),20},
        {TEXT("second_breath"),TEXT("Gift"),TEXT("Second Breath"),TEXT("The last enemy of each wave rises again."),15},
        {TEXT("dry_throat"),TEXT("Burden"),TEXT("Dry Throat"),TEXT("Carry one fewer flask."),20},
        {TEXT("heavy_hands"),TEXT("Burden"),TEXT("Heavy Hands"),TEXT("Spend 40% more stamina on each dodge."),15},
        {TEXT("short_wick"),TEXT("Gift"),TEXT("Short Wick"),TEXT("Four lamps go dark at the start of each Watch."),15},
        {TEXT("stone_nerves"),TEXT("Host"),TEXT("Stone Nerves"),TEXT("Ordinary foes take 20% more stagger to break."),15},
        {TEXT("shallow_cup"),TEXT("Burden"),TEXT("Shallow Cup"),TEXT("Flasks restore 25% less health."),20},
        {TEXT("quickening"),TEXT("Host"),TEXT("Quickening"),TEXT("Ordinary waves can overlap after 30 seconds instead of 60."),15},
        {TEXT("twin_hounds"),TEXT("Host"),TEXT("Twin Hounds"),TEXT("Two extra Gilt Hounds join each Watch’s first wave."),20},
        {TEXT("long_draw"),TEXT("Host"),TEXT("Long Draw"),TEXT("An extra Cinder Archer opens each Watch."),15},
        {TEXT("lamp_tithe"),TEXT("Burden"),TEXT("Lamp Tithe"),TEXT("Give up 20 fervour at the start of each Watch."),15},
        {TEXT("all_at_once"),TEXT("Gift"),TEXT("All at Once"),TEXT("One more foe can attack at once. In a party of three or four, two more can attack."),25},
        {TEXT("honour_guard"),TEXT("Host"),TEXT("Honour Guard"),TEXT("Four Oarsmen escort each boss and share its XP."),20},
        {TEXT("narrow_choice"),TEXT("Burden"),TEXT("Narrow Choice"),TEXT("Choose from two blessings instead of three. You still get three oaths."),20},
        {TEXT("keep_vigil"),TEXT("Vigil"),TEXT("Keep the vigil"),TEXT("Continue with no new burden."),10},
    };
    struct FChordText
    {
        const TCHAR* Group;
        const TCHAR* Title;
        const TCHAR* Effect;
        const TCHAR* Icon;
    };
    constexpr FChordText Chords[]={
        {TEXT("Flame"),TEXT("Bonfire"),TEXT("Burning enemies explode on death."),TEXT("i_chord_flame")},
        {TEXT("Gold"),TEXT("Golden Hour"),TEXT("Shatter gold to heal the party for 8, once every 3 s."),TEXT("i_chord_gold")},
        {TEXT("Bronze"),TEXT("Every Bell"),TEXT("Staggering one enemy rings nearby foes."),TEXT("i_chord_bronze")},
        {TEXT("Water"),TEXT("Reflection"),TEXT("The third light hit echoes after 0.5 s, striking up to four foes."),TEXT("i_chord_water")},
        {TEXT("Glass"),TEXT("Shardseek"),TEXT("Shards seek the most wounded foe in sight within 10 m."),TEXT("i_chord_glass")},
    };
    constexpr int32 ChordSize=3;
    const TCHAR* OfferEffect(const FOffer& Offer,bool bOriginal)
    {
        if (bOriginal)
        {
            const FName Id(Offer.Id);
            if (Id==TEXT("lit_edge")) return TEXT("Heavy blows set foes on fire.");
            if (Id==TEXT("gold_answer")) return TEXT("Perfect guards gild foes for 6 s. A heavy hit shatters gold, hurting nearby foes.");
            if (Id==TEXT("aftersound")) return TEXT("Fully charged heavies deal 15 damage and 15 stagger in a 3.2 m ring.");
            if (Id==TEXT("ember_step")) return TEXT("Each dodge leaves fire for 2.5 s. It deals 10 damage per second.");
        }
        return Offer.Description;
    }
    const TCHAR* ChordEffect(const FChordText& Chord,FName State,bool bOriginal)
    {
        if (bOriginal)
        {
            if (FCString::Strcmp(Chord.Group,TEXT("Flame"))==0)
                return TEXT("Burning deaths deal 25 damage within 2.6 m and can chain.");
            if (FCString::Strcmp(Chord.Group,TEXT("Bronze"))==0)
                return TEXT("Staggering a foe rings enemies within 6 m.");
            if (FCString::Strcmp(Chord.Group,TEXT("Gold"))==0)
                return State==TEXT("burning")?TEXT("Every gold shatter heals the party for 6."):TEXT("Every gold shatter heals the party for 8.");
        }
        if (State==TEXT("burning") && FCString::Strcmp(Chord.Group,TEXT("Gold"))==0)
            return TEXT("Shatter gold to heal the party for 6, once every 3 s.");
        return Chord.Effect;
    }
    // A fighter can take any common boon and their own signature.
    constexpr int32 AllBoons=UE_ARRAY_COUNT(VigilDeck::Cards)-UE_ARRAY_COUNT(Heroes)+1;
    FString ChordDetail(const FChordText& Chord,const FVigilBody& Body,FName State,bool bOriginal,FName Picking=NAME_None)
    {
        FString Detail=ChordEffect(Chord,State,bOriginal);
        if (bOriginal) return Detail;
        const auto Has=[&](FName Id){ return Id==Picking || Body.Boons.Contains(Id); };
        if (FCString::Strcmp(Chord.Group,TEXT("Gold"))==0 && !Has(TEXT("gold_answer")) && !Has(TEXT("gilders_hand")) &&
            !Body.Build.Talents.Contains(TEXT("gild_burst")) && !Body.Build.Talents.Contains(TEXT("fourth_bell")))
            Detail+=TEXT(" Your flask gilds a visible foe within 12 m.");
        if (FCString::Strcmp(Chord.Group,TEXT("Glass"))==0 && !Has(TEXT("starfall")) && !Has(TEXT("clear_pane")))
            Detail+=TEXT(" A weapon critical fires one shard per second.");
        return Detail;
    }
    const FChordText& ChordFor(const FString& Material)
    {
        for (const auto& Chord:Chords) if (Material==Chord.Group) return Chord;
        return Chords[0];
    }
    const FOffer* FindOffer(FName Id)
    {
        for (const FOffer& O:OffersById) if (Id==O.Id) return &O;
        return nullptr;
    }
    int32 InChord(const FVigilBody& FighterBody,const FString& Group,FString* Titles=nullptr)
    {
        const FName Material(*Group.ToLower());
        if (Titles) for (const auto& Card:VigilDeck::Cards)
        {
            if (Material!=Card.Group || !FighterBody.Boons.Contains(Card.Id)) continue;
            const auto* O=FindOffer(Card.Id);
            if (!O) continue;
            if (!Titles->IsEmpty()) *Titles+=TEXT("   ·   ");
            *Titles+=O->Title;
        }
        return VigilDeck::Count(FighterBody.Boons,Material);
    }
    int32 After(const FVigilFrame& D,const FVigilBody& Player,const FOffer& Term)
    {
        if (D.Original) return VigilOrigin::Forecast(D,Player.BaseLoot,FName(Term.Id));
        // Mirror UpdateRewards in draw order. Reconstructing BaseLoot from
        // rounded currency, or adding the bonus after scaling, can move a
        // half-tessera to the wrong side of the server's rounding boundary.
        const float S=Naves[NaveIndex(D.State)].Multiplier*DifficultyLoot[DifficultyIndex(D.Difficulty)];
        float Bonus=1.f+.15f*(D.Watch+1);
        for (const FName Id:D.Oaths)
        {
            const auto* O=FindOffer(Id);
            Bonus+=O?float(O->Bonus)/100.f:.20f;
        }
        Bonus+=float(Term.Bonus)/100.f;
        const float Premium=(D.Watch+1)%3==0 ? 1.2f : 1.f;
        const float Rate=S*Bonus*Premium;
        return FMath::RoundToInt(Player.BaseLoot*Rate);
    }
}

FString VigilUI::Human(FName Id)
{
    if (Id.IsNone()) return FString();
    // Echo segments identify the mirrored class. Martim's internal hero id
    // is his given name, while his class is Kontaratos.
    if (Vigil::Hero(Id)) return Info(Id).Class;
    if (Id==TEXT("chain_warden")) return TEXT("The Chain-Warden");
    if (Id==TEXT("bellfounder")) return TEXT("The Bellfounder");
    if (Id==TEXT("sounder")) return TEXT("The Sounder of the Bosporus");
    if (Id==TEXT("porphyry_empress")) return TEXT("The Porphyry Empress");
    if (Id==TEXT("quadriga")) return TEXT("The Quadriga");
    if (Id==TEXT("horologist")) return TEXT("The Horologist");
    if (Id==TEXT("keeper")) return TEXT("The Keeper of Lost Names");
    if (Id==TEXT("echo")) return TEXT("The Echo");
    if (const FOffer* O=FindOffer(Id)) return O->Title;
    FString S=Id.ToString().ToLower().Replace(TEXT("_"),TEXT(" "));
    for (int32 I=0;I<S.Len();++I) if (I==0 || S[I-1]==TEXT(' ')) S[I]=FChar::ToUpper(S[I]);
    return S;
}

FString VigilUI::Roman(int32 N)
{
    static constexpr const TCHAR* Values[]={TEXT(""),TEXT("I"),TEXT("II"),TEXT("III"),TEXT("IV"),TEXT("V"),TEXT("VI"),TEXT("VII"),TEXT("VIII"),TEXT("IX"),TEXT("X"),TEXT("XI"),TEXT("XII")};
    return N>=1 && N<=12 ? FString(Values[N]) : FString::FromInt(N);
}

FString VigilUI::Seal(FName Kind) { return FString(TEXT("s_"))+FString(Info(Kind).Class).ToLower(); }
FString VigilUI::Portrait(FName Kind) { return FString(TEXT("p_"))+Info(Kind).Portrait; }
FString VigilUI::SkillIcon(FName Move)
{
    static constexpr const TCHAR* NewIcons[][2]={
        {TEXT("keel_splitter"),TEXT("axe_drive")},{TEXT("iron_oath"),TEXT("axe_guard")},{TEXT("shipbreaker"),TEXT("axe_winter")},
        {TEXT("needle_step"),TEXT("sabre_cut")},{TEXT("mirror_guard"),TEXT("sabre_counter")},{TEXT("silk_cut"),TEXT("sabre_dawn")},
        {TEXT("peal"),TEXT("bell_wave")},{TEXT("vespers"),TEXT("bell_heal")},{TEXT("great_bell"),TEXT("bell_choir")},
        {TEXT("brine"),TEXT("vial_spray")},{TEXT("flashpoint"),TEXT("vial_pool")},{TEXT("wildfire"),TEXT("vial_fire")}
    };
    for (const auto& Pair:NewIcons) if (Move==Pair[0]) return FString(TEXT("i_"))+Pair[1];
    return TEXT("i_")+Move.ToString();
}

FString VigilUI::ItemArt(const FVigilItem& Item)
{
    if (Item.Slot==TEXT("weapon") && !Item.Hero.IsNone() && (!Item.WeaponSet.IsNone() ||
        (Item.Hero!=TEXT("martim") && Item.Hero!=TEXT("toxotes") && Item.Hero!=TEXT("kandelaptes"))))
        return WeaponArt(Item.Hero,Item.WeaponSet,Item.Tier);
    return TEXT("item_")+Item.Id.ToString();
}

FString VigilUI::KeyName(FName Key)
{
    if (Key==EKeys::LeftMouseButton.GetFName()) return TEXT("LMB");
    if (Key==EKeys::RightMouseButton.GetFName()) return TEXT("RMB");
    if (Key==EKeys::MiddleMouseButton.GetFName()) return TEXT("MMB");
    if (Key==EKeys::SpaceBar.GetFName()) return TEXT("Space");
    if (Key==EKeys::LeftShift.GetFName()) return TEXT("Shift");
    if (Key==EKeys::LeftControl.GetFName()) return TEXT("Ctrl");
    if (Key==EKeys::Escape.GetFName()) return TEXT("Esc");
    if (Key.IsNone()) return TEXT("—");
    return FKey(Key).GetDisplayName().ToString();
}

FLinearColor VigilUI::Dye(const FString& Id)
{
    if (Id==TEXT("Madder")) return Ink(0x9F4138);
    if (Id==TEXT("Ochre")) return Ink(0xD19937);
    if (Id==TEXT("Pine")) return Ink(0x497D61);
    if (Id==TEXT("Indigo")) return Ink(0x405796);
    if (Id==TEXT("Tyrian")) return Ink(0xA33263);
    if (Id==TEXT("Peacock")) return Ink(0x2B8996);
    return Bronze;
}

const FVigilBody* VigilUI::Spectatee(const FVigilFrame& Data)
{
    const FVigilBody* Local=Data.Local();
    if (Local && !Local->Out && !Local->RungOut) return Local;
    for (const FVigilBody& B:Data.Bodies) if (B.IsHero() && B.Live()) return &B;
    return Local;
}

bool FVigilMenus::IsMenu() const
{
    if (Account().bLoadFailed) return true;
    if (Page==TEXT("fight")) return false;
    if (Frame().Fighting() && Page!=TEXT("settings") && Page!=TEXT("pause") && Page!=TEXT("result")) return false;
    return true;
}

FName FVigilMenus::Preview() const
{
    if (Account().bLoadFailed) return NAME_None;
    if (Page==TEXT("fighters")) return Hero;
    if ((Page==TEXT("mirror") || Page==TEXT("customise") || Page==TEXT("practice") || Page==TEXT("refit")) &&
        Account().Roster.IsValidIndex(Account().Active)) return Fighter().Hero;
    return NAME_None;
}

bool FVigilMenus::CanTurn() const
{
    return !bEditing && Dialog.Action.IsEmpty() && !bStarting && Section!=TEXT("guide") && !Preview().IsNone();
}

bool FVigilMenus::CanInspect() const
{
    return Page==TEXT("fighters") || Page==TEXT("customise") || (Page==TEXT("mirror") && Section!=TEXT("dress"));
}

bool FVigilMenus::InspectFace() const { return CanInspect() && bPortraitView; }

void FVigilMenus::TurnHint()
{
    if (Page==TEXT("practice") || Page==TEXT("refit")) return; // Included in the footer.
    const bool Picking=Page==TEXT("fighters");
    const float X=Picking?847.f:InspectFace()?1240.f:913.f,Y=Picking?1055.f:1024.f;
    const FString Help=bPad?TEXT("Right stick to turn   ·   R3 to reset"):
        bMouse?TEXT("Drag to turn   ·   Double-click to reset"):TEXT("Drag or use Z / C to turn   ·   X to reset");
    const float W=FMath::Min(474.f,Width(Help,19,Strong)+34.f);
    Fill({X-W/2,Y-15,W,30},Ink(0x0A0706,.69f));
    Label(Help,X,Y,19,bTurning?Lit:Parchment,Strong,Mid,W-20,0,true);
    if (Picking)
        Button(TEXT("inspect"),Prompt(TEXT("V     "),TEXT("Y     "))+(InspectFace()?TEXT("Full figure"):TEXT("View face")),
            {68,996,440,61},DefaultButton,true,24);
    else if (CanInspect())
        Button(TEXT("inspect"),Prompt(TEXT("V     "),TEXT("Y     "))+(InspectFace()?TEXT("Full figure"):TEXT("View face")),
            {1506,953,316,66},DefaultButton,true,25);
}

FString FVigilMenus::Prompt(const TCHAR* Keyboard,const TCHAR* Pad) const { return bPad ? Pad : Keyboard; }
FString FVigilMenus::Bind(FName Action) const
{
    const auto& S=Account().Settings;
    return bPad?PadHint(S,Action):KeyName(S.Keys.FindRef(Action));
}
FString FVigilMenus::ChargeKey() const
{
    const FString Heavy=Bind(TEXT("heavy"));
    if (Account().Settings.bToggleCharge) return TEXT("Tap ")+Heavy;
    if (bPad) return TEXT("Hold ")+Heavy;
    return TEXT("Hold ")+Bind(TEXT("attack"))+TEXT(" / ")+Heavy;
}
FString FVigilMenus::UseKey() const
{
    return FString(Account().Settings.bToggleInteract?TEXT("Tap "):TEXT("Hold "))+Bind(TEXT("interact"));
}

void FVigilMenus::Toast(const FString& Value)
{
    Message=Value; ToastUntil=FPlatformTime::Seconds()+3.25;
}
void FVigilMenus::Cue(FName Sound) { PC.Menu(TEXT("sound"),Sound.ToString()); }
bool FVigilMenus::Change(FName Command,const FString& Arg)
{
    if (Review)
    {
        if (Review->bRefit && ChangeRefit(Command,Arg)) return true;
        if (Review->bAccess && Command==TEXT("padbind") && ReviewSwap(Arg)) return true;
        // Only the optional fault exercise can acknowledge a write. Its
        // entire response is a new view of the untouched controller data.
        // Never send these requests to the controller or any save slot.
        if (Review->bRecovery && Review->Sandbox)
        {
            const TCHAR* Expected[]={TEXT("retryload"),TEXT("newprofile"),TEXT("profile"),TEXT("retrysave"),TEXT("savecopy")};
            const bool Pending=Command==TEXT("retrysave") || Command==TEXT("savecopy");
            const bool Appropriate=Pending?Account().bSaveFailed && !Account().bLoadFailed:
                Account().bLoadFailed && Account().Roster.IsEmpty();
            if (Review->Recoveries<int32(UE_ARRAY_COUNT(Expected)) && Command==Expected[Review->Recoveries] &&
                Appropriate && (Command!=TEXT("profile") || Arg==TEXT("Spare")))
            {
                ++Review->Recoveries;
                *Review->Sandbox=Profile;
                return true;
            }
        }
        ++Review->Errors;
        Review->Log+=TEXT("Rejected profile write during review: ")+Command.ToString()+TEXT("\n");
        return false;
    }
    const bool Success=PC.Menu(Command,Arg);
    if (!Success) Toast(Account().Message.IsEmpty()?TEXT("That change is unavailable."):Account().Message);
    if (Account().bSaveFailed && !Account().bLoadFailed && (Success || Account().Message.IsEmpty()))
        Toast(Account().Issue==EVigilProfileIssue::Conflict?TEXT("This profile changed on disk. Save a copy to keep your changes."):
            TEXT("Your changes are in memory only. Retry the save or save a copy."));
    return Success;
}

bool FVigilMenus::CanWatch() const
{
    const auto& D=Frame();
    if (!D.Online || D.Phase==TEXT("over") || D.Phase==TEXT("hub") || D.Phase==TEXT("waiting")) return false;
    for (const FVigilBody& B:D.Bodies)
        if (B.Id!=D.LocalId && B.IsHero() && !B.Out && !B.RungOut) return true;
    return false;
}

bool FVigilMenus::HostingParty() const
{
    return Frame().Host==Frame().LocalId && CanWatch();
}

void FVigilMenus::GuardSelection()
{
    // An attack, dodge or second click can arrive just after the Watch ends.
    // Protect both the choice itself and its confirmation from that input.
    AcceptAfter=(Page==TEXT("result") || Page==TEXT("boon") || Page==TEXT("choice")) ?
        FPlatformTime::Seconds()+.28 : 0;
}

void FVigilMenus::Enter(FName Next,const FString& Initial,bool Push)
{
    if (Push && Next!=Page && !Page.IsNone()) History.Add({Page,Focus,Section,Category,Index});
    Page=KnownPage=Next;
    bShowingDawn=false;
    // Releasing the captured mouse can warp it to the centre. The first
    // visible sample is an origin, never proof that a pad was put down.
    if (Next==TEXT("result")) MX=MY=-1000;
    Since=FPlatformTime::Seconds();
    GuardSelection();
    Focus=Default=Initial;
    Controls.Reset();
    Drag={};
    bTurning=false;
    bPortraitView=false;
    if (Next!=TEXT("fighters") && Next!=TEXT("customise") && Next!=TEXT("mirror")) Turn=0;
    Dialog={};
    bEditing=false;
    Rebind=NAME_None;
    PadChoice=NAME_None;
    Section=NAME_None;
    Index=Category=0;
    if (Next==TEXT("waiting")) bCouldStart=false;
    if (Next==TEXT("fighters"))
    {
        if (Account().Roster.IsValidIndex(Account().Active)) Hero=Fighter().Hero;
        bNewFighter=false;
        if (Focus.IsEmpty()) Focus=TEXT("hero ")+Hero.ToString();
    }
    if (Next==TEXT("boon") || Next==TEXT("choice")) ChosenBoon=SentBoon=NAME_None;
    if (Next==TEXT("settings"))
    {
        Section=TEXT("game");
        // Scanning the profile directory belongs to a menu transition,
        // never the draw loop. A paused or online night owns its profile.
        PlayerSaves.Reset();
        if (!Review && Frame().Phase==TEXT("hub") && !Frame().Online)
        {
            PlayerSaves=PC.SavedProfiles();
            ActiveSave=PC.CurrentProfile();
        }
    }
    if (Next==TEXT("armoury")) Section=TEXT("buy");
    if (Next==TEXT("mirror"))
    {
        Section=TEXT("roster");
        Index=Profile.Active/RosterPageSize;
        if (Focus.IsEmpty()) Focus=Indexed(TEXT("active"),Profile.Active);
    }
    if (Next==TEXT("stash")) Section=TEXT("pack");
    if (Next==TEXT("talents") && Account().Roster.IsValidIndex(Account().Active))
    {
        TilePath=0;
        while (TilePath<2 && Fighter().Tiles[TilePath]>=5) ++TilePath;
        Tier=FMath::Clamp(Fighter().Tiles[TilePath],0,4);
        if (Focus.IsEmpty()) Focus=TileId(TilePath,Tier);
    }
    if (Focus.IsEmpty())
    {
        if (Next==TEXT("title")) Focus=Profile.Receipts.IsEmpty()?TEXT("visit fighters"):TEXT("quick");
        else if (Next==TEXT("narthex")) Focus=TEXT("visit night");
        else if (Next==TEXT("night")) Focus=TEXT("solo");
        else if (Next==TEXT("practice")) Focus=TEXT("beginpractice");
        else if (Next==TEXT("refit")) Focus=TEXT("refit");
        else if (Next==TEXT("pause")) Focus=TEXT("resume");
        else if (Next==TEXT("waiting")) Focus=TEXT("ready");
        else if (Next==TEXT("coop")) Focus=TEXT("visit night");
        else if (Next==TEXT("settings")) Focus=TEXT("setting sensitivity");
        else if (Next==TEXT("result")) Focus=!Frame().Practice.IsNone()?TEXT("retry"):HostingParty()?TEXT("watch"):TEXT("return");
    }
    Default=Focus;
}
void FVigilMenus::Go(FName Next,const FString& Initial) { History.Reset(); Enter(Next,Initial,false); }

void FVigilMenus::StartRecovery()
{
    bRecovering=true;
    bStarting=bReturnToPractice=bSpectating=false;
    Go(TEXT("title"),TEXT("retryload"));
    if (Review && Review->bRecovery)
    {
        ActiveSave=TEXT("Night watch");
        PlayerSaves.Reset();
        if (Review->bHasAlternative) PlayerSaves.Add(TEXT("Spare"));
    }
    else
    {
        ActiveSave=PC.CurrentProfile();
        PlayerSaves=PC.SavedProfiles();
        PlayerSaves.Remove(ActiveSave);
    }
    AcceptAfter=FPlatformTime::Seconds()+.28;
}

void FVigilMenus::Sync()
{
    // The visual fixture only draws its sample. It must not enter a real
    // night, advance a timer or submit a boon to the player's controller.
    if (Review && Review->RewardFrame) return;
    if (Account().bLoadFailed)
    {
        if (!bRecovering || Page!=TEXT("title")) StartRecovery();
        return;
    }
    if (bRecovering)
    {
        bRecovering=false;
        Go(TEXT("title"));
    }
    const FVigilFrame& D=Frame();
    if (Page!=KnownPage) Enter(Page,FString(),false);
    // In co-op the night advances while the local pause menu is open.
    // A new phase can replace it, so clear the local input gate as well.
    if (D.Online && D.Paused && (Page==TEXT("pause") || Page==TEXT("settings")) &&
        (!D.Fighting() || (D.Local() && (D.Local()->Out || D.Local()->RungOut))))
        PC.Menu(TEXT("resume"));
    if (D.Tick<LastTick || D.Watch!=LastWatch || D.Phase==TEXT("hub"))
    {
        Numbers.Reset(); Bars.Reset(); EchoIds.Reset(); HitAt=HealAt=PerfectAt=DodgeAt=CastAt=-1000;
        RescueSlot=INDEX_NONE;
        FirstToll=JamAt=INDEX_NONE;
        WatchParty=0;
    }
    if (D.Phase!=OldPhase)
    {
        if (D.Phase==TEXT("hub"))
        {
            if (bReturnToPractice)
            {
                Go(TEXT("narthex"),TEXT("visit practice"));
                Enter(TEXT("practice"));
                bReturnToPractice=false;
            }
            else if (!OldPhase.IsNone()) Go(TEXT("narthex"));
            bSpectating=bStarting=false;
        }
        else if (D.Phase==TEXT("waiting")) { Go(TEXT("waiting")); bStarting=false; }
        else if (D.Phase==TEXT("over")) { Go(TEXT("result")); bStarting=bSpectating=false; }
        else if (D.Fighting())
        {
            bStarting=false;
            if (Page!=TEXT("pause") && Page!=TEXT("settings") && Page!=TEXT("result") && Page!=TEXT("fight"))
                Go(TEXT("fight"));
        }
        else if (D.Phase==TEXT("boon") || D.Phase==TEXT("choice"))
        {
            if (D.Local() && (D.Local()->Out || D.Local()->RungOut)) Go(bSpectating?TEXT("fight"):TEXT("result"));
            else Go(D.Phase);
        }
    }
    if (D.Phase!=TEXT("hub") && D.Phase!=TEXT("waiting") && D.Phase!=TEXT("over") && D.Local())
    {
        const bool bFinished=D.Local()->RungOut || D.Local()->Out;
        if (bFinished && !bSpectating && Page!=TEXT("result")) Go(TEXT("result"));
    }
    if (D.Notice!=OldNotice && !D.Notice.IsEmpty()) { Toast(D.Notice); bStarting=false; }
    if (Page==TEXT("boon") && D.Phase==TEXT("boon")) SettleBoon();
    if (bStarting && Now-StartedAt>12)
    {
        bStarting=false;
        Toast(PC.HasRoomService()?TEXT("No reply yet. Check the code or address and try again."):TEXT("No reply yet. Check the host address and try again."));
    }
    OldNotice=D.Notice;
    OldPhase=D.Phase;
    LastTick=D.Tick;
    LastWatch=D.Watch;
}

void FVigilMenus::SettleBoon()
{
    const auto& D=Frame();
    const FVigilBody* Me=D.Local();
    if (!Me || !Me->Live()) return;
    if (!Me->Picked.IsNone())
    {
        SentBoon=Me->Picked;
        if (Dialog.Action.StartsWith(TEXT("boon "))) CloseDialog();
        return;
    }
    if (D.Until<=0 || ChosenBoon.IsNone() || !SentBoon.IsNone() || !Me->Offers.Contains(ChosenBoon)) return;
    // As in the browser version a deliberate selection survives Back. Submit
    // just before expiry, allowing for a network round trip. Hovering alone
    // never chooses a boon, and oaths are never sent automatically.
    const APlayerState* PS=D.Online?PC.GetPlayerState<APlayerState>():nullptr;
    const float Ping=PS?PS->GetPingInMilliseconds():0.f;
    const int32 Margin=D.Original?30:30+FMath::Clamp(FMath::RoundToInt(Ping*.06f),0,30);
    if (D.Until-D.Tick>Margin) return;
    if (PC.Menu(TEXT("boon"),ChosenBoon.ToString()))
    {
        SentBoon=ChosenBoon;
        if (!Dialog.Action.IsEmpty()) CloseDialog();
    }
}

FString FVigilMenus::Deadline(const FVigilBody& Player) const
{
    if (Frame().Until<=0) return FString();
    if (Page==TEXT("boon"))
    {
        if (Player.Offers.IsEmpty()) return FString();
        const FName Picked=Player.Picked.IsNone()?SentBoon:Player.Picked;
        const FName Id=Picked.IsNone()?(ChosenBoon.IsNone()?Player.Offers[0]:ChosenBoon):Picked;
        const auto* Offer=FindOffer(Id);
        return FString(Picked.IsNone()?TEXT("At zero, take "):TEXT("Chosen    ·    "))+(Offer?FString(Offer->Title):Human(Id));
    }
    if (Player.Vote.IsNone()) return TEXT("At zero, ring out and bank ")+Number(Player.Tesserae)+TEXT(" tesserae.");
    const auto* Vote=FindOffer(Player.Vote);
    return TEXT("Your vote stands    ·    ")+(Vote?FString(Vote->Title):Human(Player.Vote));
}

void FVigilMenus::Back()
{
    if (bEditing) { FinishText(false); return; }
    if (!Rebind.IsNone()) { Rebind=NAME_None; return; }
    if (!PadChoice.IsNone())
    {
        const auto* Role=PadRole(PadChoice);
        Focus=Default=Role?FString(TEXT("choosepad "))+Role->Button:FString(TEXT("section gamepad"));
        PadChoice=NAME_None;
        Controls.Reset();
        return;
    }
    if (!Dialog.Action.IsEmpty()) { CloseDialog(); return; }
    if (Section==TEXT("guide") && (Page==TEXT("practice") || Page==TEXT("pause")))
    {
        Section=NAME_None; Focus=Default=TEXT("section guide"); Controls.Reset(); return;
    }
    if (bRecovering && Section==TEXT("profiles"))
    {
        Section=NAME_None; Index=0;
        Focus=Default=TEXT("section profiles");
        Controls.Reset();
        return;
    }
    if (Page==TEXT("settings") && Section==TEXT("profiles"))
    {
        Section=TEXT("game"); Index=0;
        Focus=Default=TEXT("section profiles");
        Controls.Reset();
        return;
    }
    if (Page==TEXT("fight"))
    {
        if (bSpectating) { bSpectating=false; Go(TEXT("result"),TEXT("watch")); return; }
        PC.Menu(TEXT("pause")); Enter(TEXT("pause")); return;
    }
    if (Page==TEXT("pause")) { PC.Menu(TEXT("resume")); Go(TEXT("fight")); return; }
    if (Page==TEXT("waiting")) { Execute(TEXT("leave")); return; }
    if (Page==TEXT("result"))
    {
        Execute(!Frame().Practice.IsNone()?TEXT("endpractice"):HostingParty()?TEXT("watch"):TEXT("return"));
        return;
    }
    if (Page==TEXT("boon") || Page==TEXT("choice"))
    {
        if (const FVigilBody* Me=Frame().Local())
            if (!Me->Vote.IsNone()) Select(TEXT("oath ")+Me->Vote.ToString());
        return;
    }
    if (Page==TEXT("title")) { Execute(TEXT("quit")); return; }
    if (History.Num())
    {
        const FPage Previous=History.Pop(EAllowShrinking::No);
        Enter(Previous.Page,Previous.Focus,false);
        Section=Previous.Tab; Category=Previous.Slot; Index=Previous.Index;
        return;
    }
    Go(Page==TEXT("narthex")?TEXT("title"):TEXT("narthex"));
}

bool FVigilMenus::Hit(const FString& Id,Box R,bool Enabled,bool Dial)
{
    if (!Enabled) return false;
    Controls.Add({Id,R,Dial});
    return Id==Focus;
}

void FVigilMenus::Select(const FString& Id,bool Audio)
{
    if (Id==Focus || Id.IsEmpty()) return;
    Focus=Id;
    if (Id.StartsWith(TEXT("tile ")))
    {
        TilePath=FMath::Clamp(FCString::Atoi(*Id.Mid(5)),0,2);
        Tier=FMath::Clamp(FCString::Atoi(*Id.Mid(7)),0,4);
    }
    if (Id.StartsWith(TEXT("hero "))) Hero=FName(*Id.Mid(5));
    if (Page==TEXT("customise") && Id.StartsWith(TEXT("look ")))
        bPortraitView=Id==TEXT("look face") || Id==TEXT("look skin") || Id==TEXT("look hair") || Id==TEXT("look voice");
    const double Time=FPlatformTime::Seconds();
    if (Audio && Time-LastHover>.06) { Cue(TEXT("move")); LastHover=Time; }
}

void FVigilMenus::RequireFocus()
{
    if (Controls.IsEmpty()) return;
    for (const Control& C:Controls) if (C.Id==Focus) return;
    for (const Control& C:Controls) if (C.Id==Default) { Select(C.Id,false); return; }
    for (const Control& C:Controls)
        if (C.Id!=TEXT("back") && C.Id!=TEXT("quit") && C.Id!=TEXT("leave") && !C.Id.StartsWith(TEXT("sell "))) { Select(C.Id,false); return; }
    Select(Controls[0].Id,false);
}

void FVigilMenus::Hover()
{
    // The isolated Original exercise supplies a virtual pointer; never let
    // the physical pointer redirect a scripted click to another action.
    if (Review && Review->bOrigin) return;
    float PX=0,PY=0;
    if (!PC.GetMousePosition(PX,PY)) return;
    const float X=(PX-X0)/Scale,Y=(PY-Y0)/Scale;
    const bool Moved=MX!=-1000 && (FMath::Abs(X-MX)>.6f || FMath::Abs(Y-MY)>.6f);
    if (bTurning)
    {
        Turn=FMath::UnwindRadians(Turn+(X-MX)*.011f);
        MX=X; MY=Y;
        return;
    }
    MX=X; MY=Y;
    if (!Drag.Id.IsEmpty()) { if (Drag.High>Drag.Low) DragTo(X); return; }
    if (!Moved || !Rebind.IsNone()) return;
    bPad=false; bMouse=true;
    for (int32 I=Controls.Num()-1;I>=0;--I)
        if (Controls[I].Rect.Contains(X,Y)) { Select(Controls[I].Id); return; }
}

void FVigilMenus::DragTo(float X)
{
    const float Step=Drag.Id==TEXT("setting deadZone")?.01f:
        Drag.Id==TEXT("setting sensitivity") || Drag.Id==TEXT("setting stickSensitivity")?.1f:.05f;
    const float Fraction=FMath::Clamp((X-978.f)/408.f,0.f,1.f);
    const float Steps=FMath::RoundToFloat(Fraction*(Drag.High-Drag.Low)/Step);
    DragValue=FMath::Clamp(Drag.Low+Steps*Step,Drag.Low,Drag.High);
}

void FVigilMenus::Traverse(int32 D)
{
    if (!Controls.Num()) return;
    const int32 At=Controls.IndexOfByPredicate([this](const Control& C){ return C.Id==Focus; });
    Select(Controls[(At+D+Controls.Num())%Controls.Num()].Id);
}

void FVigilMenus::Navigate(int32 X,int32 Y)
{
    const Control* Current=Controls.FindByPredicate([this](const Control& C){ return C.Id==Focus; });
    if (!Current) { RequireFocus(); return; }
    if (X && Current->Dial) { Execute(Focus,X); return; }
    if (Page==TEXT("night") && X && Focus.StartsWith(TEXT("format ")))
    {
        Select(X<0?TEXT("format expanded"):TEXT("format original")); return;
    }
    if (Page==TEXT("night") && Y)
    {
        if (Y<0 && Focus.StartsWith(TEXT("state ")))
        {
            Select(bOriginalNight?TEXT("format original"):TEXT("format expanded"));
            return;
        }
        if (Y>0 && Focus.StartsWith(TEXT("format "))) { Select(TEXT("state ")+State.ToString().ToLower()); return; }
        if (bOriginalNight)
        {
            const FString Challenge=TEXT("difficulty ")+Difficulty.ToString().ToLower();
            const bool NeedsFighter=!OriginalHero(Fighter().Hero);
            if (Focus==TEXT("originalhero")) { Select(Y<0?Challenge:FString(TEXT("solo"))); return; }
            if (Y<0 && (Focus==TEXT("solo") || Focus==TEXT("host")))
            {
                Select(NeedsFighter?FString(TEXT("originalhero")):Challenge); return;
            }
            if (Y>0 && Focus.StartsWith(TEXT("difficulty "))) { Select(NeedsFighter?TEXT("originalhero"):TEXT("solo")); return; }
        }
        if (Focus==TEXT("firstboss"))
        {
            Select(Y>0?FString(TEXT("secondboss")):TEXT("difficulty ")+Difficulty.ToString().ToLower());
            return;
        }
        if (Focus==TEXT("secondboss")) { Select(Y<0?TEXT("firstboss"):TEXT("thirdboss")); return; }
        if (Focus==TEXT("thirdboss")) { Select(Y<0?TEXT("secondboss"):TEXT("lastboss")); return; }
        if (Focus==TEXT("lastboss")) { Select(Y<0?TEXT("thirdboss"):TEXT("host")); return; }
        if (Y<0 && (Focus==TEXT("solo") || Focus==TEXT("host"))) { Select(TEXT("lastboss")); return; }
        if (Y>0 && Focus.StartsWith(TEXT("difficulty "))) { Select(TEXT("firstboss")); return; }
    }
    if (Page==TEXT("practice") && Section.IsNone() && Y)
    {
        const FString Target=TEXT("trial ")+PracticeTarget.ToString().ToLower();
        const FString Nave=TEXT("state ")+PracticeState.ToString().ToLower();
        const FString Challenge=TEXT("difficulty ")+PracticeDifficulty.ToString().ToLower();
        if (Focus==TEXT("back") && Y>0) { Select(Target); return; }
        if (Focus.StartsWith(TEXT("trial "))) { Select(Y<0?FString(TEXT("back")):Nave); return; }
        if (Focus.StartsWith(TEXT("state "))) { Select(Y<0?Target:Challenge); return; }
        if (Focus.StartsWith(TEXT("difficulty "))) { Select(Y<0?Nave:FString(TEXT("beginpractice"))); return; }
        if (Y<0) { Select(Challenge); return; }
    }
    // Mosaic paths curve on the painting. Logical neighbours stay in the same
    // tier or path regardless of the angle of the individual socket.
    if (Focus.StartsWith(TEXT("tile ")))
    {
        const int32 NX=TilePath+X, NY=Tier-Y;
        if (NX>=0 && NX<3 && NY>=0 && NY<5) { Select(TileId(NX,NY)); return; }
        if (NY>=5) { Select(TEXT("back")); return; }
        if (NX<0 || NY<0) return;
    }
    const Box A=Current->Rect;
    const Control* Best=nullptr;
    float Score=FLT_MAX;
    for (const Control& Candidate:Controls)
    {
        if (Candidate.Id==Focus) continue;
        const Box B=Candidate.Rect;
        const float DX=B.CX()-A.CX(),DY=B.CY()-A.CY();
        const float Fwd=DX*X+DY*Y;
        if (Fwd<3) continue;
        const float Side=FMath::Abs(DX*Y-DY*X);
        const float Shared=(X ? A.H+B.H : A.W+B.W)*.5f;
        const float Cross=FMath::Max(0.f,Side-Shared+4);
        const float Cost=Fwd+Side*.29f+Cross*3.35f+(Cross>0 ? 84 : 0);
        if (Cost<Score) { Score=Cost; Best=&Candidate; }
    }
    if (Best) Select(Best->Id);
}

void FVigilMenus::Ask(const FString& Action,const FString& TitleText,const FString& Body,const FString& Yes,
                      const FString& Art,bool Danger)
{
    Dialog={Action,TitleText,Body,Yes,Art,Focus,Danger};
    GuardSelection();
    Controls.Reset();
    Focus=Default=Danger ? TEXT("no") : TEXT("yes");
}
void FVigilMenus::CloseDialog()
{
    Focus=Dialog.FocusBefore; Dialog={}; Controls.Reset();
}

void FVigilMenus::BeginText(const FString& Action,const FString& Existing)
{
    EditAction=Action; Text=Existing; bEditing=true; bReplace=true; bUpper=false;
    bEditingConnection=Action==TEXT("address");
    bUpper=bEditingConnection && PC.HasRoomService();
    Original=Focus;
    Focus=Default=bEditingConnection && !bUpper?TEXT("type 1"):TEXT("type a");
    Controls.Reset();
}
void FVigilMenus::FinishText(bool Commit)
{
    Text.TrimStartAndEndInline();
    if (Commit)
    {
        if (Text.IsEmpty())
        {
            Toast(!bEditingConnection?TEXT("Enter a fighter name."):PC.HasRoomService()?
                TEXT("Enter the room code or host address."):TEXT("Enter the address shown by the host."));
            return;
        }
        if (bEditingConnection) Address=PC.HasRoomService() && IsRoomCode(Text)?Text.ToUpper():Text;
        else if (!Change(TEXT("rename"),Text)) return;
    }
    bEditing=false; Focus=Original; Controls.Reset();
    if (Commit && bEditingConnection) Focus=TEXT("join");
}

bool FVigilMenus::Character(TCHAR C)
{
    if (!bEditing || !IsMenu()) return false;
    if (C<TEXT(' ') || C==0x7F || C==TEXT('|')) return true;
    if (bEditingConnection && !FChar::IsAlnum(C) && C!=TEXT('.') && C!=TEXT(':') && C!=TEXT('-')) return true;
    if (bReplace) { Text.Reset(); bReplace=false; }
    if (Text.Len()<(bEditingConnection?80:24)) Text.AppendChar(C);
    return true;
}

void FVigilMenus::CancelInput()
{
    // Keep the focused action, text, and any open confirmation intact.
    // The next real press starts a new gesture.
    Drag={};
    DragValue=0;
    bTurning=false;
    MX=MY=-1000;
    bIgnoreRepeats=true;
    GuardSelection();
}

bool FVigilMenus::DawnShot() const
{
    const auto& D=Frame();
    return Page==TEXT("result") && D.DawnSeconds>=0 && !bSpectating && VigilDawn::Eligible(D)
        && RecapFor(D,Account().Last).Outcome==TEXT("dawn");
}

bool FVigilMenus::DawnKey(FKey K,EInputEvent E)
{
    if (!DawnShot()) return false;
    if (Frame().DawnSeconds>=5.f) return bShowingDawn || E==IE_DoubleClick;
    // No held trigger, key-up, double click or repeat from the killing blow
    // is a new gesture. The short result gate still covers the cut itself.
    if (E!=IE_Pressed) return true;
    bPad=K.IsGamepadKey();
    bMouse=K.IsMouseButton();
    if (FPlatformTime::Seconds()<AcceptAfter || !VigilDawn::CanSkip(Frame(),Frame().DawnSeconds)) return true;
    if (Frame().DawnSeconds<1.5f && (K==EKeys::LeftMouseButton || K==EKeys::SpaceBar ||
        K==EKeys::Gamepad_FaceButton_Bottom || K==EKeys::Gamepad_FaceButton_Right)) return true;
    if (K!=EKeys::Enter && K!=EKeys::SpaceBar && K!=EKeys::LeftMouseButton &&
        K!=EKeys::Gamepad_FaceButton_Bottom && K!=EKeys::Escape && K!=EKeys::Gamepad_FaceButton_Right) return true;
    if (Review)
    {
        if (Review->bDawn && Review->RewardFrame)
        {
            Review->RewardFrame->DawnSeconds=5.f;
            ++Review->DawnSkips;
        }
    }
    else if (!PC.Menu(TEXT("skipdawn"))) return true;
    Controls.Reset();
    bIgnoreRepeats=true;
    GuardSelection();
    return true;
}

bool FVigilMenus::Key(FKey K,EInputEvent E)
{
    if (Account().bLoadFailed && !bRecovering) { StartRecovery(); return true; }
    if (E==IE_Repeat && bIgnoreRepeats) return IsMenu();
    if (E==IE_Pressed || E==IE_DoubleClick) bIgnoreRepeats=false;
    if (bTurning)
    {
        if (K==EKeys::LeftMouseButton && E==IE_Released) { Hover(); bTurning=false; }
        if (K==EKeys::Escape || K==EKeys::RightMouseButton) { Turn=0; bTurning=false; }
        return true;
    }
    if (!Drag.Id.IsEmpty())
    {
        if (K==EKeys::LeftMouseButton && E==IE_Released)
        {
            Hover();
            if (Page==TEXT("stash"))
            {
                const bool IntoChest=Drag.Id.StartsWith(TEXT("store "));
                const bool Dropped=StoragePane(IntoChest).Contains(MX,MY);
                const FString Transfer=Drag.Id;
                Drag={};
                if (Dropped) Execute(Transfer);
                return true;
            }
            // Commit once when the pointer lifts. Profile transactions write
            // to disk, so continuous motion only previews the new value.
            const FString Setting=Drag.Id.Mid(8);
            Drag={};
            Change(TEXT("setting"),Setting+FString::Printf(TEXT(" %.2f"),DragValue));
        }
        else if (K==EKeys::Escape || K==EKeys::RightMouseButton) Drag={};
        return true;
    }
    const bool Press=E==IE_Pressed || E==IE_DoubleClick;
    const bool Repeat=E==IE_Repeat;
    if (!Press && !Repeat) return false;
    if (!Account().bLoadFailed && !Account().Roster.IsValidIndex(Account().Active)) return false;
    if (K==EKeys::F11 || (K==EKeys::Enter && FSlateApplication::IsInitialized() && FSlateApplication::Get().GetModifierKeys().IsAltDown())) return false;
    if (DawnKey(K,E)) return true;
    bPad=K.IsGamepadKey();
    bMouse=K.IsMouseButton();
    const bool BackKey=K==EKeys::Escape || K==EKeys::Gamepad_Special_Right || K==EKeys::Gamepad_FaceButton_Right;
    if (!IsMenu())
    {
        if (Press && (K==EKeys::Escape || K==EKeys::Gamepad_Special_Right || (bSpectating && K==EKeys::Gamepad_FaceButton_Right)))
        {
            Cue(TEXT("select")); Back(); return true;
        }
        return false;
    }
    if (AcceptAfter>FPlatformTime::Seconds()) return true;
    if (!Rebind.IsNone())
    {
        if (!Press) return true;
        if (BackKey) { Rebind=NAME_None; return true; }
        if (!bPad && !K.IsAnalog() && K.IsValid())
            if (Change(TEXT("bind"),Rebind.ToString()+TEXT(" ")+K.GetFName().ToString())) Rebind=NAME_None;
        return true;
    }
    if (BackKey) { if (Press) { Cue(TEXT("back")); Back(); } return true; }
    if (Page==TEXT("night") && !bEditing && Dialog.Action.IsEmpty() &&
        (K==EKeys::N || K==EKeys::Gamepad_FaceButton_Top))
    {
        if (Press) { Cue(TEXT("select")); Execute(bOriginalNight?TEXT("format expanded"):TEXT("format original")); }
        return true;
    }
    if (CanTurn())
    {
        if (CanInspect() && (K==EKeys::V || K==EKeys::Gamepad_FaceButton_Top))
        {
            if (Press) Execute(TEXT("inspect"));
            return true;
        }
        if (K==EKeys::Z || K==EKeys::C) { Turn=FMath::UnwindRadians(Turn+(K==EKeys::C?.22f:-.22f)); return true; }
        if (K==EKeys::X || K==EKeys::Gamepad_RightThumbstick) { Turn=0; return true; }
    }
    if (bEditing)
    {
        if (K==EKeys::Enter) { if (Press) FinishText(true); return true; }
        if (K==EKeys::BackSpace || K==EKeys::Gamepad_FaceButton_Left) { Execute(TEXT("erase")); return true; }
        if (K==EKeys::Gamepad_FaceButton_Top) { if (Press) FinishText(true); return true; }
        if (K==EKeys::V && FSlateApplication::IsInitialized() && FSlateApplication::Get().GetModifierKeys().IsControlDown())
        {
            if (Press)
            {
                FString Clipboard; FPlatformApplicationMisc::ClipboardPaste(Clipboard);
                for (int32 I=0;I<Clipboard.Len() && I<128;++I) Character(Clipboard[I]);
            }
            return true;
        }
        if (!bPad && !bMouse && K!=EKeys::Tab && K!=EKeys::Up && K!=EKeys::Down && K!=EKeys::Left && K!=EKeys::Right)
            return true;
    }
    if (K==EKeys::LeftMouseButton)
    {
        if (!Press) return true;
        Hover();
        for (int32 I=Controls.Num()-1;I>=0;--I)
        {
            if (!Controls[I].Rect.Contains(MX,MY)) continue;
            if (E==IE_DoubleClick) return true;
            const Control C=Controls[I]; Select(C.Id,false);
            if (C.High>C.Low && MX>=968 && MX<=1396) { Drag=C; DragTo(MX); }
            else if (C.Dial) Execute(C.Id,MX<C.Rect.CX()?-1:1);
            else Execute(C.Id);
            return true;
        }
        if (Page==TEXT("stash") && Dialog.Action.IsEmpty())
        {
            const bool Chest=StoragePane(true).Contains(MX,MY);
            const auto& Source=Chest?Profile.Stash:Fighter().Bag;
            const int32 Offset=(Chest?Category:Index)*GearPageSize;
            for (int32 Row=0;Row<GearPageSize && Source.IsValidIndex(Offset+Row);++Row)
            {
                const Box R=StorageRow(Chest,Row);
                if (!R.Contains(MX,MY)) continue;
                const FString Action=Indexed(Chest?TEXT("take"):TEXT("store"),Source[Offset+Row].UID);
                // Use the very same enabled action as the button. Bound or
                // equipped items never start a drag transaction.
                if (Controls.ContainsByPredicate([&](const Control& C){ return C.Id==Action; }))
                {
                    Select(Action,false);
                    Drag={Action,R};
                }
                return true;
            }
        }
        const bool OverModel=Page==TEXT("practice") ? (MX>Screen.X && MX<750 && MY<968) :
            Page==TEXT("fighters") ? (MX>512 && MX<(InspectFace()?Screen.R():1190.f) && MY<(InspectFace()?894.f:1035.f)) :
            (MX>688 && MX<(CanInspect()?Screen.R():1190.f));
        if (CanTurn() && OverModel && MY>96)
        {
            if (E==IE_DoubleClick) Turn=0;
            else bTurning=true;
        }
        return true;
    }
    if (K==EKeys::RightMouseButton) { if (Press) Back(); return true; }
    if (K==EKeys::Tab || K==EKeys::Gamepad_RightShoulder || K==EKeys::Gamepad_LeftShoulder)
    {
        Traverse(K==EKeys::Gamepad_LeftShoulder || (FSlateApplication::IsInitialized() && FSlateApplication::Get().GetModifierKeys().IsShiftDown()) ? -1 : 1);
        return true;
    }
    const bool Up=K==EKeys::Up || K==EKeys::W || K==EKeys::Gamepad_DPad_Up || K==EKeys::Gamepad_LeftStick_Up;
    const bool Down=K==EKeys::Down || K==EKeys::S || K==EKeys::Gamepad_DPad_Down || K==EKeys::Gamepad_LeftStick_Down;
    const bool LeftKey=K==EKeys::Left || K==EKeys::A || K==EKeys::Gamepad_DPad_Left || K==EKeys::Gamepad_LeftStick_Left;
    const bool RightKey=K==EKeys::Right || K==EKeys::D || K==EKeys::Gamepad_DPad_Right || K==EKeys::Gamepad_LeftStick_Right;
    if (Up || Down || LeftKey || RightKey) { Navigate(int32(RightKey)-int32(LeftKey),int32(Down)-int32(Up)); return true; }
    if (K==EKeys::MouseScrollUp || K==EKeys::MouseScrollDown)
    {
        const int32 Step=K==EKeys::MouseScrollDown?1:-1;
        if (Page==TEXT("stash") && Dialog.Action.IsEmpty())
        {
            const bool Chest=StoragePane(true).Contains(MX,MY) || (!StoragePane(false).Contains(MX,MY) && Section==TEXT("chest"));
            Execute(Indexed(Chest?TEXT("pagechest"):TEXT("pagepack"),Step));
        }
        else if (Page==TEXT("armoury") || Page==TEXT("result") ||
            (Page==TEXT("mirror") && Section!=TEXT("builds")) || ((Page==TEXT("settings") || bRecovering) && Section==TEXT("profiles")))
            Execute(Step>0?TEXT("next"):TEXT("prev"));
        else Navigate(0,Step);
        return true;
    }
    if (!Press) return true;
    if (K==EKeys::Enter || K==EKeys::SpaceBar || K==EKeys::Gamepad_FaceButton_Bottom)
    {
        if (Controls.ContainsByPredicate([this](const Control& C){return C.Id==Focus;})) Execute(Focus);
        return true;
    }
    if (bEditing || !Dialog.Action.IsEmpty()) return true;
    if ((Page==TEXT("boon") || Page==TEXT("choice")) && Frame().Local())
    {
        if (Page==TEXT("choice") && (K==EKeys::P || K==EKeys::Gamepad_FaceButton_Top)) { Execute(TEXT("purse")); return true; }
        const int32 N=K==EKeys::One?0:K==EKeys::Two?1:K==EKeys::Three?2:K==EKeys::Four?3:-1;
        if (N>=0)
        {
            if (Page==TEXT("choice") && N==0) Execute(TEXT("ring"));
            else
            {
                const bool Boon=Page==TEXT("boon");
                const auto& List=Boon?Frame().Local()->Offers:Frame().OathOffers;
                const int32 At=N-(Boon?0:1);
                if (List.IsValidIndex(At)) Execute(FString(Boon?TEXT("boon "):TEXT("oath "))+List[At].ToString());
            }
        }
    }
    return true;
}


void FVigilMenus::Adjust(const FString& Action,int32 Step)
{
    const auto& S=Account().Settings;
    const FName K(*Action);
    if (K==TEXT("quality"))
    {
        int32 At=0;
        for (int32 I=0;I<4;++I) if (S.Quality==Graphics[I]) At=I;
        Change(TEXT("setting"),TEXT("quality ")+FString(Graphics[(At+4+Step)%4]));
        return;
    }
    float V=0,Lo=0,Hi=1,Inc=.05f;
    if (K==TEXT("sensitivity")) { V=S.Sensitivity; Lo=.1f; Hi=3; Inc=.1f; }
    else if (K==TEXT("stickSensitivity")) { V=S.StickSensitivity; Lo=.1f; Hi=3; Inc=.1f; }
    else if (K==TEXT("deadZone")) { V=S.DeadZone; Lo=.04f; Hi=.35f; Inc=.01f; }
    else if (K==TEXT("uiScale")) { V=S.UIScale; Lo=.8f; Hi=1.2f; }
    else if (K==TEXT("master")) V=S.Master;
    else if (K==TEXT("music")) V=S.Music;
    else if (K==TEXT("effects")) V=S.Effects;
    else if (K==TEXT("ambience")) V=S.Ambience;
    else if (K==TEXT("shake")) V=S.Shake;
    else if (K==TEXT("rumble")) V=S.Rumble;
    else if (K==TEXT("flash")) V=S.Flash;
    else if (K==TEXT("freeze")) V=S.Freeze;
    else if (K==TEXT("motionBlur")) V=S.MotionBlur;
    else { Change(TEXT("setting"),Action); return; }
    Change(TEXT("setting"),Action+FString::Printf(TEXT(" %.2f"),FMath::Clamp(V+Step*Inc,Lo,Hi)));
}

void FVigilMenus::Execute(FString Action,int32 Delta,bool Confirmed)
{
    if (Action.IsEmpty()) return;
    if (Review && Review->bDawn && Action!=TEXT("next") && Action!=TEXT("prev"))
    {
        ++Review->Errors;
        Review->Log+=TEXT("Unexpected dawn action ")+Action+TEXT("\n");
        return;
    }
    FString Verb=Action,Arg;
    Action.Split(TEXT(" "),&Verb,&Arg);
    const FName Cmd(*Verb);
    if (Account().bLoadFailed && Cmd!=TEXT("retryload") && Cmd!=TEXT("useprofile") && Cmd!=TEXT("newprofile") && Cmd!=TEXT("quit") &&
        Cmd!=TEXT("yes") && Cmd!=TEXT("no") && Cmd!=TEXT("back") && Cmd!=TEXT("finish") &&
        Cmd!=TEXT("prev") && Cmd!=TEXT("next") && Action!=TEXT("section profiles")) return;
    if (Cmd==TEXT("no")) { Cue(TEXT("back")); CloseDialog(); return; }
    if (Cmd==TEXT("yes"))
    {
        const FString Decided=Dialog.Action;
        CloseDialog(); Execute(Decided,0,true); return;
    }
    if (Cmd==TEXT("erase"))
    {
        if (bReplace) Text.Reset();
        else if (!Text.IsEmpty()) Text.LeftChopInline(1);
        bReplace=false;
        return;
    }
    if (Cmd==TEXT("type")) { if (Arg.Len()) Character(bUpper?FChar::ToUpper(Arg[0]):Arg[0]); return; }
    if (Cmd==TEXT("space")) { Character(TEXT(' ')); return; }
    if (Cmd==TEXT("case")) { bUpper=!bUpper; return; }
    if (Cmd==TEXT("done")) { FinishText(true); return; }
    if (Cmd==TEXT("cancel")) { FinishText(false); return; }
    if (bStarting && Cmd!=TEXT("back")) return;
    Cue(Confirmed?TEXT("confirm"):Cmd==TEXT("back")?TEXT("back"):TEXT("select"));
    if (Cmd==TEXT("retryload") || Cmd==TEXT("newprofile"))
    {
        if (!Account().bLoadFailed) return;
        if (Cmd==TEXT("newprofile"))
        {
            if (!PlayerSaves.IsEmpty()) return;
            if (!Confirmed)
            {
                Ask(Action,TEXT("Create a new profile?"),
                    TEXT("Start with a new fighter in a separate save slot. Vigil will leave your previous files untouched."),
                    TEXT("Create profile"),TEXT("i_mirror"),true);
                return;
            }
        }
        if (!Change(Cmd) || Account().bLoadFailed || !Account().Roster.IsValidIndex(Account().Active))
        {
            StartRecovery();
            return;
        }
        bRecovering=false;
        Hero=Fighter().Hero;
        Go(TEXT("title"));
        AcceptAfter=FPlatformTime::Seconds()+.28;
        Toast(FString(Cmd==TEXT("newprofile")?TEXT("Created "):TEXT("Loaded "))+PC.CurrentProfile());
        return;
    }
    if (Cmd==TEXT("savecopy"))
    {
        if (Frame().Phase!=TEXT("hub") || !Account().bSaveFailed || Account().bLoadFailed) return;
        if (!Confirmed)
        {
            const FString Reason=Account().Issue==EVigilProfileIssue::Conflict?
                TEXT("The original profile changed on disk. "):TEXT("Your latest changes are still unsaved. ");
            Ask(Action,TEXT("Save a copy?"),Reason+
                TEXT("Save all your changes and continue in a new profile. The original profile will stay untouched."),
                TEXT("Save a copy"),TEXT("i_stash"));
            AcceptAfter=FPlatformTime::Seconds()+.28;
            return;
        }
        if (Change(Cmd) && !Account().bSaveFailed)
        {
            ActiveSave=(Review && Review->bRecovery)?FString(TEXT("Night watch copy")):PC.CurrentProfile();
            if (Page==TEXT("settings") && !Review) PlayerSaves=PC.SavedProfiles();
            Toast(TEXT("Saved. Continuing in ")+ActiveSave+TEXT("."));
            AcceptAfter=FPlatformTime::Seconds()+.28;
        }
        return;
    }
    if (Cmd==TEXT("retrysave") && Frame().Phase==TEXT("hub") && Account().bSaveFailed)
    {
        if (Change(Cmd) && !Account().bSaveFailed)
            Toast(Account().bBackupFailed?TEXT("Profile saved. The backup is unavailable."):TEXT("Profile saved."));
        return;
    }
    if (Cmd==TEXT("back") || Cmd==TEXT("finish") || Cmd==TEXT("resume")) { Back(); return; }
    if (Cmd==TEXT("refit"))
    {
        if (Page!=TEXT("refit") || Frame().Phase!=TEXT("hub") || !WeaponCycle(Account(),Fighter()).Next) return;
        if (!Change(Cmd)) return;
        Cue(TEXT("equip"));
        AcceptAfter=FPlatformTime::Seconds()+.28;
        return;
    }
    if (Cmd==TEXT("visit")) { Enter(FName(*Arg)); return; }
    if (Cmd==TEXT("inspect") && CanInspect()) { bPortraitView=!bPortraitView; return; }
    if (Cmd==TEXT("section"))
    {
        Section=FName(*Arg);
        if (Section==TEXT("guide") && (Page==TEXT("practice") || Page==TEXT("pause")))
        {
            Focus=Default=TEXT("finish"); Controls.Reset(); return;
        }
        if (Page==TEXT("stash")) return;
        Category=Index=0;
        if (Section==TEXT("roster")) Index=Profile.Active/RosterPageSize;
        if (Section==TEXT("profiles"))
        {
            Index=FMath::Max(0,PlayerSaves.IndexOfByKey(ActiveSave))/SavesPageSize;
            Controls.Reset();
            Default=TEXT("finish");
            Focus=Default;
            for (int32 I=Index*SavesPageSize;I<(Index+1)*SavesPageSize && PlayerSaves.IsValidIndex(I);++I)
                if (PlayerSaves[I]!=ActiveSave) { Focus=Indexed(TEXT("useprofile"),I); break; }
        }
        return;
    }
    if (Cmd==TEXT("useprofile"))
    {
        const int32 Slot=FCString::Atoi(*Arg);
        if ((!bRecovering && (Page!=TEXT("settings") || Frame().Phase!=TEXT("hub"))) || Section!=TEXT("profiles") ||
            Frame().Online || !PlayerSaves.IsValidIndex(Slot) || PlayerSaves[Slot]==ActiveSave) return;
        if (Account().bSaveFailed && !bRecovering)
        {
            Toast(TEXT("Retry the save or save a copy before switching profiles."));
            return;
        }
        const FString Chosen=PlayerSaves[Slot];
        if (!Confirmed)
        {
            const FString Note=bRecovering?TEXT(" The unavailable profile will stay on disk."):TEXT(" You can switch back here.");
            Ask(Action,TEXT("Switch profiles?"),TEXT("Open ")+Chosen+TEXT(" and use its fighters, gear and settings.")+Note,
                TEXT("Switch profile"),TEXT("i_mirror"));
            return;
        }
        if (Change(TEXT("profile"),Chosen) && !Account().bLoadFailed && Account().Roster.IsValidIndex(Account().Active))
        {
            bRecovering=false;
            Hero=Fighter().Hero;
            Go(TEXT("title"));
            AcceptAfter=FPlatformTime::Seconds()+.28;
            Toast(TEXT("Loaded ")+Chosen);
        }
        else if (Account().bLoadFailed) StartRecovery();
        return;
    }
    if (Cmd==TEXT("setting")) { Adjust(Arg,Delta?Delta:1); return; }
    if (Cmd==TEXT("bind")) { Rebind=FName(*Arg); return; }
    if (Cmd==TEXT("choosepad") || Cmd==TEXT("padbind") || Cmd==TEXT("padreset"))
    {
        if (Page!=TEXT("settings") || Section!=TEXT("gamepad")) return;
        if (Cmd==TEXT("padreset"))
        {
            if (!Confirmed)
            {
                Ask(Action,TEXT("Reset controller buttons?"),
                    TEXT("Restore combat buttons for every fighter. Keyboard, mouse and camera settings stay the same."),
                    TEXT("Reset controller"),TEXT("i_settings"),true);
                return;
            }
            Change(Cmd);
            return;
        }
        const FName Id(*Arg);
        if (!PadRole(Id)) return;
        if (Cmd==TEXT("choosepad"))
        {
            PadChoice=Id;
            const auto* Actual=PadRole(Account().Settings.PadKeys.FindRef(Id));
            Focus=Default=FString(TEXT("padbind "))+(Actual?Actual->Button:PadRole(Id)->Button);
            Controls.Reset();
        }
        else if (const auto* Logical=PadRole(PadChoice); Logical && (Account().Settings.PadKeys.FindRef(PadChoice)==Id ||
            Change(Cmd,FString(Logical->Button)+TEXT(" ")+Arg)))
            Back();
        return;
    }
    if (Cmd==TEXT("resetsettings"))
    {
        if (!Confirmed) { Ask(Action,TEXT("Restore defaults?"),TEXT("This resets controls, sound, display and feedback for every fighter."),TEXT("Restore defaults"),TEXT("i_settings"),true); return; }
        Change(Cmd); return;
    }
    if (Cmd==TEXT("quit"))
    {
        if (!Confirmed)
        {
            if (Account().bLoadFailed)
                Ask(Action,TEXT("Quit Vigil?"),TEXT("Close the game without changing the unavailable profile."),TEXT("Quit Vigil"),TEXT("i_door"),true);
            else if (Account().bSaveFailed)
                Ask(Action,TEXT("Quit with unsaved changes?"),TEXT("Recent changes will be lost. Go back and retry the save or save a copy to keep them."),
                    TEXT("Quit without saving"),TEXT("i_door"),true);
            else Ask(Action,TEXT("Leave the narthex?"),TEXT("Your fighters and equipment are saved on this device."),TEXT("Quit Vigil"),TEXT("i_door"),true);
            return;
        }
        PC.Menu(TEXT("quit")); return;
    }
    if (Cmd==TEXT("leave") || Cmd==TEXT("return"))
    {
        if (Cmd==TEXT("return") && !Confirmed && HostingParty())
        {
            Ask(Action,TEXT("End the night for everyone?"),
                TEXT("You are hosting. Leave now to bank your companions’ completed Watches and close the room, or stay to watch them fight."),
                TEXT("Close the room"),TEXT("i_party"),true);
            return;
        }
        if (Cmd==TEXT("leave") && !Confirmed)
        {
            const bool WaitingRoom=Frame().Phase==TEXT("waiting");
            const int32 Lost=Frame().Local()?Frame().Local()->Tesserae:0;
            const bool Host=Frame().Online && Frame().Host==Frame().LocalId;
            FString Note=WaitingRoom?FString():FString::Printf(TEXT("You forfeit %d tesserae and everything outside your purse. "),Lost);
            if (Host) Note+=TEXT("You are the host. This closes the room for everyone.");
            else if (WaitingRoom) Note=TEXT("You can rejoin the host while the room is open.");
            Ask(Action,WaitingRoom?TEXT("Leave this room?"):TEXT("Abandon this night?"),Note,TEXT("Return to the narthex"),TEXT("i_door"),true);
            return;
        }
        bSpectating=false;
        PC.Menu(TEXT("hub"));
        Go(TEXT("narthex"));
        return;
    }
    if (Cmd==TEXT("watch")) { bSpectating=true; Go(TEXT("fight")); return; }
    if (Cmd==TEXT("hero"))
    {
        Hero=FName(*Arg); Focus=TEXT("accept"); return;
    }
    if (Cmd==TEXT("new")) { Enter(TEXT("fighters")); bNewFighter=true; return; }
    if (Cmd==TEXT("accept") || Cmd==TEXT("edithero"))
    {
        if (!Confirmed && Cmd==TEXT("edithero") && (bNewFighter || !Saved(Profile,Hero)))
        {
            Ask(Action,TEXT("Create this fighter?"),FString::Printf(TEXT("%s will take place %d of %d in your roster. You can change their name and appearance in the mirror."),
                Info(Hero).Player,Profile.Roster.Num()+1,FVigilProfile::MaxRoster),TEXT("Create and customize"),Portrait(Hero));
            return;
        }
        if (bNewFighter || Fighter().Hero!=Hero)
            if (!Change(bNewFighter?TEXT("create"):TEXT("hero"),Hero.ToString())) return;
        Hero=Fighter().Hero;
        if (Cmd==TEXT("edithero") || bNewFighter) { bNewFighter=false; Enter(TEXT("customise"),TEXT("rename")); }
        else if (bOriginalNight && !History.IsEmpty() && History.Last().Page==TEXT("night"))
        {
            const FPage Prior=History.Pop(EAllowShrinking::No);
            Enter(TEXT("night"),Prior.Focus==TEXT("host")?TEXT("host"):TEXT("solo"),false);
        }
        else Enter(TEXT("night"),TEXT("solo"));
        return;
    }
    if (Cmd==TEXT("rename")) { BeginText(Action,Fighter().Name); return; }
    if (Cmd==TEXT("resetlook") && !Confirmed)
    {
        Ask(Action,TEXT("Restore this fighter’s look?"),TEXT("Return to the original face, build, skin, hair, voice and dye. Your name and equipment stay the same."),
            TEXT("Restore look"),TEXT("i_mirror"),true);
        return;
    }
    if (Cmd==TEXT("look"))
    {
        const FName Field(*Arg);
        const TArray<FString> Choices=Profile.LooksFor(Field);
        if (!Choices.Num()) return;
        const int32 At=FMath::Max(Choices.IndexOfByKey(Fighter().Look.FindRef(Field)),0);
        const int32 Offset=Delta?Delta:1;
        Change(Cmd,Arg+TEXT(" ")+Choices[(At+Choices.Num()+Offset)%Choices.Num()]);
        return;
    }
    if (Page==TEXT("practice"))
    {
        if (Cmd==TEXT("trial")) { PracticeTarget=TrialFor(FName(*Arg)).Id; return; }
        if (Cmd==TEXT("state")) { PracticeState=FName(*Arg); return; }
        if (Cmd==TEXT("difficulty")) { PracticeDifficulty=FName(*Arg); return; }
        if (Cmd==TEXT("beginpractice"))
        {
            const FString Options=(PracticeTarget.ToString()+TEXT(" ")+PracticeState.ToString()+TEXT(" ")+PracticeDifficulty.ToString()).ToLower();
            bStarting=PC.Menu(TEXT("practice"),Options);
            StartedAt=FPlatformTime::Seconds();
            if (!bStarting) Toast(TEXT("Could not start practice."));
            return;
        }
    }
    if (!Frame().Practice.IsNone() && (Page==TEXT("pause") || Page==TEXT("result")))
    {
        if (Cmd==TEXT("retry"))
        {
            if (PC.Menu(TEXT("retry"))) { Go(TEXT("fight")); LastTick=MAX_int32; }
            else Toast(TEXT("Could not restart practice."));
            return;
        }
        if (Cmd==TEXT("endpractice"))
        {
            const auto& D=Frame();
            PracticeTarget=D.Defence?FName(TEXT("guard_post")):D.Practice;
            PracticeState=D.State; PracticeDifficulty=D.Difficulty;
            bReturnToPractice=PC.Menu(TEXT("hub"));
            if (!bReturnToPractice) Toast(TEXT("Could not leave practice."));
            return;
        }
    }
    if (Page==TEXT("night") && Cmd==TEXT("format"))
    {
        bOriginalNight=Arg==TEXT("original");
        if (Focus.StartsWith(TEXT("format ")) || Focus.EndsWith(TEXT("boss")) || Focus==TEXT("originalhero"))
            Focus=Default=Action;
        // Only the boss panel changes. Keep the common targets available
        // for a second key or pad event before the next draw.
        Controls.RemoveAll([](const Control& C)
        {
            return C.Id.EndsWith(TEXT("boss")) || C.Id==TEXT("originalhero");
        });
        return;
    }
    if (Page==TEXT("night") && Cmd==TEXT("originalhero"))
    {
        const auto* Eligible=Account().Roster.FindByPredicate([](const FVigilFighter& F){ return OriginalHero(F.Hero); });
        const FName First=Eligible?Eligible->Hero:FName(TEXT("martim"));
        Enter(TEXT("fighters"),TEXT("hero ")+First.ToString().ToLower());
        Hero=First;
        return;
    }
    if (Page==TEXT("night") && !bOriginalNight)
    {
        if (Cmd==TEXT("firstboss")) { bBellfounder=!bBellfounder; return; }
        if (Cmd==TEXT("secondboss")) { bSounder=!bSounder; return; }
        if (Cmd==TEXT("thirdboss")) { bHour=!bHour; return; }
        if (Cmd==TEXT("lastboss")) { bKeeper=!bKeeper; return; }
    }
    if (Cmd==TEXT("state")) { State=FName(*Arg); return; }
    if (Cmd==TEXT("difficulty")) { Difficulty=FName(*Arg); return; }
    if (Cmd==TEXT("address")) { BeginText(Action,Address); return; }
    if (Cmd==TEXT("copy"))
    {
        const bool Code=PC.HasRoomService() && IsRoomCode(Frame().Address);
        const FString Invite=Code?Frame().Address.ToUpper():Frame().Address;
        if (!Invite.IsEmpty())
        {
            FPlatformApplicationMisc::ClipboardCopy(*Invite);
            Toast(Code?TEXT("Room code copied."):TEXT("Room address copied."));
        }
        return;
    }
    if (Cmd==TEXT("quick") || Cmd==TEXT("solo") || Cmd==TEXT("host") || Cmd==TEXT("join"))
    {
        if (Cmd==TEXT("join") && Address.IsEmpty()) { BeginText(TEXT("address"),Address); return; }
        if ((Cmd==TEXT("solo") || Cmd==TEXT("host")) && bOriginalNight && !OriginalHero(Fighter().Hero))
        {
            Ask(TEXT("originalhero"),TEXT("Choose an original fighter"),
                TEXT("Select the Kontaratos, Toxotes or Kandelaptes from the first three classes. To keep your current fighter, switch to Expanded."),
                TEXT("Choose fighter"),TEXT("i_trial_warden"));
            return;
        }
        if (Review && Review->bOrigin) { ++Review->Errors; return; }
        const FString Route=Cmd==TEXT("join")?Address:Cmd==TEXT("quick")?FString(TEXT("gilded lamplight")):NightRoute();
        bStarting=PC.Menu(Cmd==TEXT("quick")?FName(TEXT("solo")):Cmd,Route);
        StartedAt=FPlatformTime::Seconds();
        return;
    }
    if (Cmd==TEXT("ready")) { PC.Menu(Cmd,Frame().Local() && Frame().Local()->Ready?TEXT("0"):TEXT("1")); return; }
    if (Cmd==TEXT("start")) { PC.Menu(Cmd); return; }
    if (Cmd==TEXT("slot")) { Category=FMath::Clamp(FCString::Atoi(*Arg),0,5); Index=0; return; }
    if (Cmd==TEXT("pagechest") || Cmd==TEXT("pagepack"))
    {
        const bool Chest=Cmd==TEXT("pagechest");
        const int32 Count=Chest?Profile.Stash.Num():Fighter().Bag.Num();
        int32& NumberPage=Chest?Category:Index;
        NumberPage=FMath::Clamp(NumberPage+FCString::Atoi(*Arg),0,FMath::Max(0,Count-1)/GearPageSize);
        Section=Chest?TEXT("chest"):TEXT("pack");
        return;
    }
    if (Cmd==TEXT("next") || Cmd==TEXT("prev"))
    {
        Index=FMath::Max(0,Index+(Cmd==TEXT("next")?1:-1));
        return;
    }
    if (Cmd==TEXT("purse"))
    {
        const FVigilBody* Local=Frame().Local();
        if (Frame().Phase!=TEXT("choice") || !Local || Local->Drops.IsEmpty()) return;
        TArray<FName> Distinct;
        for (FName Loot:Local->Drops) if (Profile.Definition(Loot)) Distinct.AddUnique(Loot);
        if (Distinct.Num()>1 || (Distinct.Num()==1 && Local->Purse.IsNone()))
            PC.Menu(Cmd,Distinct[(Distinct.Find(Local->Purse)+1)%Distinct.Num()].ToString());
        return;
    }
    if (Cmd==TEXT("boon") || Cmd==TEXT("oath") || Cmd==TEXT("ring"))
    {
        const FVigilBody* Me=Frame().Local();
        if (!Me || Me->Out || Me->RungOut) return;
        const FName Id(*Arg);
        const bool Boon=Cmd==TEXT("boon"), Ring=Cmd==TEXT("ring");
        if (Boon && (Frame().Phase!=TEXT("boon") || !Me->Picked.IsNone() || !SentBoon.IsNone() || !Me->Offers.Contains(Id))) return;
        if (!Boon && (Frame().Phase!=TEXT("choice") || (!Ring && !Frame().OathOffers.Contains(Id)))) return;
        if (!Confirmed)
        {
            if (Ring)
            {
                const FString End=Frame().Watch>=9?TEXT("Dawn has come. "):TEXT("");
                const FString CompanyNotice=Frame().Online?TEXT(" Your companions can stay."):TEXT("");
                const FString GearSummary=Me->Drops.IsEmpty()?FString():Me->Drops.Num()==1?FString(TEXT(" and one piece of gear")):
                    FString::Printf(TEXT(" and all %d pieces of gear"),Me->Drops.Num());
                Ask(Action,TEXT("Ring out?"),End+FString::Printf(TEXT("Strike the semantron and leave with %d tesserae%s."),Me->Tesserae,*GearSummary)+CompanyNotice,
                    TEXT("Bank ")+Number(Me->Tesserae)+TEXT(" and leave"),TEXT("i_ring"));
            }
            else if (const FOffer* O=FindOffer(Id))
            {
                if (Boon && Frame().Until>0) ChosenBoon=Id;
                FString Note=Boon ? TEXT(" This blessing lasts until the end of this night.") :
                    FString::Printf(TEXT(" Clear Watch %s with %d tesserae before new finds. Fall and keep only experience and your purse."),
                        *Roman(Frame().Watch+1),After(Frame(),*Me,*O));
                if (Boon && InChord(*Me,O->Group)==ChordSize-1)
                {
                    const FChordText& Chord=ChordFor(O->Group);
                    Note=FString::Printf(TEXT(" This awakens %s. %s"),Chord.Title,*ChordDetail(Chord,*Me,Frame().State,Frame().Original,Id));
                }
                if (!Boon && Frame().Watch%3==0) Note+=TEXT(" Staying gives up the boss bonus.");
                if (!Boon && Frame().Online) Note+=TEXT(" Most votes win. The richest haul breaks a tie.");
                Ask(Action,O->Title,FString(OfferEffect(*O,Frame().Original))+Note,Boon?TEXT("Take this blessing"):Frame().Online?TEXT("Cast my vote"):TEXT("Swear this oath"),TEXT("m_")+Arg);
            }
            else PC.Menu(Cmd,Arg);
            return;
        }
        if (PC.Menu(Cmd,Arg) && Boon) SentBoon=Id;
        return;
    }
    if (Cmd==TEXT("tile"))
    {
        if (!Fighter().Tiles.IsValidIndex(TilePath)) return;
        const int32 Owned=Fighter().Tiles[TilePath];
        if (Tier!=Owned || Profile.Points()<=0)
        {
            Toast(Tier<Owned?TEXT("This tile is already set."):Tier>Owned?TEXT("Set the earlier tiles on this path first."):TEXT("Earn a tile every second level."));
            return;
        }
    }
    if (!Confirmed && (Cmd==TEXT("sell") || Cmd==TEXT("respec") || Cmd==TEXT("save") || Cmd==TEXT("load")))
    {
        if (Cmd==TEXT("sell"))
        {
            const FVigilGear* G=Fighter().FindGear(FCString::Atoi(*Arg));
            if (!G) return;
            Ask(Action,TEXT("Sell ")+ShortName(Profile,G->Id)+TEXT("?"),TEXT("This piece leaves your pack permanently. A saved build that needs it can no longer be worn."),
                TEXT("Sell for ")+Number(Profile.SellPrice(*G)),TEXT("i_sell"),true);
            return;
        }
        if (Cmd==TEXT("respec"))
        {
            Ask(Action,TEXT("Lift the mosaic?"),TEXT("Return every tile to your hand. You can lay them again on any path."),
               Profile.Fee()>0?TEXT("Pay ")+Number(Profile.Fee())+TEXT(" tesserae"):FString(TEXT("Lift for free")),TEXT("i_respec"),true);
            return;
        }
        const int32 I=FCString::Atoi(*Arg);
        if (Cmd==TEXT("load") || (Fighter().Builds.IsValidIndex(I) && Fighter().Builds[I].bSaved))
        {
            const bool Loading=Cmd==TEXT("load");
            Ask(Action,Loading?TEXT("Wear this build?"):TEXT("Replace this build?"),
                Loading?TEXT("Your equipment and mosaic will switch to the saved set. Unsaved choices are replaced."):TEXT("Your current equipment and mosaic replace the saved set in this slot."),
                Loading?TEXT("Wear build"):TEXT("Replace build"),TEXT("i_builds"),true);
            return;
        }
    }
    if (!Change(Cmd,Arg)) return;
    if (Cmd==TEXT("buy") || Cmd==TEXT("sell") || Cmd==TEXT("improve")) Cue(TEXT("buy"));
    if (Cmd==TEXT("equip") || Cmd==TEXT("remove") || Cmd==TEXT("dye") || Cmd==TEXT("load")) Cue(TEXT("equip"));
    if (Cmd==TEXT("tile") || Cmd==TEXT("respec")) Cue(TEXT("tile"));
    if (Cmd==TEXT("tile") && Tier<4) { ++Tier; Focus=TileId(TilePath,Tier); }
    if (Cmd==TEXT("active")) Hero=Fighter().Hero;
    if (Cmd==TEXT("store") || Cmd==TEXT("take"))
    {
        const bool ToChest=Cmd==TEXT("store");
        const auto& Target=ToChest?Profile.Stash:Fighter().Bag;
        int32& TargetPage=ToChest?Category:Index;
        TargetPage=FMath::Max(0,Target.Num()-1)/GearPageSize;
        Section=ToChest?TEXT("chest"):TEXT("pack");
        Focus=ToChest?TEXT("section chest"):TEXT("section pack");
        Cue(TEXT("equip"));
        Controls.Reset();
    }
    if ((Page==TEXT("armoury") || (Page==TEXT("mirror") && Section==TEXT("dress"))) &&
        (Cmd==TEXT("equip") || Cmd==TEXT("remove")))
        Focus=(Cmd==TEXT("equip")?TEXT("remove "):TEXT("equip "))+Arg;
    if (Cmd==TEXT("save")) Toast(TEXT("Build saved."));
    if (Cmd==TEXT("load")) Toast(TEXT("Build equipped."));
    if (Cmd==TEXT("buy")) Toast(TEXT("Purchased ")+ShortName(Profile,FName(*Arg))+TEXT("."));
}


void FVigilMenus::Highlight(Box R,bool Chosen)
{
    Border(R.Pad(3),Chosen?Lit:Gold,2);
    Gem(R.X-3,R.CY(),5,Lit); Gem(R.R()+3,R.CY(),5,Lit);
}

bool FVigilMenus::Button(const FString& Id,const FString& Value,Box R,Kind Style,bool Enabled,float Size)
{
    const bool Active=Hit(Id,R,Enabled);
    const bool Chosen=Style==Primary || Style==Selected;
    const bool Flat=Style==Quiet || Style==Tab;
    const float A=Enabled?1.f:.48f;
    const Color C=Style==Destructive?Rose:Chosen?Lit:Active?Paper:Parchment;
    if (!Flat || Active)
    {
        const uint32 Background=Chosen?(Active?0x642134:0x4A1827):(Active?0x4E2F1C:0x150F0D);
        Fill(R,Ink(Background,Flat?.77f:.93f*A));
        Image(TEXT("g_wash"),R,Ink(0xFBD389,Chosen?.085f:.038f));
        Border(R,Alpha(Active?Lit:Chosen?Gold:Bronze,.8f*A),1.4f);
        if (Chosen) Border(R.Pad(-5),Alpha(Bronze,.48f*A),1);
    }
    if (Active) Highlight(R,Chosen);
    Label(Value,R.CX(),R.CY(),Size,Alpha(C,A),Name,Mid,R.W-26);
    return Active;
}

void FVigilMenus::Header(const FString& TextLabel,bool bBack)
{
    const Box Head{64,24,1792,72};
    Fill(Head,Ink(0x100A09,.86f));
    Line(Head.X,Head.B(),Head.R(),Head.B(),Alpha(Bronze,.6f),1);
    if (bBack)
    {
        const bool SelectedBack=Hit(TEXT("back"),{74,29,205,62});
        if (SelectedBack) Fill({74,29,205,62},Ink(0x594021,.75f));
        Badge(TEXT("i_back"),111,60,17);
        Label(Prompt(TEXT("Back"),TEXT("B   Back")),142,60,26,SelectedBack?Lit:Paper,Name);
    }
    Caps(TextLabel,960,60,(Account().bSaveFailed || Account().bBackupFailed)?436:980,Mid,Leaf,20,5);
    Money(Profile.Tesserae,1817,60,30);
}

void FVigilMenus::Footer(const FString& Hint)
{
    const Box Foot{64,984,1792,70};
    Fill(Foot,Ink(0x100A09,.87f));
    Line(Foot.X,Foot.Y,Foot.R(),Foot.Y,Alpha(Bronze,.58f),1);
    if (Hint.IsEmpty())
    {
        Label(Fighter().Name,98,1019,29,Lit,Name,Left,450);
        const float LX=FMath::Min(450.f,Width(Fighter().Name,29,Name))+128;
        const FString XP=Fighter().Level>=20?FString(TEXT("Maximum level")):
            FString::Printf(TEXT("%d / %d XP"),Fighter().XP,Profile.XPNeeded());
        Label(FString::Printf(TEXT("%s     ·     Level %d     ·     %s"),Info(Fighter().Hero).Class,
            Fighter().Level,*XP),LX,1019,23,Parchment,Read,Left,880);
        Button(TEXT("visit settings"),TEXT("Settings"),{1640,991,200,56},Quiet,true,26);
    }
    else
    {
        Label(Hint,100,1019,22,Parchment,Read,Left,1080);
        Label(Prompt(TEXT("Arrows   Browse      Enter   Select      Esc   Back"),TEXT("D-pad   Browse      A   Select      B   Back")),
            1820,1019,21,Leaf,Strong,Right,610);
    }
}

void FVigilMenus::Status()
{
    if (bStarting)
    {
        Fade(.58f);
        Panel({610,455,700,170});
        Badge(TEXT("i_lamp"),716,540,44);
        Label(Page==TEXT("coop")?TEXT("Joining the company…"):TEXT("Lighting the nave…"),795,540,39,Paper,Name,Left,461);
    }
    if (Now<ToastUntil && !Message.IsEmpty())
    {
        const float W=FMath::Clamp(Width(Message,24,Strong)+82,260.f,1650.f);
        const float Y=bRecovering?1031:Page==TEXT("fight")?782:934;
        Fill({960-W/2,Y-31,W,62},Ink(0x150E0D,.97f));
        Border({960-W/2,Y-31,W,62},Bronze);
        Label(Message,960,Y,24,Lit,Strong,Mid,W-40);
    }
}

void FVigilMenus::SaveStatus()
{
    if (Account().bLoadFailed || Frame().Phase!=TEXT("hub") || (!Account().bSaveFailed && !Account().bBackupFailed)) return;
    // Place the action before modal controls are registered, so an open
    // question or text entry cannot accidentally activate a save.
    const float RightEdge=Page==TEXT("title")?1854.f:FMath::Min(1625.f,1763.f-Width(Number(Profile.Tesserae),30,Figure));
    const Box R{RightEdge-378,32,378,56};
    if (Account().bSaveFailed)
    {
        const bool Conflict=Account().Issue==EVigilProfileIssue::Conflict;
        Button(TEXT("retrysave"),Conflict?TEXT("Conflict  ·  Retry save"):TEXT("Unsaved  ·  Retry save"),
            {R.X,R.Y,209,R.H},Conflict?DefaultButton:Primary,true,21);
        Button(TEXT("savecopy"),TEXT("Save a copy"),{R.X+218,R.Y,160,R.H},Conflict?Primary:DefaultButton,true,22);
    }
    else
    {
        Fill(R,Ink(0x251A15,.92f));
        Label(TEXT("Saved    ·    Backup unavailable"),R.CX(),R.CY(),20,Leaf,Strong,Mid,R.W-17);
    }
}

void FVigilMenus::DrawMenu()
{
    if ((Page==TEXT("practice") || Page==TEXT("pause")) && Section==TEXT("guide")) { MoveList(); return; }
    if (Page==TEXT("practice")) { Practice(); return; }
    if (Page==TEXT("refit")) { Refit(); return; }
    if (!Frame().Practice.IsNone() && (Page==TEXT("pause") || Page==TEXT("result"))) { PracticeBreak(Page==TEXT("pause")); return; }
    if (Page==TEXT("title")) { Title(); return; }
    if (Page==TEXT("fighters")) { Fighters(); return; }
    if (Page==TEXT("narthex")) { Narthex(); return; }
    if (Page==TEXT("night")) { Night(); return; }
    if (Page==TEXT("coop")) { Company(); return; }
    if (Page==TEXT("waiting")) { Waiting(); return; }
    if (Page==TEXT("settings")) { Settings(); return; }
    if (Page==TEXT("pause")) { Pause(); return; }
    if (Page==TEXT("mirror")) { Mirror(); return; }
    if (Page==TEXT("customise")) { Customise(); return; }
    if (Page==TEXT("armoury")) { Armoury(); return; }
    if (Page==TEXT("market")) { Market(); return; }
    if (Page==TEXT("stash")) { Stash(); return; }
    if (Page==TEXT("talents")) { Talents(); return; }
    if (Page==TEXT("boon") || Page==TEXT("choice")) { Offers(); return; }
    if (Page==TEXT("result")) { Results(); return; }
    Title();
}

void FVigilMenus::Title()
{
    // The nave is live. Leave the eastern windows, lamp chains and marble
    // reflection unobscured rather than flattening them into a title painting.
    Image(TEXT("g_side"),{Screen.X,Screen.Y,1370-Screen.X,Screen.H},Ink(0x0E0809,.94f));
    Image(TEXT("g_rim"),Screen,Ink(0x1D1012,.51f));
    const float X=448;
    const float A=Profile.Settings.bReducedMotion ? 1.f : FMath::Clamp(float((Now-Since)*3.4),0.f,1.f);
    const float Y=(1-A)*(1-A)*13;
    Caps(TEXT("Constantinople"),X,150+Y,560,Mid,Alpha(Leaf,A),26,9);
    Label(TEXT("VIGIL"),X,264+Y,158,Alpha(Ink(0xFFF0CC),A),Name,Mid,578,18);
    Rule(159,370,578,.95f);
    Gem(X,370,8,Ink(0x3A1D19));
    Gem(X,370,5,Lit);
    if (Account().bLoadFailed)
    {
        if (Section==TEXT("profiles"))
        {
            Fade(.68f);
            Panel({195,174,1530,787});
            Label(TEXT("Choose another profile"),960,250,46,Paper,Name,Mid,1130);
            SavedProfiles();
            return;
        }
        Fill({130,406,636,584},Ink(0x100B09,.92f));
        Border({130,406,636,584},Alpha(Bronze,.8f));
        Label(TEXT("Profile unavailable"),X,471,47,Paper,Name,Mid,566);
        Label(ActiveSave,X,525,24,Leaf,Strong,Mid,536);
        Paragraph(Account().Message.IsEmpty()?FString(TEXT("Vigil could not read this profile. Retry the load or open another saved profile.")):Account().Message,
            {175,554,546,94},23,Parchment,Mid);
        Button(TEXT("retryload"),TEXT("Retry load"),{168,681,560,78},Primary,true,32);
        if (PlayerSaves.IsEmpty())
        {
            Button(TEXT("newprofile"),TEXT("New profile"),{168,773,560,68},DefaultButton,true,29);
            Label(TEXT("Start separately and keep your existing files."),X,864,20,Parchment,Read,Mid,537);
        }
        else Button(TEXT("section profiles"),TEXT("Switch profile"),{168,773,560,68},DefaultButton,true,29);
        Button(TEXT("quit"),TEXT("Quit"),{168,892,560,63},Quiet,true,27);
        return;
    }
    const bool Fresh=Profile.Receipts.IsEmpty();
    const FString PrimaryAction=Fresh?TEXT("visit fighters"):TEXT("quick");
    const Box Main{160,422,576,121};
    const bool Hot=Hit(PrimaryAction,Main);
    Fill(Main,Ink(Hot?0x581A2C:0x431421,.93f));
    Image(TEXT("g_wash"),Main,Ink(0xD59373,.078f));
    Border(Main,Hot?Gold:Bronze); Border(Main.Pad(-6),Alpha(Bronze,.69f),1);
    if (Hot) Highlight(Main,true);
    Badge(Seal(Fighter().Hero),229,482,42);
    Label(Fresh?TEXT("Choose fighter"):TEXT("Quick solo"),296,462,38,Paper,Name,Left,415);
    Label(FString::Printf(TEXT("%s  ·  %s  ·  Lv %d"),*Fighter().Name,Info(Fighter().Hero).Class,Fighter().Level),
        297,507,20,Leaf,Strong,Left,409);
    Button(Fresh?TEXT("quick"):TEXT("visit fighters"),Fresh?TEXT("Quick solo"):TEXT("Choose fighter"),{160,578,576,72},Quiet,true,37);
    Button(TEXT("visit coop"),TEXT("Co-op"),{160,658,576,72},Quiet,true,37);
    Button(TEXT("visit settings"),TEXT("Settings"),{160,738,576,72},Quiet,true,37);
    Rule(160,841,576,.62f);
    Button(TEXT("visit narthex"),TEXT("The narthex"),{160,866,576,62},Quiet,true,29);
    Button(TEXT("quit"),TEXT("Quit"),{160,951,576,52},Quiet,true,23);
}

void FVigilMenus::Fighters()
{
    Image(TEXT("g_side"),{Screen.X,Screen.Y,804-Screen.X,Screen.H},Ink(0x0D0808,.86f));
    if (!InspectFace()) Image(TEXT("g_side"),{1020,Screen.Y,Screen.R()-1020,Screen.H},Ink(0x0D0706,.59f),{1,0,-1,1});
    const bool ReturnToOriginal=bOriginalNight && !History.IsEmpty() && History.Last().Page==TEXT("night");
    Header(bNewFighter?TEXT("Create a fighter"):ReturnToOriginal?TEXT("Original night   ·   First three classes"):TEXT("Choose a fighter"));
    for (int32 I=0; I<int32(UE_ARRAY_COUNT(Heroes)); ++I)
    {
        const FFighterText& H=Heroes[I];
        const Box R{68,140.f+122*I,440,107};
        const FString Id=FString(TEXT("hero "))+H.Id;
        const bool Active=Hit(Id,R), Chosen=Hero==H.Id;
        const FVigilFighter* Owned=bNewFighter?nullptr:Saved(Profile,H.Id);
        if (Active || Chosen)
        {
            Fill(R,Ink(0x551A28,.94f)); Border(R,Gold); Border(R.Pad(-5),Alpha(Bronze,.42f),1);
            if (Active) Highlight(R,true);
        }
        else
        {
            Fill(R,Ink(0x100C0B,.77f)); Line(R.X+6,R.B(),R.R()-6,R.B(),Alpha(Bronze,.6f),1);
        }
        Badge(Portrait(H.Id),R.X+62,R.CY(),44);
        Label(H.Class,R.X+127,R.Y+37,33,Chosen?Lit:Paper,Name,Left,R.W-146);
        Caps(Owned ? Owned->Name : FString(H.Player),R.X+128,R.Y+76,R.W-150,Left,Leaf,17,1.7f);
    }
    const FFighterText& H=Info(Hero);
    const FVigilFighter* Owned=bNewFighter?nullptr:Saved(Profile,Hero);
    const auto* Live=Frame().Local();
    const auto* Equipped=Owned?PrimaryWeapon(Profile,*Owned):nullptr;
    const FName WeaponSet=Equipped?Equipped->WeaponSet:NAME_None;
    const auto ControlsText=Handling(Hero,WeaponSet);
    const FVigilKit& Kit=VigilCombat::Kit(Hero,WeaponSet);
    const bool UsePreview=Live && Live->Kind==Hero && Live->Build.WeaponSet==WeaponSet && !bNewFighter;
    const bool Full=!Owned && Profile.Roster.Num()>=FVigilProfile::MaxRoster;
    if (InspectFace())
    {
        // Keep the seven choices live and leave room for hair, ears and
        // shoulder armour. Selecting a new hero stays at the same distance.
        Fill({561,894,1291,139},Ink(0x100C09,.92f));
        Border({561,894,1291,139},Alpha(Bronze,.72f));
        Badge(Seal(Hero),640,964,45);
        Label(Owned?Owned->Name:FString(H.Player),711,946,38,Paper,Name,Left,470);
        Caps(H.Class,711,993,455,Left,Gold,18,2);
        if (Full)
            Button(TEXT("visit mirror"),TEXT("Choose from the roster"),{1291,936,524,63},Primary);
        else
        {
            Button(TEXT("edithero"),TEXT("Customize"),{1227,936,241,63},DefaultButton,true,27);
            Button(TEXT("accept"),Owned?TEXT("Choose fighter"):TEXT("Create fighter"),{1482,936,333,63},Primary,true,28);
        }
        return;
    }
    const Box R{1190,126,662,907};
    Panel(R);
    Badge(Seal(Hero),1259,205,43);
    Caps(H.Role,1324,181,346,Left,Gold,17);
    const FString OffHand=TEXT("off_")+Hero.ToString();
    const bool Two=WeaponSet.IsNone() && Atlas.Contains(FName(*OffHand,FNAME_Find));
    Label(H.Class,1322,226,50,Paper,Name,Left,Two?310:367);
    if (Two) Badge(OffHand,1692,228,37);
    Badge(WeaponArt(Hero,WeaponSet,Equipped?Equipped->Tier:1),1767,201,58);
    Label(Kit.Weapon,1229,286,25,Leaf,Strong,Left,563);
    Paragraph(Kit.Passive,{1229,309,580,72},23,Parchment,Left,Read);
    Rule(1226,401,590);
    const FString Keys[]={Bind(TEXT("attack")),ChargeKey(),Bind(TEXT("guard")),Bind(TEXT("guard"))+TEXT(" + ")+Bind(TEXT("attack"))};
    const TCHAR* Moves[]={ControlsText.Tap,ControlsText.Charged,Kit.Guard,ControlsText.Check};
    for (int32 I=0;I<4;++I)
    {
        const float Y=439+I*45;
        Keycap(Keys[I],{1228,Y-16,125,33});
        Label(Moves[I],1376,Y,23,Paper,Strong,Left,441);
    }
    Rule(1226,614,590);
    for (int32 I=0;I<3;++I)
    {
        const FVigilSkill& Skill=Kit.Skills[I];
        const float Y=650+I*96;
        Badge(SkillIcon(Skill.Id),1259,Y+11,30);
        Keycap(Bind(Actions[9+I]),{1220,Y+43,79,28});
        Label(Skill.Name,1314,Y,28,Lit,Name,Left,377);
        const int32 Cost=UsePreview?VigilCombat::Cost(*Live,I):Skill.Cost;
        Label(FString::Printf(TEXT("%d   ·   %.1f s"),Cost,Skill.CooldownMs*.001f),1811,Y,19,Leaf,Strong,Right,109);
        Paragraph(Skill.Description,{1314,Y+19,499,56},20,Parchment);
    }
    Button(TEXT("edithero"),TEXT("Customize"),{1227,936,241,63},DefaultButton,!Full,27);
    Button(TEXT("accept"),Full?TEXT("Roster full"):Owned?TEXT("Choose fighter"):TEXT("Create fighter"),{1482,936,333,63},Primary,!Full,28);
    if (Full) Button(TEXT("visit mirror"),TEXT("Choose from the roster"),{612,924,476,76},Primary);
    else
    {
        const int32 Health=FMath::RoundToInt(UsePreview?Live->MaxHp:Kit.Health);
        const int32 Stamina=FMath::RoundToInt(UsePreview?Live->MaxStamina:Kit.Stamina);
        Image(TEXT("g_halo"),{509,947,676,159},Ink(0x0E0807,.95f));
        Badge(TEXT("i_health"),654,1016,17);
        Label(Number(Health)+TEXT(" health"),685,1016,22,Paper,Strong,Left,137,0,true);
        Gem(847,1016,4,Gold);
        Badge(TEXT("i_stamina"),897,1016,17);
        Label(Number(Stamina)+TEXT(" stamina"),928,1016,22,Paper,Strong,Left,159,0,true);
    }
}

void FVigilMenus::Narthex()
{
    // Keep the painted vendors underneath their controls at all aspect ratios.
    if (Screen.W>1921.f || Screen.H>1081.f) { Fit(TEXT("narthex"),Screen); Fade(.57f); }
    Image(TEXT("narthex"),{0,0,1920,1080});
    Fade(.13f);
    Header(TEXT("The narthex"));
    // The labels follow their painted subjects within the safe area.
    struct FStation { const TCHAR* Route; const TCHAR* Title; const TCHAR* Job; const TCHAR* Icon; float X,Y,W; };
    static constexpr FStation Stations[]={
        {TEXT("night"),TEXT("Basil"),TEXT("Start a night"),TEXT("i_door"),1248,616,286},
        {TEXT("practice"),TEXT("Practice"),TEXT("Post & bosses"),TEXT("i_practice"),901,450,310},
        {TEXT("armoury"),TEXT("Theodote"),TEXT("Armoury"),TEXT("i_armourer"),288,818,306},
        {TEXT("talents"),TEXT("Zoe"),TEXT("Talent mosaic"),TEXT("i_mosaic"),1615,842,318},
        {TEXT("market"),TEXT("Miriam"),TEXT("Silks & charms"),TEXT("i_market"),516,357,330},
        {TEXT("stash"),TEXT("The chest"),TEXT("Shared stash"),TEXT("i_stash"),824,842,301},
        {TEXT("mirror"),TEXT("Bronze mirror"),TEXT("Fighters & builds"),TEXT("i_mirror"),1604,294,363}
    };
    for (const FStation& S:Stations)
    {
        const Box R{S.X-S.W*.5f,S.Y-51,S.W,102};
        const bool Active=Hit(FString(TEXT("visit "))+S.Route,R);
        Panel(R,TEXT("f_panel"),Active?Ink(0x591B2C):Ink(0x100B0A),.95f,17);
        if (Active) Highlight(R,true);
        Badge(S.Icon,R.X+57,R.CY(),31);
        Label(S.Title,R.X+103,S.Y-15,32,Paper,Name,Left,R.W-127);
        Caps(S.Job,R.X+103,S.Y+20,R.W-129,Left,Leaf,17,1);
    }
    Footer();
}

void FVigilMenus::FighterStage(const FString& Heading)
{
    // The controller places the equipped fighter to the left of the panel.
    Image(TEXT("g_side"),{551,Screen.Y,Screen.R()-551,Screen.H},Ink(0x0B0706,.72f),{1,0,-1,1});
    Image(TEXT("g_wash"),{Screen.X,771,Screen.W,Screen.B()-771},Ink(0x0C0807,.94f),{0,1,1,-1});
    Header(Heading);
    const auto& HeroInfo=Info(Fighter().Hero);
    const FString Identity=FString::Printf(TEXT("%s    ·    Level %d"),HeroInfo.Class,Fighter().Level);
    const float NameW=FMath::Min(434.f,FMath::Max(Width(Fighter().Name,37,Name),Width(Identity,21,Strong)));
    const float Start=434-(NameW+99)*.5f;
    Fill({Start-21,869,NameW+143,95},Ink(0x130C0A,.83f));
    Badge(Seal(Fighter().Hero),Start+37,916,38);
    Label(Fighter().Name,Start+98,899,37,Paper,Name,Left,NameW);
    Label(Identity,Start+98,938,21,Leaf,Strong,Left,NameW);
}

void FVigilMenus::Practice()
{
    FighterStage(TEXT("Practice"));
    Panel({754,129,1101,824});
    const float X=802,MaxX=1806,Span=MaxX-X;
    const auto& Trial=TrialFor(PracticeTarget);
    Caps(TEXT("Opponent"),X,181,148);
    const bool Defending=PracticeTarget==TEXT("guard_post");
    const bool Post=PracticeTarget==TEXT("practice_post");
    const FString Opponent=(Post || Defending)?FString(Trial.Title):Human(PracticeTarget);
    Label(Opponent,X+162,181,26,Lit,Name,Left,416);
    Label(TEXT("Use your current gear and talents."),MaxX,181,22,Parchment,Read,Right,404);
    const int32 Count=int32(UE_ARRAY_COUNT(Trials));
    const float Gap=8.f,Cell=(Span-(Count-1)*Gap)/Count;
    for (int32 I=0;I<Count;++I)
    {
        const auto& T=Trials[I];
        const Box R{X+I*(Cell+Gap),216,Cell,136};
        const bool Hot=Hit(FString(TEXT("trial "))+T.Id,R);
        const bool SelectedTrial=PracticeTarget==T.Id;
        Fill(R,Ink(SelectedTrial?0x551B29:0x241A16));
        Image(TEXT("g_wash"),R,Ink(0xF1AE77,SelectedTrial?.13f:.04f));
        Border(R,SelectedTrial?Gold:Alpha(Bronze,.6f));
        if (Hot) Highlight(R,true);
        Badge(T.Icon,R.CX(),R.Y+47,34);
        const FName Id(T.Id);
        const TCHAR* Short=Id==TEXT("practice_post")?TEXT("Post"):Id==TEXT("guard_post")?TEXT("Guard"):
            Id==TEXT("chain_warden")?TEXT("Warden"):Id==TEXT("bellfounder")?TEXT("Founder"):
            Id==TEXT("porphyry_empress")?TEXT("Empress"):T.Title;
        Label(Short,R.CX(),R.Y+105,24,SelectedTrial?Lit:Paper,Name,Mid,Cell-8);
        if (SelectedTrial) Gem(R.R()-15,R.Y+15,5,Gold);
    }
    Caps(Trial.Watch,X,394,163,Left,Gold,17,1.4f);
    const bool AimOnly=VigilCombat::Detail::Weapon(Fighter().Hero,EquippedSet(Profile,Fighter())).bAim;
    Paragraph(Defending && AimOnly?
        TEXT("Aiming leaves you exposed. Dodge the ivory sweep and the red slam, then strike back."):
        Trial.Advice,{X+180,361,Span-180,70},22,Parchment);
    Rule(X,446,Span);
    const int32 N=NaveIndex(PracticeState),D=DifficultyIndex(PracticeDifficulty);
    Caps(TEXT("Nave"),X,484,226);
    Label(Naves[N].Why,MaxX,484,22,Parchment,Read,Right,762);
    for (int32 I=0;I<3;++I)
    {
        const auto& T=Naves[I];
        const Box R{X+I*340,518,324,112};
        const bool Hot=Hit(FString(TEXT("state "))+T.Id,R);
        Fit(FString(TEXT("nave_"))+T.Id,R,Ink(0xFFFFFF,N==I?1.f:.62f));
        Image(TEXT("g_wash"),R,Ink(0x070604,.99f),{0,1,1,-1});
        Fill({R.X,R.B()-47,R.W,47},Ink(0x120C09,.71f));
        Border(R,N==I?Gold:Alpha(Bronze,.6f),N==I?3:1);
        if (Hot) Highlight(R,true);
        Label(Human(T.Id),R.X+19,R.B()-25,26,N==I?Lit:Paper,Name,Left,230);
        if (N==I) Badge(TEXT("i_check"),R.R()-28,R.B()-25,16);
    }
    Caps(TEXT("Difficulty"),X,674,265);
    const FString Challenge=Defending?FString(TEXT("Watch the arm for a sweep or a slam.")):
        Post?FString(TEXT("The post cannot strike back.")):
        FString::Printf(TEXT("Enemy health   %d%%       ·       Damage   %d%%"),HPScale[D],DamageScale[D]);
    Label(Challenge,MaxX,674,22,Parchment,Read,Right,655);
    for (int32 I=0;I<4;++I)
    {
        const TCHAR* Id=DifficultyNames[I];
        const Box R{X+255*I,707,239,68};
        const bool Hot=Hit(FString(TEXT("difficulty "))+Id,R);
        Fill(R,Ink(I==D?0x56202B:0x251A15));
        Border(R,I==D?Gold:Alpha(Bronze,.5f));
        if (Hot) Highlight(R,true);
        Badge(FString(TEXT("i_"))+Id,R.X+32,R.CY(),21);
        Label(Human(Id),R.X+69,R.CY(),27,I==D?Lit:Paper,Name,Left,152);
    }
    Rule(X,809,Span);
    Badge(TEXT("i_fervour"),X+20,872,18);
    Paragraph(Defending?TEXT("Step away to pause the drill."):
        Post?TEXT("Fervour refills every 5 seconds."):TEXT("One second wind per bout."),
        {X+57,837,289,71},21,Leaf);
    Button(TEXT("section guide"),TEXT("Moves and skills"),{1168,836,288,73},DefaultButton,true,28);
    Button(TEXT("beginpractice"),TEXT("Begin practice"),{1473,836,333,73},Primary,true,31);
    Footer(Prompt(TEXT("No rewards or losses.      Drag or use Z / C to turn the fighter."),TEXT("No rewards or losses.      Right stick to turn the fighter.")));
}

void FVigilMenus::MoveList()
{
    Fade(.7f);
    Panel({411,83,1098,912});
    const FName KindId=Fighter().Hero;
    const auto& H=Info(KindId);
    const FVigilBody* Live=Frame().Local();
    const bool Match=Live && Live->Kind==KindId;
    const FName WeaponSet=Match?Live->Build.WeaponSet:EquippedSet(Profile,Fighter());
    const auto ControlsText=Handling(KindId,WeaponSet);
    const auto& Kit=VigilCombat::Kit(KindId,WeaponSet);
    Badge(Seal(KindId),514,173,45);
    Caps(TEXT("Moves and skills"),592,149,660);
    Label(H.Class,590,193,46,Paper,Name,Left,676);
    const auto* Equipped=PrimaryWeapon(Profile,Fighter());
    Badge(WeaponArt(KindId,WeaponSet,Equipped?Equipped->Tier:1),1391,176,61);
    Paragraph(Kit.Passive,{477,230,978,68},24,Parchment);
    Rule(477,309,978);
    const FString Attack=Bind(TEXT("attack")),Guard=Bind(TEXT("guard"));
    const FString Keys[]={Attack,ChargeKey(),Guard,Guard+TEXT(" + ")+Attack,
        Bind(TEXT("dodge")),Bind(TEXT("lock")),Bind(TEXT("sprint")),Bind(TEXT("flask"))};
    const TCHAR* Moves[]={ControlsText.Tap,ControlsText.Charged,Kit.Guard,ControlsText.Check,TEXT("Dodge"),TEXT("Lock on"),TEXT("Sprint"),TEXT("Drink flask")};
    for (int32 I=0;I<8;++I)
    {
        const float X=I<4?477:1153,Y=346+(I%4)*45;
        Keycap(Keys[I],{X,Y-17,I<4?143.f:116.f,34});
        Label(Moves[I],X+(I<4?164:136),Y,22,Paper,Strong,Left,I<4?476:163);
    }
    Rule(477,515,978);
    for (int32 I=0;I<3;++I)
    {
        const FVigilSkill& S=Kit.Skills[I];
        const int32 Cost=Match?VigilCombat::Cost(*Live,I):S.Cost;
        const float Y=564+I*109;
        Badge(SkillIcon(S.Id),525,Y+14,35);
        Keycap(Bind(Actions[9+I]),{474,Y+53,102,30});
        Label(S.Name,604,Y,32,Lit,Name,Left,541);
        Label(FString::Printf(TEXT("%d Fervour    ·    %.1f s"),Cost,S.CooldownMs*.001f),1448,Y,21,Leaf,Strong,Right,275);
        Paragraph(S.Description,{605,Y+19,843,63},22,Parchment);
    }
    Button(TEXT("finish"),Prompt(TEXT("Back"),TEXT("B     Back")),{783,886,354,67},Primary);
}

void FVigilMenus::PracticeTotals(Box R,bool Compact)
{
    const auto& D=Frame();
    const float Elapsed=FMath::Max(Vigil::Rate,D.PracticeEnd-D.PracticeStart+1)*Vigil::Dt;
    const FString Stats[]={Number(FMath::RoundToInt(D.PracticeLast)),Number(FMath::RoundToInt(D.PracticeDamage)),
        Number(D.PracticeHits),FString::Printf(TEXT("%.1f"),D.PracticeDamage/Elapsed)};
    constexpr const TCHAR* Fields[]={TEXT("Last hit"),TEXT("Total"),TEXT("Hits"),TEXT("DPS")};
    for (int32 I=0;I<4;++I)
    {
        const float Cell=R.W*.25f,X=R.X+I*Cell;
        if (I) Line(X,R.Y+8,X,R.B()-8,Alpha(Bronze,.59f),1);
        Caps(Fields[I],X+Cell*.5f,R.Y+R.H*.24f,Cell-11,Mid,Leaf,Compact?15:17,1.2f);
        Label(Stats[I],X+Cell*.5f,R.Y+R.H*.70f,Compact?28:36,I==3?Gold:Paper,Figure,Mid,Cell-14);
    }
}

void FVigilMenus::PracticeBreak(bool Paused)
{
    const auto& D=Frame();
    const auto& Trial=TrialFor(D.Defence?FName(TEXT("guard_post")):D.Practice);
    const bool Won=D.Result==TEXT("won");
    Fade(.65f);
    if (Paused)
    {
        Panel({584,91,752,897});
        Caps(TEXT("Practice    ·    ")+FString(Trial.Title),960,159,604,Mid);
        Label(TEXT("Paused"),960,226,56,Paper,Name,Mid,602);
        Rule(667,276,586);
        PracticeTotals({654,294,612,83},false);
        Label(Human(D.State)+TEXT("      ·      ")+Human(D.Difficulty),960,411,22,Parchment,Strong,Mid,569);
        Button(TEXT("resume"),TEXT("Resume"),{702,461,516,72},Primary);
        Button(TEXT("retry"),TEXT("Retry"),{702,549,516,71});
        Button(TEXT("section guide"),TEXT("Moves and skills"),{702,636,516,71});
        Button(TEXT("visit settings"),TEXT("Settings and controls"),{702,723,516,71});
        Button(TEXT("endpractice"),TEXT("End practice"),{702,810,516,71});
        Label(TEXT("No rewards or losses in practice."),960,927,21,Parchment,Read,Mid,588);
        return;
    }
    Panel({482,158,956,755});
    Caps(TEXT("Practice    ·    ")+Human(D.State)+TEXT("    ·    ")+Human(D.Difficulty),960,225,809,Mid);
    Badge(Trial.Icon,960,321,60);
    Label(Won?TEXT("Trial won"):TEXT("You fell"),960,442,68,Paper,Name,Mid,780);
    Label(Trial.Title,960,508,30,Leaf,Name,Mid,752);
    Rule(583,555,754);
    PracticeTotals({598,576,724,94},false);
    Label(TEXT("Practice leaves your night record and rewards unchanged."),960,723,23,Parchment,Read,Mid,765);
    Button(TEXT("retry"),TEXT("Retry"),{588,782,340,73},Primary);
    Button(TEXT("endpractice"),TEXT("End practice"),{950,782,383,73});
}

void FVigilMenus::Speaker(FName Id)
{
    const TCHAR* Job=TEXT("Doorkeeper");
    const TCHAR* QuoteText=TEXT("“It’s only a floor. Tell yourself that and lift your feet.”");
    if (Id==TEXT("basil") && bOriginalNight)
        QuoteText=TEXT("“Twenty seconds for a blessing. Thirty-five to swear an oath or ring out.”");
    if (Id==TEXT("theodote")) { Job=TEXT("Armourer"); QuoteText=TEXT("“You brought it back bent. You brought it back.”"); }
    if (Id==TEXT("miriam")) { Job=TEXT("Silk trader of Pera"); QuoteText=TEXT("“Blue sold out. Everyone wants to die in blue.”"); }
    Badge(TEXT("p_")+Id.ToString(),310,394,180);
    Arc(310,394,184,1,Gold,2);
    Arc(310,394,191,1,Alpha(Bronze,.75f),1);
    Caps(Job,310,632,419,Mid);
    Label(Human(Id),310,690,59,Paper,Name,Mid,431);
    Rule(139,748,342);
    Paragraph(QuoteText,{103,766,414,133},28,Parchment,Mid,Quote);
}

FName FVigilMenus::ActiveWeaponSet() const
{
    if (Frame().Original && Frame().Phase!=TEXT("hub")) return NAME_None;
    return EquippedSet(Account(),Fighter());
}

FString FVigilMenus::NightRoute() const
{
    FString Route=State.ToString().ToLower()+TEXT(" ")+Difficulty.ToString().ToLower();
    if (bOriginalNight) return Route+TEXT(" original");
    if (bBellfounder) Route+=TEXT(" bellfounder");
    if (bSounder) Route+=TEXT(" sounder");
    if (bHour) Route+=TEXT(" horologist");
    if (bKeeper) Route+=TEXT(" keeper");
    return Route;
}

void FVigilMenus::Night()
{
    Fit(TEXT("narthex"),Screen); Fade(.68f);
    Header(TEXT("Set the watch"));
    Speaker(TEXT("basil"));
    Panel({570,142,1281,802});
    Caps(TEXT("State of the nave"),623,182,289);
    Label(Prompt(TEXT("N   Switch"),TEXT("Y   Switch")),1055,182,19,Leaf,Strong,Right,128);
    Button(TEXT("format expanded"),TEXT("Expanded   ·   12 Watches"),{1080,155,350,53},bOriginalNight?DefaultButton:Selected,true,24);
    Button(TEXT("format original"),TEXT("Original   ·   9 Watches"),{1446,155,350,53},bOriginalNight?Selected:DefaultButton,true,24);
    const int32 N=NaveIndex(State),D=DifficultyIndex(Difficulty);
    for (int32 I=0;I<3;++I)
    {
        const FNaveText& Data=Naves[I];
        const Box R{623.f+397*I,218,378,143};
        const bool Active=Hit(FString(TEXT("state "))+Data.Id,R);
        Fit(FString(TEXT("nave_"))+Data.Id,R,Ink(0xFFFFFF,N==I?1.f:.72f));
        Image(TEXT("g_wash"),R,Ink(0x070604,.99f),{0,1,1,-1});
        Fill({R.X,R.B()-68,R.W,68},Ink(0x100B09,.7f));
        Border(R,N==I?Gold:Alpha(Bronze,.68f),N==I?3:1);
        if (Active) Highlight(R,true);
        Label(Human(Data.Id),R.X+24,R.B()-36,33,Paper,Name,Left,208);
        Label(Mult(Data.Multiplier),R.R()-25,R.B()-36,24,Lit,Strong,Right,100);
    }
    Label(Naves[N].Why,623,391,25,Parchment,Read,Left,1165);
    Rule(623,420,1173);
    Caps(TEXT("Difficulty"),623,454,465);
    Label(bOriginalNight?TEXT("Ring out after any Watch. Dawn ends the night at IX."):
        TEXT("Ring out after any Watch. Dawn comes at IX. You can stay until XII."),
        1795,454,21,Leaf,Read,Right,870);
    for (int32 I=0;I<4;++I)
    {
        const Box R{623.f+297*I,482,281,65};
        const TCHAR* Id=DifficultyNames[I];
        const bool Active=Hit(FString(TEXT("difficulty "))+Id,R);
        Fill(R,Ink(I==D?0x56202B:0x251A15));
        Border(R,I==D?Gold:Alpha(Bronze,.47f));
        if (Active) Highlight(R,true);
        Badge(FString(TEXT("i_"))+Id,R.X+36,R.CY(),22);
        Label(Human(Id),R.X+74,R.CY(),28,Paper,Name,Left,188);
    }
    for (int32 I=0;I<3;++I)
    {
        const float Y=600.f+77.f*I;
        if (I==2)
        {
            Badge(TEXT("i_tesserae"),644,Y,20);
            Label(TEXT("Loot"),679,Y,25,Lit,Read,Left,200);
            Label(Mult(Naves[N].Multiplier*DifficultyLoot[D]),1064,Y,28,Lit,Strong,Right,152);
        }
        else
        {
            Label(I?TEXT("Enemy damage"):TEXT("Enemy health"),623,Y,25,Parchment,Read,Left,320);
            Label(Number(I?DamageScale[D]:HPScale[D])+TEXT("%"),1064,Y,28,Leaf,Strong,Right,110);
            Line(623,Y+38,1064,Y+38,Alpha(Bronze,.48f),1);
        }
    }
    if (bOriginalNight)
    {
        const auto& Owner=Fighter();
        const bool Eligible=OriginalHero(Owner.Hero);
        Fill({1126,566,670,220},Ink(0x14100D,.84f));
        Border({1126,566,670,220},Alpha(Bronze,.55f));
        Badge(TEXT("i_trial_warden"),1193,622,42);
        Label(TEXT("The Chain-Warden"),1256,601,32,Lit,Name,Left,511);
        Label(TEXT("Watches III, VI and IX    ·    Dawn at IX"),1256,642,22,Leaf,Strong,Left,511);
        Line(1151,679,1770,679,Alpha(Bronze,.61f),1);
        if (Eligible)
        {
            const bool Refit=!EquippedSet(Account(),Owner).IsNone();
            const FString Weapon=OriginalWeapon(Owner.Hero);
            Label(Refit?Weapon+TEXT(" for this night only"):Owner.Name+TEXT("    ·    ")+Weapon,
                1151,711,24,Paper,Strong,Left,615);
            Label(Refit?TEXT("Your Armoury refit returns after the night."):TEXT("Nine blessings    ·    Three chords    ·    Six oaths"),
                1151,751,22,Parchment,Read,Left,615);
        }
        else
        {
            Paragraph(TEXT("Choose a Kontaratos, Toxotes or Kandelaptes."),{1151,689,325,84},22,Paper);
            Button(TEXT("originalhero"),TEXT("Choose fighter"),{1490,698,276,65},DefaultButton,true,26);
        }
    }
    else
    {
        const TCHAR* Picks[]={bBellfounder?TEXT("bellfounder"):TEXT("chain_warden"),
            bSounder?TEXT("sounder"):TEXT("porphyry_empress"),bHour?TEXT("horologist"):TEXT("quadriga"),
            bKeeper?TEXT("keeper"):TEXT("echo")};
        constexpr const TCHAR* Routes[]={TEXT("firstboss"),TEXT("secondboss"),TEXT("thirdboss"),TEXT("lastboss")};
        static_assert(UE_ARRAY_COUNT(Picks)==UE_ARRAY_COUNT(Routes));
        for (int32 I=0;I<int32(UE_ARRAY_COUNT(Picks));++I)
        {
            const auto& Opponent=TrialFor(Picks[I]);
            const Box Choice{1126,566.f+57*I,670,51};
            const bool Hot=Hit(Routes[I],Choice,true,true);
            Fill(Choice,Ink(Hot?0x472316:0x211815));
            Border(Choice,Alpha(Bronze,.55f));
            if (Hot) Highlight(Choice,true);
            Caps(Opponent.Watch,Choice.X+26,Choice.CY(),156,Left,Leaf,18);
            Line(Choice.X+183,Choice.Y+12,Choice.X+183,Choice.B()-12,Alpha(Bronze,.61f),1);
            Label(TEXT("‹"),Choice.X+218,Choice.CY(),32,Gold,Name,Mid);
            Badge(Opponent.Icon,Choice.X+268,Choice.CY(),20);
            Label(Opponent.Title,Choice.X+310,Choice.CY(),28,Lit,Name,Left,303);
            Label(TEXT("›"),Choice.R()-30,Choice.CY(),32,Gold,Name,Mid);
        }
    }
    Rule(623,800,1173);
    Button(TEXT("visit coop"),PC.HasRoomService()?TEXT("Join a room"):TEXT("Join by address"),{623,828,378,74},DefaultButton,true,27);
    Button(TEXT("host"),TEXT("Host co-op"),{1020,828,378,74},DefaultButton,true,27);
    Button(TEXT("solo"),TEXT("Play alone"),{1417,828,378,74},Primary,true,30);
    Footer();
}

void FVigilMenus::Company()
{
    const bool Service=PC.HasRoomService();
    Fit(TEXT("key-art"),Screen); Fade(.57f);
    Header(TEXT("Co-op"));
    Panel({548,173,824,771});
    Badge(TEXT("i_party"),960,287,47);
    Label(TEXT("Fight together"),960,380,59,Paper,Name,Mid,720);
    Paragraph(Service?TEXT("Up to four fighters. Choose a nave and difficulty, then share the five-letter room code with your companions."):
        TEXT("Up to four fighters on one network. The host chooses the nave and difficulty before opening the room."),
        {634,434,652,93},25,Parchment,Mid);
    Button(TEXT("visit night"),TEXT("Set up a night"),{640,551,640,79},Primary);
    Rule(641,669,638);
    Caps(Service?TEXT("Join by code or address"):TEXT("Join a host"),640,715,640);
    Button(TEXT("address"),Address.IsEmpty()?(Service?TEXT("Room code or address"):TEXT("Enter address or IP")):
        Address,{640,751,444,78},DefaultButton,true,26);
    Button(TEXT("join"),TEXT("Join"),{1100,751,180,78},Primary);
    Label(TEXT("Original rooms take the Kontaratos, Toxotes and Kandelaptes."),960,867,21,Leaf,Strong,Mid,716);
    Label(OriginalHero(Fighter().Hero)?TEXT("You carry your first weapon for that night. Your refit stays yours."):
        TEXT("Choose one of the first three classes in Fighters before joining."),
        960,902,21,Parchment,Read,Mid,716);
    Footer();
}

void FVigilMenus::Waiting()
{
    const FVigilFrame& D=Frame();
    const bool Host=D.LocalId==D.Host;
    const FVigilBody* Me=D.Local();
    const bool Ready=Host && Me && Me->Ready &&
        !D.Bodies.ContainsByPredicate([](const FVigilBody& B){return B.IsHero() && !B.Ready;});
    // Move to Start once when the last fighter readies. A host can still
    // navigate back to the invite or stand down until readiness changes.
    if (Dialog.Action.IsEmpty() && !bEditing && Ready!=bCouldStart)
    {
        bCouldStart=Ready;
        Default=Ready?TEXT("start"):TEXT("ready");
        if (Ready || Focus==TEXT("start")) Select(Default,false);
    }
    Fit(TEXT("key-art"),Screen); Fade(.67f);
    Header(TEXT("The company"));
    Panel({500,143,920,800});
    const bool Code=PC.HasRoomService() && IsRoomCode(D.Address);
    const bool Opening=D.Address.IsEmpty();
    Caps(Opening?TEXT("Opening the room"):Code?(Host?TEXT("Share this room code"):TEXT("Room code")):
        (Host?TEXT("Share this room address"):TEXT("Room address")),960,215,720,Mid);
    const Box Invite{591,251,738,84};
    const bool Hot=Hit(TEXT("copy"),Invite,!Opening);
    Fill(Invite,Ink(Hot?0x4A2C17:0x0C0908,.91f));
    Border(Invite,Hot?Lit:Alpha(Bronze,.71f));
    if (Hot) Highlight(Invite);
    if (Opening) Label(PC.HasRoomService()?TEXT("Requesting a code…"):TEXT("Opening room…"),960,293,32,Leaf,Name,Mid,618);
    else
    {
        Label(Code?D.Address.ToUpper():D.Address,960,293,Code?49:38,Paper,Strong,Mid,579,Code?14.f:0.f);
        Badge(TEXT("i_copy"),1275,293,20);
    }
    const FString FirstBoss=D.Bellfounder?TEXT("Bellfounder"):TEXT("Chain-Warden");
    const FString SecondBoss=D.Sounding?TEXT("Sounder"):TEXT("Porphyry Empress");
    const FString ThirdBoss=D.Hour?TEXT("Horologist"):TEXT("Quadriga");
    const FString FinalBoss=D.Keeper?TEXT("Keeper"):TEXT("Echo");
    Label(Human(D.State)+TEXT("   ·   ")+Human(D.Difficulty)+TEXT("   ·   ")+Mult(D.RewardNow),
        960,360,22,Parchment,Strong,Mid,760);
    Label(D.Original?FString(TEXT("Original night    ·    Chain-Warden at III, VI and IX    ·    Dawn at IX")):
        TEXT("III  ")+FirstBoss+TEXT("   ·   VI  ")+SecondBoss+TEXT("   ·   IX  ")+ThirdBoss+TEXT("   ·   XII  ")+FinalBoss,
        960,394,21,Leaf,Read,Mid,760);
    Rule(580,420,760);
    int32 Row=0;
    for (const FVigilBody& B:D.Bodies) if (B.IsHero() && Row<4)
    {
        const float Y=478+Row*83;
        Badge(Seal(B.Kind),626,Y,32);
        Label(B.Name,684,Y-12,29,Lit,Name,Left,279);
        Label(Info(B.Kind).Class,684,Y+19,20,Parchment,Read,Left,269);
        const FString Flags=B.Id==D.Host?(B.Id==D.LocalId?TEXT("Host · You"):TEXT("Host")):B.Id==D.LocalId?TEXT("You"):TEXT("");
        Label(Flags,1004,Y,20,Leaf,Strong,Left,158);
        Label(B.Ready?TEXT("Ready"):TEXT("Waiting"),1322,Y,24,B.Ready?Jade:Parchment,Strong,Right,148);
        ++Row;
    }
    for (int32 I=Row;I<4;++I) Label(TEXT("Open place"),687,478+I*83,25,Alpha(Parchment,.61f),Quote);
    Button(TEXT("ready"),Me && Me->Ready?TEXT("Stand down"):TEXT("Ready"),{584,815,351,77},Me&&Me->Ready?DefaultButton:Primary,Me!=nullptr);
    if (Host) Button(TEXT("start"),TEXT("Start night"),{955,815,376,77},Primary,Ready);
    else Label(TEXT("The host starts the night."),1144,853,23,Parchment,Read,Mid,360);
    Footer(Opening?TEXT("The host opens the room. All fighters must be ready."):Code?
        TEXT("Select the five-letter code to copy it. All fighters must be ready."):
        TEXT("Select the address to copy it. All fighters must be ready."));
}


void FVigilMenus::ControllerSettings()
{
    const auto& S=Account().Settings;
    const auto* Picking=PadRole(PadChoice);
    const FName SelectedButton=Picking?S.PadKeys.FindRef(PadChoice):NAME_None;
    if (Picking)
    {
        Label(TEXT("Choose a button"),960,223,44,Paper,Name,Mid,1032);
        Caps(Picking->Purpose,960,285,1100,Mid,Leaf);
        Rule(255,330,1410);
    }
    for (int32 I=0;I<int32(UE_ARRAY_COUNT(PadRoles));++I)
    {
        const auto& Row=PadRoles[I];
        const float X=265+725.f*(I/5),Y=(Picking?391.f:339.f)+76*(I%5);
        const Box R{X,Y-31,666,62};
        const FName Id(Row.Button);
        const FName* Bound=Picking?S.PadKeys.FindKey(Id):nullptr;
        const FPadRole* OwnerRole=Bound?PadRole(*Bound):nullptr;
        const bool Current=Picking && SelectedButton==Id;
        const FString Command=FString(Picking?TEXT("padbind "):TEXT("choosepad "))+Row.Button;
        const bool Hot=Hit(Command,R);
        Fill(R,Hot?Ink(0x522129):Current?Ink(0x1B322F):Ink(0x1B1512,.86f));
        Border(R,Hot?Leaf:Alpha(Bronze,.63f),Hot?2.f:1.f);
        if (Hot) Highlight(R,Current);
        const FString Key=Picking?FString(Row.Label):PadAssignment(S,I);
        Keycap(Key,{X+17,Y-20,150,40},Current?Jade:Leaf);
        const TCHAR* Purpose=OwnerRole?OwnerRole->Purpose:Row.Purpose;
        Label(Purpose,X+194,Y,25,Hot?Lit:Paper,Read,Left,392);
        if (Current) Badge(TEXT("i_check"),R.R()-38,Y,17);
        else if (Hot) Label(TEXT("›"),R.R()-30,Y,31,Gold,Name,Mid);
    }
    if (Picking)
    {
        const auto* Focused=Focus.StartsWith(TEXT("padbind "))?S.PadKeys.FindKey(FName(*Focus.Mid(8))):nullptr;
        const auto* Other=Focused?PadRole(*Focused):nullptr;
        const FString From=FString(Picking->Purpose);
        const FString Note=Other && Other!=Picking?
            From+TEXT(" and ")+FString(Other->Purpose).ToLower()+TEXT(" will swap buttons."):
            TEXT("Your current button is marked. Pick another to swap actions.");
        Label(Note,960,791,24,Leaf,Strong,Mid,1320);
        Button(TEXT("back"),Prompt(TEXT("Cancel"),TEXT("B     Cancel")),{731,854,458,68},DefaultButton);
        return;
    }
    const auto& Kit=VigilCombat::Kit(Fighter().Hero,ActiveWeaponSet());
    Rule(254,707,1412);
    for (int32 I=0;I<3;++I)
    {
        const float X=267+469.f*I;
        Keycap(PadHint(S,Actions[9+I]),{X,747,172,44});
        Label(Kit.Skills[I].Name,X+187,769,24,Paper,Name,Left,266);
    }
    Rule(254,831,1412);
    Paragraph(TEXT("Select an action to swap its button. Skill combinations follow the new buttons. Menu controls stay the same."),
        {269,854,928,80},22,Parchment);
    Button(TEXT("padreset"),TEXT("Reset controller"),{1284,860,367,67});
}

void FVigilMenus::Settings()
{
    Fade(.66f);
    if (PadChoice.IsNone()) Header(TEXT("Settings"));
    Panel({198,137,1524,842});
    if (!PadChoice.IsNone()) { ControllerSettings(); return; }
    constexpr const TCHAR* Tabs[]={TEXT("game"),TEXT("assist"),TEXT("display"),TEXT("audio"),TEXT("controls"),TEXT("gamepad"),TEXT("credits")};
    constexpr const TCHAR* Names[]={TEXT("Gameplay"),TEXT("Assists"),TEXT("Display"),TEXT("Audio"),TEXT("Keyboard"),TEXT("Controller"),TEXT("Credits")};
    for (int32 I=0;I<int32(UE_ARRAY_COUNT(Tabs));++I)
    {
        const FString Id=Tabs[I];
        Button(TEXT("section ")+Id,Names[I],{254.f+204*I,184,188,67},
               Section==Tabs[I]?Selected:Tab,true,27);
    }
    Rule(251,280,1419);
    const auto& S=Account().Settings;
    if (Section==TEXT("profiles")) SavedProfiles();
    else if (Section==TEXT("gamepad")) ControllerSettings();
    else if (Section==TEXT("controls"))
    {
        const FVigilKit& Kit=VigilCombat::Kit(Fighter().Hero,ActiveWeaponSet());
        const TCHAR* Labels[]={TEXT("Forward"),TEXT("Left"),TEXT("Back"),TEXT("Right"),TEXT("Sprint"),
            S.bToggleCharge?TEXT("Strike"):TEXT("Strike / hold to charge"),Kit.Guard,TEXT("Dodge"),TEXT("Lock on"),Kit.Skills[0].Name,
            Kit.Skills[1].Name,Kit.Skills[2].Name,TEXT("Flask"),TEXT("Interact / revive"),TEXT("Charge heavy")};
        constexpr int32 Order[]={0,1,2,3,4,5,14,6,7,8,9,10,11,12,13};
        static_assert(UE_ARRAY_COUNT(Order)==UE_ARRAY_COUNT(Actions));
        for (int32 At=0;At<int32(UE_ARRAY_COUNT(Order));++At)
        {
            const int32 I=Order[At];
            const float X=262+728*(At/8),Y=325+64*(At%8);
            const bool Capturing=Rebind==Actions[I];
            Label(Labels[I],X,Y,23,Paper,Read,Left,278);
            Button(FString(TEXT("bind "))+Actions[I],Capturing?TEXT("Press a key…"):KeyName(S.Keys.FindRef(Actions[I])),
                {X+288,Y-26,182,52},Capturing?Primary:DefaultButton,true,23);
            Label(PadHint(S,Actions[I]),X+492,Y,21,Leaf,Strong,Left,159);
            Line(X,Y+32,X+649,Y+32,Alpha(Bronze,.26f),1);
        }
        Label(!Rebind.IsNone()?Prompt(TEXT("Press a key or mouse button. Esc cancels."),TEXT("Choose a keyboard key. B cancels.")):
            TEXT("Select a key to rebind it. Conflicts swap automatically."),268,893,22,Parchment,Read,Left,900);
        Button(TEXT("resetkeys"),TEXT("Reset keys and mouse"),{1252,859,399,67},DefaultButton,true,25);
    }
    else if (Section==TEXT("credits"))
    {
        Label(TEXT("Constantinople"),960,365,49,Paper,Name,Mid);
        Caps(TEXT("Vigil"),960,425,800,Mid,Leaf,24,8);
        Paragraph(TEXT("Human movement adapted from Ian Mason’s 100STYLE Dataset under Creative Commons Attribution 4.0. Recorded strides were retimed, retargeted and blended for the fighters."),
            {403,469,1114,106},24,Parchment,Mid);
        Label(TEXT("ianxmason.com/100style     ·     creativecommons.org/licenses/by/4.0"),960,610,21,Leaf,Strong,Mid,1110);
        Paragraph(TEXT("Human bodies are reshaped from the MakeHuman Community base mesh, released under CC0."),
            {416,664,1088,86},24,Parchment,Mid);
        Rule(702,787,516);
        Label(TEXT("Original artwork, sound and music for Vigil"),960,846,30,Lit,Quote,Mid,1200);
    }
    else
    {
        constexpr float AssistY=319.f,AssistSpacing=68.f;
        int32 Row=0;
        auto Dial=[&](const TCHAR* Key,const TCHAR* TitleText,float V,float Lo=0,float Hi=1,FString Value=FString(),bool Enabled=true)
        {
            const bool Aids=Section==TEXT("assist");
            const float Y=Aids?AssistY+AssistSpacing*Row:332.f+76*Row;
            ++Row;
            const FString Id=FString(TEXT("setting "))+Key;
            const float Height=Aids?60.f:65.f;
            const Box R{276,Y-Height*.5f,1368,Height};
            const bool Hot=Hit(Id,R,Enabled,true);
            const float A=Enabled?1.f:.5f;
            if (Hot) { Fill(R,Ink(0x422E1D,.83f)); Border(R,Alpha(Bronze,.74f)); }
            Line(285,R.B()+4,1635,R.B()+4,Alpha(Bronze,.28f),1);
            Label(TitleText,307,Aids && !Value.IsEmpty()?Y-14:Y,26,Alpha(Hot?Lit:Paper,A),Read,Left,602);
            if (Value.IsEmpty())
            {
                if (Enabled) { Controls.Last().Low=Lo; Controls.Last().High=Hi; }
                if (Id==Drag.Id) V=DragValue;
                const float K=FMath::Clamp((V-Lo)/(Hi-Lo),0.f,1.f);
                Fill({978,Y-3,408,6},Alpha(Bronze,.26f*A));
                Fill({978,Y-3,408*K,6},Alpha(Gold,A));
                Gem(978+408*K,Y,9,Alpha(Lit,A));
                Value=FString::Printf(TEXT("%d%%"),FMath::RoundToInt(V*100));
            }
            Label(TEXT("‹"),943,Y-3,40,Alpha(Leaf,A),Name,Mid);
            Label(Value,1521,Y,26,Alpha(Lit,A),Strong,Mid,132);
            Label(TEXT("›"),1603,Y-3,40,Alpha(Leaf,A),Name,Mid);
        };
        auto Toggle=[&](const TCHAR* Key,const TCHAR* TitleText,bool On)
        { Dial(Key,TitleText,On?1.f:0.f,0,1,On?TEXT("On"):TEXT("Off")); };
        if (Section==TEXT("game"))
        {
            Dial(TEXT("sensitivity"),TEXT("Mouse sensitivity"),S.Sensitivity,.1f,3.f);
            Dial(TEXT("stickSensitivity"),TEXT("Right stick sensitivity"),S.StickSensitivity,.1f,3.f);
            Dial(TEXT("deadZone"),TEXT("Stick dead zone"),S.DeadZone,.04f,.35f);
            Toggle(TEXT("invert"),TEXT("Invert vertical look"),S.bInvert);
            Dial(TEXT("freeze"),TEXT("Hit freeze in solo play"),S.Freeze);
            Dial(TEXT("flash"),TEXT("Flash intensity"),S.Flash);
            if (PlayerSaves.Num()>1)
            {
                const Box R{276,756,1368,65};
                const bool Hot=Hit(TEXT("section profiles"),R);
                if (Hot) { Fill(R,Ink(0x422E1D,.83f)); Border(R,Bronze); }
                Label(TEXT("Saved profiles"),307,R.CY(),26,Hot?Lit:Paper,Read,Left,465);
                Label(ActiveSave,1560,R.CY(),24,Leaf,Strong,Right,705);
                Label(TEXT("›"),1603,R.CY()-3,40,Leaf,Name,Mid);
            }
        }
        else if (Section==TEXT("assist"))
        {
            const auto Assist=[&](const TCHAR* Key,const TCHAR* TitleText,bool On,const FString& Help)
            {
                Toggle(Key,TitleText,On);
                Label(Help,307,AssistY+14.f+AssistSpacing*(Row-1),20,Parchment,Read,Left,608);
            };
            Assist(TEXT("toggleGuard"),TEXT("Toggle guard or aim"),S.bToggleGuard,
                TEXT("Tap again to stop guarding or aiming."));
            Assist(TEXT("toggleCharge"),TEXT("Toggle heavy charge"),S.bToggleCharge,
                TEXT("Tap ")+Bind(TEXT("heavy"))+TEXT(" to charge. Tap again to release. Guard or dodge cancels."));
            Assist(TEXT("toggleInteract"),TEXT("Toggle interaction"),S.bToggleInteract,
                TEXT("Tap to help one ally or relight one lamp. Tap again to stop."));
            Assist(TEXT("autoRelock"),TEXT("Find the next target"),S.bAutoRelock,
                TEXT("Lock on to a visible foe when the current target dies."));
            Assist(TEXT("gentleTiming"),TEXT("Gentle timing in solo play"),S.bGentleTiming,
                TEXT("Get 50% more time for perfect guards and last-second dodges."));
            Assist(TEXT("captions"),TEXT("Sound captions"),S.bCaptions,
                TEXT("Show key sounds and their direction, even when muted."));
            Dial(TEXT("shake"),S.bReducedMotion?TEXT("Camera shake · reduced motion"):TEXT("Camera shake"),S.Shake,0,1,FString(),!S.bReducedMotion);
            Dial(TEXT("rumble"),TEXT("Controller vibration"),S.Rumble);
        }
        else if (Section==TEXT("display"))
        {
            Dial(TEXT("quality"),TEXT("Graphics"),0,0,1,Human(S.Quality));
            Dial(TEXT("uiScale"),TEXT("Interface scale"),S.UIScale,.8f,1.2f);
            Toggle(TEXT("reducedMotion"),TEXT("Reduce motion"),S.bReducedMotion);
            Dial(TEXT("motionBlur"),S.bReducedMotion?TEXT("Motion blur · reduced motion"):TEXT("Motion blur"),S.MotionBlur,0,1,FString(),!S.bReducedMotion);
            Toggle(TEXT("colourBlind"),TEXT("Colour-safe cues"),S.bColourBlind);
            Toggle(TEXT("damageNumbers"),TEXT("Damage numbers"),S.bDamageNumbers);
            Toggle(TEXT("enemyBars"),TEXT("Enemy bars"),S.bEnemyBars);
        }
        else
        {
            Dial(TEXT("master"),TEXT("Master volume"),S.Master);
            Dial(TEXT("music"),TEXT("Music"),S.Music);
            Dial(TEXT("effects"),TEXT("Effects and interface"),S.Effects);
            Dial(TEXT("ambience"),TEXT("Nave ambience"),S.Ambience);
        }
        Rule(254,836,1412);
        const FString Help=Prompt(TEXT("Drag the marker or use Left and Right. Changes save automatically."),
                TEXT("Up and Down select a row. Left and Right adjust. Changes save automatically."));
        Label(Help,270,896,22,Parchment,Read,Left,957);
        Button(TEXT("resetsettings"),TEXT("Restore defaults"),{1284,861,367,68});
    }
}

void FVigilMenus::SavedProfiles()
{
    const int32 Pages=FMath::Max(1,FMath::DivideAndRoundUp(PlayerSaves.Num(),SavesPageSize));
    Index=FMath::Clamp(Index,0,Pages-1);
    const int32 First=Index*SavesPageSize;
    const int32 Count=FMath::Min(PlayerSaves.Num()-First,SavesPageSize);
    Caps(TEXT("Saved profiles"),296,326,735);
    Label(TEXT("Each profile has its own fighters, gear and settings."),1612,326,22,Parchment,Read,Right,773);
    for (int32 Row=0;Row<Count;++Row)
    {
        const int32 At=First+Row;
        const FString& Slot=PlayerSaves[At];
        const bool Active=Slot==ActiveSave;
        const Box R{277,367.f+Row*76,1366,65};
        const bool Hot=Hit(Indexed(TEXT("useprofile"),At),R,!Active);
        if (Hot || Active) Fill(R,Ink(Active?0x4B1B29:0x422E1D,.88f));
        if (Hot) Highlight(R);
        if (Active && !bRecovering) Badge(Seal(Fighter().Hero),318,R.CY(),24);
        Label(Slot,363,R.CY(),28,Active?Lit:Paper,Name,Left,870);
        Label(Active?TEXT("Current profile"):TEXT("Switch"),1594,R.CY(),23,Active?Jade:Leaf,Strong,Right,280);
        Line(R.X,R.B()+5,R.R(),R.B()+5,Alpha(Bronze,.3f),1);
    }
    Rule(254,836,1412);
    Button(TEXT("finish"),TEXT("Done"),{1284,861,367,68},Primary);
    if (Pages>1)
    {
        Button(TEXT("prev"),TEXT("‹"),{276,864,95,62},DefaultButton,Index>0,35);
        Label(Number(Index+1)+TEXT(" / ")+Number(Pages),475,894,25,Leaf,Strong,Mid);
        Button(TEXT("next"),TEXT("›"),{579,864,95,62},DefaultButton,Index+1<Pages,35);
    }
}

void FVigilMenus::Pause()
{
    const auto& D=Frame();
    Fade(.61f);
    Panel({585,198,750,693});
    Caps(FString(D.Original?TEXT("Original   ·   Watch "):TEXT("Watch "))+Roman(D.Watch)+TEXT("    ·    ")+Human(D.State),960,279,620,Mid);
    Label(D.Online?TEXT("In company"):TEXT("Paused"),960,359,65,Paper,Name,Mid,610);
    if (D.Online) Label(TEXT("The fight continues while this menu is open."),960,419,22,Leaf,Read,Mid,638);
    Rule(681,451,558);
    Button(TEXT("resume"),TEXT("Resume"),{687,489,546,77},Primary);
    Button(TEXT("visit settings"),TEXT("Settings and controls"),{687,587,546,70});
    const int32 Lost=D.Local()?D.Local()->Tesserae:0;
    Label(FString::Printf(TEXT("Leaving now forfeits %d tesserae."),Lost),960,728,22,Parchment,Read,Mid,620);
    Button(TEXT("leave"),TEXT("Leave night"),{687,760,546,67},Destructive);
    // Preserve the three original actions and their order. A player can
    // read the active chords and party terms without opening another menu.
    const FVigilBody* Local=D.Local();
    if (Local && !Local->Boons.IsEmpty())
    {
        int32 Groups=0;
        for (const auto& C:Chords) if (InChord(*Local,C.Group)>0) ++Groups;
        const float H=124.f+164.f*Groups;
        const Box R{62,544-H*.5f,496,H};
        Panel(R,TEXT("f_boon"),Ink(0x0F1A1B));
        Caps(TEXT("Your blessings"),R.X+39,R.Y+56,261);
        Caps(Number(Local->Boons.Num())+TEXT(" taken"),R.R()-40,R.Y+56,126,Right,Gold);
        int32 Row=0;
        for (const auto& C:Chords)
        {
            FString Titles;
            const int32 N=InChord(*Local,C.Group,&Titles);
            if (!N) continue;
            const float Y=R.Y+88+164*Row++;
            Rule(R.X+38,Y,R.W-76,.72f);
            Badge(C.Icon,R.X+57,Y+33,21);
            Label(C.Title,R.X+94,Y+33,27,N>=ChordSize?Lit:Paper,Name,Left,239);
            for (int32 I=0;I<ChordSize;++I)
                Gem(R.R()-103+I*24,Y+33,7,I<N?Gold:Bronze);
            Paragraph(Titles,{R.X+38,Y+57,R.W-76,49},20,Paper,Left);
            const FString Effect=N>=ChordSize?ChordDetail(C,*Local,D.State,D.Original):FString(ChordEffect(C,D.State,D.Original));
            Paragraph(Effect,{R.X+38,Y+107,R.W-76,48},18,N>=ChordSize?Leaf:Parchment,Left);
        }
    }
    if (!D.Oaths.IsEmpty())
    {
        TArray<FName,TInlineAllocator<17>> Seen;
        for (FName Id:D.Oaths) if (FindOffer(Id)) Seen.AddUnique(Id);
        const float H=130.f+40.f*Seen.Num();
        const Box R{1362,544-H*.5f,496,H};
        Panel(R,TEXT("f_oath"),Ink(0x211313));
        Caps(TEXT("Party oaths"),R.X+39,R.Y+56,270);
        Label(Mult(D.RewardNow),R.R()-40,R.Y+56,24,Leaf,Strong,Right,129);
        Rule(R.X+38,R.Y+90,R.W-76,.72f);
        for (int32 I=0;I<Seen.Num();++I)
        {
            const FName Id=Seen[I];
            const FOffer& O=*FindOffer(Id);
            int32 N=0;
            for (FName Taken:D.Oaths) if (Taken==Id) ++N;
            const float Y=R.Y+118+40*I;
            Badge(TEXT("i_")+Id.ToString(),R.X+55,Y,16);
            const FString OathTitle=N>1?FString::Printf(TEXT("%s   ×%d"),O.Title,N):FString(O.Title);
            Label(OathTitle,R.X+86,Y,23,Paper,Name,Left,262);
            Label(FString::Printf(TEXT("+%d%%"),N*O.Bonus),R.R()-40,Y,21,Gold,Strong,Right,96);
        }
    }
}

void FVigilMenus::Confirmation()
{
    Fade(.68f);
    Panel({530,184,860,710});
    if (Dialog.Image==TEXT("i_ring")) Fit(TEXT("choice"),{562,213,796,195},Color::White,.015f,.5f);
    else Badge(Dialog.Image,960,325,101);
    Label(Dialog.Title,960,489,52,Paper,Name,Mid,760);
    Paragraph(Dialog.Message,{614,541,692,167},26,Parchment,Mid);
    Rule(601,737,718);
    Button(TEXT("no"),TEXT("Go back"),{596,768,262,76},Dialog.bDanger?Primary:DefaultButton);
    Button(TEXT("yes"),Dialog.Yes,{875,768,451,76},Dialog.bDanger?Destructive:Primary);
    if ((Page==TEXT("boon") || Page==TEXT("choice")) && Frame().Until>0 && Frame().Local())
    {
        const int32 Seconds=FMath::DivideAndRoundUp(FMath::Max(0,Frame().Until-Frame().Tick),Vigil::Rate);
        Fill({531,907,858,64},Ink(0x120B0A,.94f));
        Label(Number(Seconds)+TEXT(" s"),575,939,26,Seconds<=5?Rose:Leaf,Strong,Left,117);
        Label(Deadline(*Frame().Local()),1338,939,23,Paper,Strong,Right,644);
    }
}

void FVigilMenus::TextEntry()
{
    Fade(.7f);
    Panel({460,160,1000,760});
    const bool Service=bEditingConnection && PC.HasRoomService();
    Caps(Service?TEXT("Room code or host address"):bEditingConnection?TEXT("Host address"):TEXT("Fighter name"),960,220,810,Mid);
    const bool Caret=Profile.Settings.bReducedMotion || FMath::Fmod(Now,1.)<.57;
    Fill({526,267,868,86},Ink(0x0C0908));
    Border({526,267,868,86},Gold);
    if (bReplace && !Text.IsEmpty())
    {
        const float W=FMath::Min(800.f,Width(Text,39,Name)+12);
        Fill({960-W/2,279,W,62},Ink(0x74522A,.67f));
    }
    Label(Text,960,309,39,Paper,Name,Mid,804);
    if (Caret) Fill({963+FMath::Min(402.f,Width(Text,39,Name)*.5f),289,2,40},Paper);
    Label(Service?TEXT("Type the host’s five-letter room code or enter an address with an optional port."):
        bEditingConnection?TEXT("Enter the address shown in the host’s room. Include the port if shown."):TEXT("Up to 24 characters. Type a name or use the letters below."),
        960,391,22,Parchment,Read,Mid,840);
    const FString Characters=Service?TEXT("abcdefghijklmnopqrstuvwxyz.:-1234567890"):
        bEditingConnection?TEXT("1234567890.:-abcdefghijklmnopqrstuvwxyz"):TEXT("abcdefghijklmnopqrstuvwxyz'-0123456789");
    for (int32 I=0;I<Characters.Len();++I)
    {
        const FString Letter=Characters.Mid(I,1);
        Button(TEXT("type ")+Letter,bUpper?Letter.ToUpper():Letter,{528.f+(I%10)*87,437.f+(I/10)*68,76,59},DefaultButton,true,27);
    }
    if (!bEditingConnection)
    {
        Button(TEXT("case"),bUpper?TEXT("abc"):TEXT("ABC"),{527,725,156,60});
        Button(TEXT("space"),TEXT("Space"),{695,725,353,60});
    }
    Button(TEXT("erase"),Prompt(TEXT("Backspace"),TEXT("X   Delete")),{1061,725,330,60});
    Button(TEXT("cancel"),TEXT("Cancel"),{527,814,339,66});
    Button(TEXT("done"),Prompt(TEXT("Accept"),TEXT("Y   Accept")),{880,814,511,66},Primary);
}

void FVigilMenus::Customise()
{
    Image(TEXT("g_side"),{Screen.X,Screen.Y,875-Screen.X,Screen.H},Ink(0x160B0B,.73f));
    Header(TEXT("The bronze mirror"));
    Panel({57,127,601,872});
    Badge(Portrait(Fighter().Hero),158,231,61);
    Caps(Info(Fighter().Hero).Class,247,205,370);
    Label(Fighter().Name,245,258,44,Paper,Name,Left,372);
    Rule(104,319,500);
    Button(TEXT("rename"),TEXT("Change name"),{101,346,510,62});
    const TCHAR* Features[]={TEXT("face"),TEXT("build"),TEXT("skin"),TEXT("hair"),TEXT("voice"),TEXT("dye")};
    for (int32 I=0;I<int32(UE_ARRAY_COUNT(Features));++I)
    {
        const FName Field=Features[I];
        const FString Id=FString(TEXT("look "))+Features[I];
        const Box R{101,428.f+I*71,510,62};
        const bool Hot=Hit(Id,R,true,true);
        if (Hot) { Fill(R,Ink(0x4A2C17)); Border(R,Bronze); }
        Label(Human(Field),R.X+13,R.CY(),25,Paper,Read,Left,138);
        Label(TEXT("‹"),R.X+177,R.CY()-1,37,Leaf,Name,Mid);
        Label(TEXT("›"),R.R()-27,R.CY()-1,37,Leaf,Name,Mid);
        const FString Value=Fighter().Look.FindRef(Field);
        if (Field==TEXT("dye")) Gem(R.X+218,R.CY(),14,Dye(Value));
        Label(Value,R.R()-149,R.CY(),25,Lit,Strong,Mid,208);
    }
    Rule(104,872,500);
    Button(TEXT("resetlook"),TEXT("Reset look"),{101,905,241,62},DefaultButton,true,26);
    Button(TEXT("finish"),TEXT("Done"),{360,905,251,62},Primary,true,27);
}

void FVigilMenus::Stats(Box R)
{
    const auto Stats4=Profile.Attributes(Fighter());
    const TCHAR* Names[]={TEXT("might"),TEXT("vigour"),TEXT("fervour"),TEXT("grace")};
    const float Step=R.W/4;
    for (int32 I=0;I<4;++I)
    {
        const float X=R.X+I*Step;
        Badge(FString(TEXT("i_"))+Names[I],X+20,R.CY(),17);
        Label(Human(Names[I]),X+46,R.CY(),21,Parchment,Read,Left,Step-101);
        Label(Number(Stats4.FindRef(Names[I])),X+Step-17,R.CY(),27,Lit,Figure,Right,50);
    }
}

void FVigilMenus::Mirror()
{
    Image(TEXT("g_side"),{Screen.X,Screen.Y,850-Screen.X,Screen.H},Ink(0x100A09,.83f));
    Header(TEXT("The bronze mirror"));
    Panel({54,126,630,898});
    Label(Fighter().Name,107,190,45,Lit,Name,Left,535);
    const TCHAR* Tabs[]={TEXT("roster"),TEXT("dress"),TEXT("builds")};
    const TCHAR* Titles[]={TEXT("Fighters"),TEXT("Dress"),TEXT("Builds")};
    for (int32 I=0;I<3;++I) Button(FString(TEXT("section "))+Tabs[I],Titles[I],{98.f+181*I,245,172,60},Section==Tabs[I]?Selected:Tab,true,25);
    Rule(99,322,529);
    if (Section==TEXT("dress")) Dress();
    else if (Section==TEXT("builds"))
    {
        for (int32 I=0;I<Fighter().Builds.Num() && I<3;++I)
        {
            const FVigilLoadout& B=Fighter().Builds[I];
            const float Y=366+169*I;
            Label(TEXT("Build ")+Number(I+1),107,Y,33,Paper,Name);
            Label(B.bSaved?FString::Printf(TEXT("%d tiles  ·  %d pieces"),B.Spent(),B.Equipped.Num()):FString(TEXT("Empty")),
                625,Y,22,Parchment,Read,Right,301);
            Button(Indexed(TEXT("save"),I),B.bSaved?TEXT("Overwrite"):TEXT("Save"),{103,Y+42,250,60},DefaultButton,true,24);
            Button(Indexed(TEXT("load"),I),TEXT("Wear"),{370,Y+42,250,60},Primary,Profile.CanLoad(I),24);
            Line(109,Y+132,623,Y+132,Alpha(Bronze,.4f));
        }
    }
    else
    {
        const int32 Pages=FMath::Max(1,FMath::DivideAndRoundUp(Profile.Roster.Num(),RosterPageSize));
        Index=FMath::Clamp(Index,0,Pages-1);
        const int32 First=Index*RosterPageSize;
        const int32 Count=FMath::Min(RosterPageSize,Profile.Roster.Num()-First);
        for (int32 Row=0;Row<Count;++Row)
        {
            const int32 I=First+Row;
            const FVigilFighter& SavedHero=Profile.Roster[I];
            const Box R{95,342.f+Row*74,538,67};
            const bool Hot=Hit(Indexed(TEXT("active"),I),R);
            if (Profile.Active==I) Fill(R,Ink(0x581B2D));
            if (Hot) Highlight(R,true);
            Badge(Portrait(SavedHero.Hero),R.X+35,R.CY(),26);
            Label(SavedHero.Name,R.X+81,R.CY(),25,Paper,Name,Left,230);
            Label(FString::Printf(TEXT("%s · Lv %d"),Info(SavedHero.Hero).Class,SavedHero.Level),R.R()-17,R.CY(),18,Leaf,Strong,Right,202);
        }
        if (Pages>1)
        {
            Button(TEXT("prev"),TEXT("‹"),{106,802,96,56},DefaultButton,Index>0,36);
            Label(Number(Index+1)+TEXT(" / ")+Number(Pages),365,830,25,Leaf,Strong,Mid);
            Button(TEXT("next"),TEXT("›"),{520,802,96,56},DefaultButton,Index+1<Pages,36);
        }
    }
    Rule(98,892,529);
    Button(TEXT("visit customise"),TEXT("Edit"),{98,919,144,61},DefaultButton,true,25);
    Button(TEXT("new"),FString::Printf(TEXT("New  %d / %d"),Profile.Roster.Num(),FVigilProfile::MaxRoster),
        {254,919,187,61},DefaultButton,Profile.Roster.Num()<FVigilProfile::MaxRoster,25);
    Button(TEXT("finish"),TEXT("Done"),{453,919,174,61},Primary,true,25);
}


void FVigilMenus::ItemSocket(const FVigilItem& Data,Box R)
{
    const Color Enamel[]={Ink(0x473B32),Ink(0x183644),Ink(0x593813),Ink(0x451D38)};
    const int32 Grade=FMath::Clamp(Data.Tier-1,0,3);
    const FString Sprite=ItemArt(Data);
    Fill(R,Ink(0x100D0C,.98f));
    if (Sprite.StartsWith(TEXT("prop_")))
    {
        Image(TEXT("g_halo"),R,Enamel[Grade]);
        for (int32 I=0;I<Grade;++I) Gem(R.X+R.W*(.17f+I*.11f),R.Y+R.H*.17f,R.W*.035f,Lit);
        Image(Sprite,R.Pad(-R.W*.075f));
    }
    else Image(Sprite,R.Pad(-R.W*.046f));
    Image(TEXT("f_")+Data.Grade.ToLower(),R);
}

void FVigilMenus::Dress()
{
    const auto& Bag=Fighter().Bag;
    const int32 Pages=FMath::Max(1,(Bag.Num()+3)/4);
    Index=FMath::Clamp(Index,0,Pages-1);
    const int32 Count=FMath::Min(Bag.Num()-Index*4,4);
    Category=FMath::Clamp(Category,0,FMath::Max(0,Count-1));
    for (int32 I=0;I<Count;++I)
    {
        const auto& Gear=Bag[Index*4+I];
        const FVigilItem* ItemDef=Profile.Definition(Gear.Id);
        if (!ItemDef) continue;
        const bool Worn=Fighter().Equipped.FindRef(ItemDef->Slot)==Gear.UID;
        const bool Can=Profile.CanWear(*ItemDef);
        const Box R{96,349.f+I*108,535,96};
        const bool Active=Hit(Indexed(Worn?TEXT("remove"):TEXT("equip"),Gear.UID),R,Can);
        if (Active) { Category=I; Fill(R,Ink(0x58202D)); Highlight(R,true); }
        else Line(R.X,R.B(),R.R(),R.B(),Alpha(Bronze,.38f),1);
        ItemSocket(*ItemDef,{R.X+7,R.Y+9,78,78});
        Label(GradeName(*ItemDef,Gear.Rank),R.X+103,R.Y+31,27,Can?Paper:Parchment,Name,Left,412);
        Label(ItemDef->Grade+TEXT("    ·    ")+Human(ItemDef->Slot),R.X+104,R.Y+66,19,Parchment,Read,Left,273);
        Label(!Can?Info(ItemDef->Hero).Class:Worn?TEXT("Worn"):TEXT("Equip"),R.R()-10,R.Y+66,20,Worn?Jade:Leaf,Strong,Right,129);
    }
    Button(TEXT("prev"),TEXT("‹"),{106,802,96,56},DefaultButton,Index>0,36);
    Label(FString::Printf(TEXT("%d / %d"),Index+1,Pages),363,830,24,Leaf,Strong,Mid,147);
    Button(TEXT("next"),TEXT("›"),{521,802,96,56},DefaultButton,Index+1<Pages,36);
    if (!Count) { Label(TEXT("Your pack is empty."),360,502,31,Parchment,Name,Mid,520); return; }
    const auto& Gear=Bag[Index*4+Category];
    const auto* Data=Profile.Definition(Gear.Id);
    if (!Data) return;
    const auto* Current=Fighter().FindGear(Fighter().Equipped.FindRef(Data->Slot));
    const bool Worn=Current && Current->UID==Gear.UID;
    const bool Can=Profile.CanWear(*Data);
    const auto Total=Profile.Attributes(Fighter());
    const auto Before=Current?Profile.ItemStats(*Current):TMap<FName,int32>();
    const auto After=Worn?TMap<FName,int32>():Profile.ItemStats(Gear);
    Panel({1199,196,656,681});
    ItemSocket(*Data,{1246,240,132,132});
    Caps(Data->Grade+TEXT("    ·    ")+Human(Data->Slot),1410,264,397);
    Label(GradeName(*Data,Gear.Rank),1409,310,34,Lit,Name,Left,392);
    Label(!Can?TEXT("For the ")+FString(Info(Data->Hero).Class):Worn?FString(TEXT("Currently worn")):
        Current?TEXT("Replaces ")+ShortName(Profile,Current->Id):FString(TEXT("Open slot")),1410,353,21,Parchment,Read,Left,391);
    Rule(1249,401,557);
    Caps(TEXT("Attributes"),1253,444,194);
    Caps(TEXT("Now"),1592,444,100,Right);
    Caps(Worn?TEXT("Removed"):TEXT("Equipped"),1793,444,184,Right);
    const TCHAR* Names[]={TEXT("might"),TEXT("vigour"),TEXT("fervour"),TEXT("grace")};
    for (int32 I=0;I<4;++I)
    {
        const FName Key=Names[I];
        const int32 Value=Total.FindRef(Key),Delta=After.FindRef(Key)-Before.FindRef(Key);
        const float Y=498+52*I;
        Badge(TEXT("i_")+Key.ToString(),1270,Y,18);
        Label(Human(Key),1309,Y,25,Paper);
        Label(Number(Value),1591,Y,26,Paper,Figure,Right);
        Label(Can?Number(Value+Delta):FString(TEXT("—")),1791,Y,26,!Can?Bronze:Delta>0?Jade:Delta<0?Rose:Paper,Figure,Right);
    }
    Rule(1249,700,557);
    if (!Data->TraitText.IsEmpty()) Label(Data->TraitText,1528,746,24,Lit,Quote,Mid,542);
    const FString Hint=!Can?FString(TEXT("This weapon belongs to another class.")):
        Prompt(TEXT("Select a piece to "),TEXT("Press A on a piece to "))+(Worn?TEXT("remove it."):TEXT("equip it."));
    Label(Hint,1528,Data->TraitText.IsEmpty()?785:811,23,Parchment,Read,Mid,542);
}

void FVigilMenus::Item(const FVigilItem& Data,const FVigilGear* Gear,Box R)
{
    const int32 Rank=Gear?Gear->Rank:0;
    const int32 WornUID=Fighter().Equipped.FindRef(Data.Slot);
    const FVigilGear* Worn=Fighter().FindGear(WornUID);
    const bool Wearing=Gear && Gear->UID==WornUID;
    const bool CanWear=Account().CanWear(Data);
    const Color Tints[]={Parchment,Lapis,Gold,Ink(0xE7ABD0)};
    const Color Quality=Tints[FMath::Clamp(Data.Tier-1,0,3)];
    const float S=FMath::Min(94.f,R.H-16);
    ItemSocket(Data,{R.X+5,R.CY()-S/2,S,S});
    const float LX=R.X+S+32, W=R.R()-LX;
    FString Note=Data.Grade+TEXT("  ·  ")+Human(Data.Slot);
    if (Wearing) Note+=TEXT("  ·  Worn");
    if (Gear && Gear->bBound) Note+=TEXT("  ·  Bound");
    if (!CanWear) Note+=TEXT("  ·  ")+FString(Info(Data.Hero).Class);
    const auto Values=Gear?Account().ItemStats(*Gear):Data.Stats;
    const bool Compare=CanWear && !Wearing && Worn;
    const auto Others=Compare ? Account().ItemStats(*Worn) : TMap<FName,int32>();
    struct FStat { FString Text; float Span; Color Tint; };
    TArray<FStat,TInlineAllocator<4>> Parts;
    float LineWidth=0;
    for (const TCHAR* Stat : {TEXT("might"),TEXT("vigour"),TEXT("fervour"),TEXT("grace")})
    {
        const int32 V=Values.FindRef(Stat), Delta=V-Others.FindRef(Stat);
        if (V==0 && (!Compare || Delta==0)) continue;
        FString Value=Human(Stat)+TEXT(" ")+Number(V);
        Color Tint=Parchment;
        if (Compare && Delta!=0)
        {
            Value+=FString::Printf(TEXT(" (%+d)"),Delta);
            Tint=Account().Settings.bColourBlind?(Delta>0?Lapis:Gold):(Delta>0?Jade:Rose);
        }
        const float Span=Width(Value,20,Read)+2;
        if (Parts.Num()) LineWidth+=23;
        LineWidth+=Span;
        Parts.Add({MoveTemp(Value),Span,Tint});
    }
    const bool WrapTrait=!Data.TraitText.IsEmpty() && LineWidth+28+Width(Data.TraitText,20,Quote)>W;
    const float Centre=R.CY()-(WrapTrait?11.f:0.f);
    Caps(Note,LX,Centre-36,W,Left,Quality,16,1.2f);
    const FString ItemTitle=GradeName(Data,Rank);
    if (const auto* Old=Compare?Account().Definition(Worn->Id):nullptr)
    {
        const float MainW=FMath::Min(W*.55f,Width(ItemTitle,28,Name)+2);
        Label(ItemTitle,LX,Centre-5,28,Paper,Name,Left,MainW);
        const FString OtherTitle=GradeName(*Old,Worn->Rank);
        const FString Against=ItemTitle==OtherTitle?FString(TEXT("Matches worn gear")):TEXT("vs ")+OtherTitle;
        Label(Against,LX+MainW+21,Centre-4,20,Parchment,Quote,Left,W-MainW-25);
    }
    else Label(ItemTitle,LX,Centre-5,28,Paper,Name,Left,W);
    float X=LX;
    const float FitLine=FMath::Min(1.f,W/FMath::Max(LineWidth,1.f));
    for (const auto& Part:Parts)
    {
        Label(Part.Text,X,Centre+(WrapTrait?25.f:29.f),20,Part.Tint,Read,Left,Part.Span*FitLine);
        X+=(Part.Span+23)*FitLine;
    }
    if (!Data.TraitText.IsEmpty())
    {
        const float TraitX=WrapTrait?LX:X;
        Label(Data.TraitText,TraitX,Centre+(WrapTrait?55.f:29.f),20,Leaf,Quote,Left,R.R()-TraitX);
    }
    Line(R.X,R.B(),R.R(),R.B(),Alpha(Bronze,.28f),1);
}

void FVigilMenus::Inventory(const TArray<FVigilGear>& Source,bool FromStash)
{
    const bool IsChest=Page==TEXT("stash");
    const int32 PageCount=FMath::Max(1,FMath::DivideAndRoundUp(Source.Num(),GearPageSize));
    int32& CurrentPage=FromStash?Category:Index;
    CurrentPage=FMath::Clamp(CurrentPage,0,PageCount-1);
    const int32 Offset=CurrentPage*GearPageSize;
    const Box Pane=StoragePane(FromStash);
    if (IsChest)
    {
        const bool Active=Section==(FromStash?TEXT("chest"):TEXT("pack"));
        const bool Destination=!Drag.Id.IsEmpty() && Drag.Id.StartsWith(FromStash?TEXT("store "):TEXT("take "));
        const bool Over=Destination && Pane.Contains(MX,MY);
        Panel(Pane,TEXT("f_panel"),Over?Ink(0x1D2F28):VigilUI::Night);
        if (Destination) Highlight(Pane,Over);
        const FString HeaderText=FString(FromStash?TEXT("Chest    "):TEXT("Pack    "))+Number(Source.Num());
        Button(FromStash?TEXT("section chest"):TEXT("section pack"),HeaderText,
            {Pane.X+31,174,251,58},Active?Selected:Tab,true,28);
        if (PageCount>1)
        {
            const TCHAR* Flip=FromStash?TEXT("pagechest"):TEXT("pagepack");
            Button(Indexed(Flip,-1),TEXT("‹"),{Pane.R()-303,176,70,54},DefaultButton,CurrentPage>0,35);
            Label(Number(CurrentPage+1)+TEXT(" / ")+Number(PageCount),Pane.R()-169,203,21,Leaf,Strong,Mid,107);
            Button(Indexed(Flip,1),TEXT("›"),{Pane.R()-106,176,70,54},DefaultButton,CurrentPage+1<PageCount,35);
        }
        else Caps(FromStash?TEXT("Shared by all fighters"):Fighter().Name,Pane.R()-38,203,499,Right,Leaf,17);
        Rule(Pane.X+36,248,Pane.W-72);
        const FString Hint=Destination?(Over?TEXT("Release to move this piece."):TEXT("Move the piece here.")):
            FromStash?TEXT("Any fighter can take a piece from the chest."):TEXT("Remove worn pieces first. Bound gear stays with you.");
        Label(Hint,Pane.CX(),821,21,Destination?Jade:Parchment,Read,Mid,Pane.W-72);
    }
    for (int32 I=0;I<GearPageSize && I+Offset<Source.Num();++I)
    {
        const FVigilGear& Gear=Source[I+Offset];
        const FVigilItem* Entry=Profile.Definition(Gear.Id);
        if (!Entry) continue;
        const bool Worn=Fighter().Equipped.FindRef(Entry->Slot)==Gear.UID;
        const bool Bound=Gear.bBound;
        const float Y=281+I*127;
        const int32 UID=Gear.UID;
        if (IsChest)
        {
            const Box R=StorageRow(FromStash,I);
            const Box Target{R.R()+15,R.CY()-29,152,58};
            Item(*Entry,&Gear,R);
            if (FromStash) Button(Indexed(TEXT("take"),UID),TEXT("Take"),Target,Primary);
            else if (Worn) Button(Indexed(TEXT("remove"),UID),TEXT("Remove"),Target,DefaultButton);
            else Button(Indexed(TEXT("store"),UID),Bound?TEXT("Bound"):TEXT("Store"),Target,Primary,!Bound);
        }
        else
        {
            Item(*Entry,&Gear,{306,Y,768,121});
            const Box Equip{1091,Y+32,145,59};
            Button(Indexed(Worn?TEXT("remove"):TEXT("equip"),UID),Worn?TEXT("Remove"):TEXT("Equip"),Equip,
                Worn?DefaultButton:Primary,Profile.CanWear(*Entry),25);
            const int32 Cost=Profile.ImproveCost(Gear);
            const FString Price=Gear.Rank>=3?TEXT("Finished"):TEXT("Improve  ")+Number(Cost);
            Button(Indexed(TEXT("improve"),UID),Price,{1246,Y+32,196,59},DefaultButton,Gear.Rank<3 && Cost<=Profile.Tesserae,23);
            Button(Indexed(TEXT("sell"),UID),TEXT("Sell  ")+Number(Profile.SellPrice(Gear)),{1452,Y+32,154,59},Destructive,!Worn && !Bound,23);
        }
    }
    if (!Source.Num())
    {
        const float X=IsChest?Pane.CX():960;
        Badge(TEXT("i_stash"),X,442,50);
        Label(FromStash?TEXT("The chest is empty."):TEXT("Your pack is empty."),X,558,37,Parchment,Name,Mid,716);
    }
    if (IsChest) return;
    Stats({314,850,819,67});
    Button(TEXT("prev"),TEXT("‹"),{1221,856,91,61},DefaultButton,Index>0,38);
    Label(FString::Printf(TEXT("%d / %d"),Index+1,PageCount),1410,885,24,Leaf,Strong,Mid,160);
    Button(TEXT("next"),TEXT("›"),{1503,856,95,61},DefaultButton,Index+1<PageCount,38);
}

void FVigilMenus::Refit()
{
    FighterStage(TEXT("Weapon refit"));
    Panel({754,129,1101,824});
    const auto& Owner=Fighter();
    const FName HeroId=Owner.Hero;
    const auto* Worn=Owner.FindGear(Owner.Equipped.FindRef(TEXT("weapon")));
    const auto* Current=PrimaryWeapon(Account(),Owner);
    const auto Cycle=WeaponCycle(Account(),Owner);
    const auto* Other=Cycle.Next;
    if (!Worn || !Current || !Other || Current->Id==Other->Id)
    {
        Label(TEXT("Equip a weapon to refit it."),1304,515,38,Paper,Name,Mid,904);
        Button(TEXT("finish"),TEXT("Return to the armoury"),{1078,641,453,68},Primary);
        return;
    }
    // Preview the paired set without mutating inventory, bindings or either
    // saved build. The actual refit runs through the normal profile command.
    FVigilBody Example;
    Example.Kind=HeroId;
    const auto* Live=Frame().Local();
    Example.Build=Live && Live->Kind==HeroId?Live->Build:Account().ComputeStats(Owner);
    const FString Attack=Bind(TEXT("attack")),Guard=Bind(TEXT("guard"));
    const FString Keys[]={Attack,ChargeKey(),Guard,Guard+TEXT(" + ")+Attack};
    for (int32 I=0;I<4;++I) Keycap(Keys[I],{799.f,354.f+I*51,134.f,35.f});
    Line(1371,337,1371,554,Alpha(Bronze,.48f),1);
    Rule(801,321,1006);
    Rule(801,574,1006);
    for (int32 I=0;I<2;++I)
    {
        const FVigilItem& Entry=I?*Other:*Current;
        Example.Build.WeaponSet=Entry.WeaponSet;
        const auto& Kit=VigilCombat::Kit(HeroId,Entry.WeaponSet);
        const auto Moves=Handling(HeroId,Entry.WeaponSet);
        const float X=802.f+I*520,TextX=X+145;
        const Color Accent=I?Lit:Paper;
        Image(TEXT("g_halo"),{X-5,149,151,151},Ink(I?0xAF6C28:0x6B5343,.76f));
        Badge(WeaponArt(HeroId,Entry.WeaponSet,Entry.Tier),X+68,225,69);
        const FString Target=Cycle.Count>2?FString::Printf(TEXT("Next   ·   %d of %d"),Cycle.NextIndex+1,Cycle.Count):
            FString(TEXT("After refit"));
        Caps(I?Target:FString(TEXT("Equipped")),TextX,182,322,Left,I?Gold:Jade,17,2);
        Label(GradeName(Entry,Worn->Rank),TextX,227,34,Accent,Name,Left,344);
        Label(Entry.Grade+TEXT("   ·   ")+Kit.Weapon,TextX,272,21,Parchment,Strong,Left,343);
        const TCHAR* Rows[]={Moves.Tap,Moves.Charged,Kit.Guard,Moves.Check};
        for (int32 K=0;K<4;++K)
            Label(Rows[K],959.f+I*441,372.f+K*51,23,Accent,Read,Left,I?407:389);
        const auto& Q=Kit.Skills[0];
        Badge(SkillIcon(Q.Id),X+34,645,33);
        Keycap(Bind(TEXT("q")),{X-2,689,74,32});
        Label(Q.Name,X+93,627,31,Accent,Name,Left,394);
        Label(FString::Printf(TEXT("%d fervour    ·    %.1f s"),VigilCombat::Cost(Example,0),Q.CooldownMs*.001f),
              X+93,668,20,Leaf,Strong,Left,386);
        Paragraph(Q.Description,{X+93,692,393,89},21,Parchment);
    }
    Rule(801,803,1006);
    Paragraph(Cycle.Count>2?TEXT("Cycle through all weapon sets for free. Your grade and rank stay the same."):
        TEXT("Keep the same grade and rank. Switch back here for free at any time."),
        {803,836,509,77},23,Parchment);
    Button(TEXT("refit"),TEXT("Refit for free"),{1341,837,465,72},Primary,true,32);
    Footer(Prompt(TEXT("Drag or use Z / C to turn the fighter.      X resets the view."),
                  TEXT("Use the right stick to turn the fighter.      R3 resets the view.")));
}

void FVigilMenus::Armoury()
{
    Fit(TEXT("narthex"),Screen); Fade(.72f);
    Header(TEXT("The armoury"));
    const bool Buy=Section==TEXT("buy");
    const bool HasPair=WeaponCycle(Account(),Fighter()).Count>1;
    const auto* Worn=PrimaryWeapon(Account(),Fighter());
    const FName WeaponSet=Worn?Worn->WeaponSet:NAME_None;
    if (Buy)
    {
        Speaker(TEXT("theodote"));
        Panel({570,130,1286,838});
        Button(TEXT("section buy"),TEXT("Buy"),{626,174,182,54},Selected,true,26);
        Button(TEXT("section bag"),TEXT("Sell and improve"),{829,174,298,54},Tab,true,26);
        if (HasPair)
            Button(TEXT("visit refit"),TEXT("Weapon refit"),{1147,174,242,54},Tab,Worn!=nullptr,26);
        if (HasPair && !Worn) Label(TEXT("Equip a weapon to refit it."),1803,201,21,Leaf,Strong,Right,384);
        else Caps(TEXT("Compare with worn gear"),1803,201,HasPair?386:611,Right,Leaf,16);
        for (int32 I=0;I<6;++I)
            Button(Indexed(TEXT("slot"),I),Human(Slots[I]),{628.f+197*I,256,185,55},I==Category?Selected:DefaultButton,true,24);
        int32 Row=0;
        for (const FVigilItem& Entry:Profile.Items)
        {
            if (Entry.Slot!=Slots[Category] || !Profile.CanWear(Entry) || Row>=4) continue;
            if (Entry.Slot==TEXT("weapon") && Entry.WeaponSet!=WeaponSet) continue;
            const float Y=333+Row*126;
            Item(Entry,nullptr,{624,Y,899,119});
            const bool CanBuy=Profile.Tesserae>=Entry.Price;
            Button(TEXT("buy ")+Entry.Id.ToString(),TEXT("Buy    ")+Number(Entry.Price),{1551,Y+21,245,62},Primary,CanBuy,27);
            if (!CanBuy) Label(TEXT("Need ")+Number(Entry.Price-Profile.Tesserae)+TEXT(" more"),1674,Y+101,18,Rose,Read,Mid,234);
            ++Row;
        }
        Stats({643,853,1144,71});
    }
    else
    {
        Panel({242,138,1436,832});
        Button(TEXT("section buy"),TEXT("Buy"),{302,179,158,58},Tab);
        Button(TEXT("section bag"),TEXT("Sell and improve"),{482,179,297,58},Selected,true,26);
        if (HasPair)
            Button(TEXT("visit refit"),TEXT("Weapon refit"),{800,179,248,58},Tab,Worn!=nullptr,26);
        Label(HasPair && !Worn?TEXT("Equip a weapon to refit it."):TEXT("Worn and bound pieces stay with you."),
            1604,210,22,Parchment,Read,Right,HasPair?532:731);
        Inventory(Fighter().Bag,false);
    }
    Footer();
}

void FVigilMenus::Stash()
{
    Fit(TEXT("narthex"),Screen); Fade(.72f);
    Header(TEXT("The shared chest"));
    Inventory(Fighter().Bag,false);
    Inventory(Profile.Stash,true);
    Fill({92,888,1736,72},Ink(0x100B09,.88f));
    Stats({117,890,879,65});
    Label(Prompt(TEXT("Drag a loose piece across or select Store or Take."),TEXT("Use the D-pad to choose a piece and A to move it.")),
        1798,924,22,Parchment,Read,Right,725);
    Footer();
    if (!Drag.Id.IsEmpty())
    {
        const bool ToChest=Drag.Id.StartsWith(TEXT("store "));
        const int32 UID=FCString::Atoi(*Drag.Id.Mid(ToChest?6:5));
        const auto& Source=ToChest?Fighter().Bag:Profile.Stash;
        if (const auto* Gear=Source.FindByPredicate([UID](const FVigilGear& G){return G.UID==UID;}))
        {
            if (const auto* Data=Profile.Definition(Gear->Id))
            {
                Fill(Drag.Rect,Ink(0x100B09,.58f));
                ItemSocket(*Data,{FMath::Clamp(MX-45,Screen.X,Screen.R()-90),
                    FMath::Clamp(MY-45,Screen.Y,Screen.B()-90),90,90});
            }
        }
    }
}

void FVigilMenus::Market()
{
    Fit(TEXT("narthex"),Screen); Fade(.71f);
    Header(TEXT("Silks and charms"));
    Speaker(TEXT("miriam"));
    const FVigilStock Stock=Profile.Stock();
    const bool Owned=Profile.Dyes.Contains(Stock.Dye);
    const bool Wearing=Fighter().Look.FindRef(TEXT("dye"))==Stock.Dye;
    Panel({586,211,1254,660});
    Caps(TEXT("From Pera    ·    New stock each night"),652,287,1000);
    Label(TEXT("Silks and charms"),650,361,52,Paper,Name,Left,1000);
    Rule(651,417,1122);
    if (const FVigilItem* Charm=Profile.Definition(Stock.Charm))
    {
        Item(*Charm,nullptr,{650,432,791,141});
        Button(TEXT("buy ")+Charm->Id.ToString(),TEXT("Buy   ")+Number(Charm->Price),{1465,466,304,68},Primary,Charm->Price<=Profile.Tesserae);
    }
    Fill({658,608,92,92},Dye(Stock.Dye));
    Border({658,608,92,92},Bronze,3);
    Border({665,615,78,78},Alpha(Lit,.58f),1);
    Caps(TEXT("Silk dye"),785,616,554);
    Label(Stock.Dye,784,653,34,Lit,Name);
    Label(TEXT("For every fighter at the bronze mirror."),785,692,22,Parchment);
    Button((Owned?TEXT("dye "):TEXT("buy "))+Stock.Dye,Wearing?TEXT("Worn"):Owned?FString(TEXT("Wear")):TEXT("Buy   ")+Number(Stock.DyePrice),
        {1465,615,304,68},Primary,!Wearing && (Owned || Profile.Tesserae>=Stock.DyePrice));
    Rule(651,738,1122);
    Button(TEXT("visit customise"),TEXT("Try on dyes"),{1386,765,383,62},DefaultButton,true,27);
    Footer();
}

void FVigilMenus::Talents()
{
    Fit(TEXT("narthex"),Screen); Fade(.67f);
    Header(TEXT("The talent mosaic"));
    const FVigilFighter& F=Fighter();
    const auto& Paths=Profile.PathsFor(F.Hero);
    if (Paths.Num()!=3)
    {
        Banner(TEXT("No mosaic available"),480);
        Button(TEXT("finish"),TEXT("Return"),{758,627,404,76},Primary);
        return;
    }
    const Box Stone{70,161,1152,768};
    Image(TEXT("mosaic-talents"),Stone);
    Border(Stone,Bronze);
    // Original socket centres are measured in the source stone's 1536 x 1024.
    static constexpr float Sockets[3][5][3]={
        {{610,794,125},{547,646,123},{510,487,126},{458,321,134},{467,133,184}},
        {{788,793,121},{785,644,123},{786,487,127},{784,313,138},{785,105,196}},
        {{965,793,124},{1022,644,121},{1066,492,125},{1115,323,137},{1114,135,181}}
    };
    for (int32 P=0;P<3;++P)
    {
        for (int32 I=0;I<Paths[P].Tiles.Num() && I<5;++I)
        {
            const auto& T=Paths[P].Tiles[I];
            const auto& S=Sockets[P][I];
            const float X=Stone.X+S[0]*.75f,Y=Stone.Y+S[1]*.75f,Size=S[2]*.75f;
            const bool Set=I<F.Tiles[P],Open=I==F.Tiles[P] && Profile.Points()>0;
            const bool Active=Hit(TileId(P,I),{X-Size/2,Y-Size/2,Size,Size});
            if (Active || Open) Badge(TEXT("g_halo"),X,Y,Size*.9f,Ink(0xFFAE54,Active?.92f:.45f));
            FString Icon=TEXT("i_")+T.Id.ToString();
            if (!Atlas.Contains(FName(*Icon,FNAME_Find))) Icon=FString(TEXT("i_"))+TalentsFallback[P];
            Badge(Icon,X,Y,Size*.43f,Set || Open?Color::White:Ink(0x94897C));
            if (Set) Badge(TEXT("i_check"),X+Size*.28f,Y+Size*.26f,14);
            if (Active || Set || Open) Arc(X,Y,Size*.45f,1,Active?Paper:Set?Gold:Leaf,Active?4.f:2.f);
        }
    }
    Panel({1240,144,614,808});
    Badge(TEXT("p_zoe"),1360,260,72);
    Caps(TEXT("Mosaicist"),1463,233,312);
    Label(TEXT("Zoe"),1461,280,49,Paper,Name);
    Rule(1291,363,510);
    Caps(FString::Printf(TEXT("%s   ·   %d available"),Info(F.Hero).Class,Profile.Points()),1293,409,507,Left,Gold,18);
    for (int32 P=0;P<3;++P)
    {
        const float Y=458+44*P;
        Label(Paths[P].Name,1293,Y,26,TilePath==P?Lit:Parchment,Name,Left,364);
        Label(Number(F.Tiles[P])+TEXT(" / 5"),1797,Y,22,TilePath==P?Gold:Leaf,Strong,Right);
    }
    Rule(1291,585,510);
    if (Paths.IsValidIndex(TilePath) && Paths[TilePath].Tiles.IsValidIndex(Tier))
    {
        const auto& T=Paths[TilePath].Tiles[Tier];
        Caps(Paths[TilePath].Name+TEXT("   ·   ")+Number(Tier+1)+TEXT(" of 5"),1295,626,505);
        if (T.Text.IsEmpty())
        {
            Badge(TEXT("i_")+T.Id.ToString(),1339,711,46);
            const bool Codex=EquippedSet(Profile,F)==TEXT("codex");
            const FString TalentText=Codex && T.Id==TEXT("spread")?FString(TEXT("The page spreads to another pool or foe")):
                Codex && T.Id==TEXT("glassfall")?FString(TEXT("Palimpsest splits into glass on landing")):T.Label;
            Paragraph(TalentText,{1406,653,392,119},29,Paper,Left,Name);
        }
        else
        {
            Label(T.Label,1293,679,32,Paper,Name,Left,508);
            Paragraph(T.Text,{1295,704,501,80},21,Parchment);
        }
        const bool Set=Tier<F.Tiles[TilePath];
        const bool CanSet=Tier==F.Tiles[TilePath] && Profile.Points()>0;
        const FString Tip=Set?TEXT("Set in gold"):CanSet?TEXT("Select to lay this tile"):Tier>F.Tiles[TilePath]?TEXT("Set the previous tile first."):TEXT("Earn a tile every second level.");
        Label(Tip,1295,808,22,CanSet?Jade:Leaf,Strong,Left,505);
    }
    Button(TEXT("respec"),Profile.Fee()>0?TEXT("Lift all tiles     ")+Number(Profile.Fee()):FString(TEXT("Lift all tiles     Free")),
        {1294,851,504,61},DefaultButton,Profile.Spent()>0 && Profile.Tesserae>=Profile.Fee(),26);
    Footer(TEXT("Left and Right switch paths. Up and Down move between tiles."));
}

bool FVigilMenus::CheckRefit(bool CheckPreview) const
{
    if (!Review || !Review->bRefit || PC.Frame().Phase!=TEXT("hub") || PC.Frame().Online) return false;
    const auto& R=*Review;
    FGuid Id;
    if (!R.RefitSlot.StartsWith(TEXT("UI_Refit_"),ESearchCase::CaseSensitive) ||
        !FGuid::Parse(R.RefitSlot.Mid(9),Id) || !Id.IsValid() || Profile.CurrentSlot()!=R.RefitSlot ||
        Profile.bLoadFailed || Profile.bSaveFailed || Profile.Roster.Num()!=3 || Profile.Active!=R.RefitSteps/3%3 ||
        R.RefitSteps<0 || R.RefitSteps>9 || Profile.Tesserae!=R.RefitFunds || !Profile.Stash.IsEmpty() ||
        !Profile.Receipts.IsEmpty() || R.RefitUIDs.Num()!=3) return false;
    const TCHAR* Kinds[]={TEXT("martim"),TEXT("toxotes"),TEXT("kandelaptes")};
    const TCHAR* BaseMoves[]={TEXT("shield_rush"),TEXT("roll_shot"),TEXT("spill_oil")};
    const TCHAR* AlternateMoves[]={TEXT("shoulder_break"),TEXT("pinning_roll"),TEXT("illuminate")};
    const TCHAR* Titles[]={TEXT("Shoulder Break"),TEXT("Pinning Roll"),TEXT("Illuminated Page")};
    for (int32 I=0;I<3;++I)
    {
        const auto& Player=Profile.Roster[I];
        const int32 UID=Player.Equipped.FindRef(TEXT("weapon"));
        const auto* Gear=Player.FindGear(UID);
        const auto* Entry=PrimaryWeapon(Profile,Player);
        const bool Changed=R.RefitSteps==I*3+1;
        const FName Set=Changed?AlternateSet(Player.Hero):NAME_None;
        if (Player.Hero!=Kinds[I] || Player.Bag.Num()!=2 || !Gear || !Entry || UID<=0 || UID!=R.RefitUIDs[I] ||
            Gear->Rank!=0 || !Gear->bBound || Entry->Tier!=1 || Entry->WeaponSet!=Set ||
            Gear->Id!=FVigilProfile::WeaponId(Player.Hero,0,Set) || Profile.ComputeStats(Player).WeaponSet!=Set)
            return false;
        const auto& Q=VigilCombat::Kit(Player.Hero,Set).Skills[0];
        if (Q.Id!=(Changed?AlternateMoves[I]:BaseMoves[I]) || !Q.Name || !Q.Description || !*Q.Description ||
            (Changed && FString(Q.Name)!=Titles[I])) return false;
        if (CheckPreview && I==Profile.Active)
        {
            const auto* Model=PC.Frame().Local();
            if (!Model || Preview()!=Player.Hero || Model->Kind!=Player.Hero || Model->Tier!=1 ||
                Model->Build.WeaponSet!=Set || VigilCombat::Cost(*Model,0)!=Q.Cost) return false;
        }
    }
    return true;
}

bool FVigilMenus::ChangeRefit(FName Command,const FString& Arg)
{
    // The mutable check has exactly six reversible weapon changes and
    // three fighter switches. No arbitrary review action can reach Menu.
    if (!CheckRefit(false) || Review->RefitSteps>=9) return false;
    const int32 Step=Review->RefitSteps;
    if (Step%3==2)
    {
        if (Page!=TEXT("narthex") || Command!=TEXT("active") || Arg!=FString::FromInt((Step/3+1)%3)) return false;
    }
    else if (Page!=TEXT("refit") || Command!=TEXT("refit") || !Arg.IsEmpty()) return false;
    if (!PC.Menu(Command,Arg)) return false;
    ++Review->RefitSteps;
    return CheckRefit(false);
}

bool FVigilMenus::ReviewSwap(const FString& Arg)
{
    if (!Review || !Review->bAccess || !Review->Sandbox || Page!=TEXT("settings") || Section!=TEXT("gamepad")) return false;
    // Only the sandbox map is mutable. No command reaches a controller.
    constexpr int32 Pairs[][2]={{8,0},{7,9},{7,7},{8,8}};
    const int32 I=Review->Swaps;
    if (I<0 || I>=int32(UE_ARRAY_COUNT(Pairs))) return false;
    const auto* Action=PadRoles[Pairs[I][0]].Button;
    const auto* Physical=PadRoles[Pairs[I][1]].Button;
    if (Arg!=FString(Action)+TEXT(" ")+Physical) return false;
    auto& S=Review->Sandbox->Settings;
    auto* Assigned=S.PadKeys.Find(Action);
    const auto* Other=S.PadKeys.FindKey(Physical);
    if (!Assigned || !Other) return false;
    Swap(*Assigned,S.PadKeys.FindChecked(*Other));
    ++Review->Swaps;
    const TCHAR* Q[]={TEXT("RB + X"),TEXT("RB + Y"),TEXT("RB + X"),TEXT("LT + X")};
    const TCHAR* Second[]={TEXT("RB + Y"),TEXT("RB + X"),TEXT("RB + Y"),TEXT("LT + Y")};
    return PadHint(S,TEXT("q"))==Q[I] && PadHint(S,TEXT("e"))==Second[I] &&
        PadHint(S,TEXT("r"))==(I==3?TEXT("LT + B"):TEXT("RB + B")) &&
        PadHint(S,TEXT("attack"))==(I==3?TEXT("RB"):TEXT("LT"));
}

bool FVigilMenus::SampleOrigin(const FString& Scenario)
{
    // Exercise the actual tabs, input handlers, forecast and result layouts.
    // Never start a server, create a fighter, write a refit or bank a receipt.
    if (!Review || !Review->bOrigin || PC.Frame().Phase!=TEXT("hub")) return false;
    if (Scenario==TEXT("begin"))
    {
        if (bOriginalNight || NightRoute()!=TEXT("gilded lamplight")) return false;
        Review->Sandbox=MakeShared<FVigilProfile>(Profile);
        auto& Copy=*Review->Sandbox;
        Copy.Settings.UIScale=1.2f;
        Copy.Roster.SetNum(1);
        Copy.Active=0;
        auto& Owner=Copy.Roster[0];
        Owner.Hero=TEXT("martim"); Owner.Name=TEXT("Martim Anes");
        Owner.Bag.Reset(); Owner.Equipped.Reset();
        auto& Held=Owner.Bag.AddDefaulted_GetRef();
        Held.Id=FVigilProfile::WeaponId(Owner.Hero,0); Held.UID=172; Held.bBound=true;
        Owner.Equipped.Add(TEXT("weapon"),Held.UID);
        if (!PrimaryWeapon(Copy,Owner) || !EquippedSet(Copy,Owner).IsNone()) return false;
        Review->RewardFrame=MakeShared<FVigilFrame>();
        Review->RewardFrame->Phase=TEXT("hub");
        bPad=bMouse=false;
        Go(TEXT("night"),TEXT("solo"));
        return true;
    }
    if (!Review->Sandbox || !Review->RewardFrame) return false;
    auto& Owner=Review->Sandbox->Roster[0];
    if (Scenario==TEXT("keyboard"))
    {
        if (!Key(EKeys::N,IE_Pressed) || !bOriginalNight || NightRoute()!=TEXT("gilded lamplight original")) return false;
        Execute(TEXT("state drowned")); Execute(TEXT("difficulty dusk"));
        return Key(EKeys::Up,IE_Pressed) && Focus==TEXT("difficulty dusk") && NightRoute()==TEXT("drowned dusk original");
    }
    if (Scenario==TEXT("gamepad"))
    {
        if (!Key(EKeys::Gamepad_FaceButton_Top,IE_Pressed) || bOriginalNight) return false;
        Execute(TEXT("firstboss")); Execute(TEXT("secondboss")); Execute(TEXT("thirdboss")); Execute(TEXT("lastboss"));
        return NightRoute()==TEXT("drowned dusk bellfounder sounder horologist keeper");
    }
    if (Scenario==TEXT("mouse"))
    {
        const auto* TabControl=Controls.FindByPredicate([](const Control& C){return C.Id==TEXT("format original");});
        if (!TabControl) return false;
        MX=TabControl->Rect.CX(); MY=TabControl->Rect.CY();
        if (!Key(EKeys::LeftMouseButton,IE_Pressed) || !bOriginalNight || NightRoute()!=TEXT("drowned dusk original")) return false;
        Owner.Bag[0].Id=FVigilProfile::WeaponId(Owner.Hero,0,TEXT("mattock"));
        return ActiveWeaponSet()==TEXT("mattock");
    }
    if (Scenario==TEXT("restore"))
    {
        return Key(EKeys::Gamepad_DPad_Left,IE_Pressed) && Focus==TEXT("format expanded") &&
            Key(EKeys::Gamepad_FaceButton_Bottom,IE_Pressed) && !bOriginalNight &&
            NightRoute()==TEXT("drowned dusk bellfounder sounder horologist keeper");
    }
    if (Scenario==TEXT("blocked"))
    {
        Owner.Hero=TEXT("varangian");
        Select(TEXT("host"),false);
        return Key(EKeys::Gamepad_FaceButton_Top,IE_Pressed) && bOriginalNight;
    }
    if (Scenario==TEXT("guide"))
        return Key(EKeys::Gamepad_FaceButton_Bottom,IE_Pressed) && Dialog.Action==TEXT("originalhero");
    if (Scenario==TEXT("roster"))
        return Key(EKeys::Gamepad_FaceButton_Bottom,IE_Pressed) && Page==TEXT("fighters") && OriginalHero(Hero);
    if (Scenario==TEXT("guest"))
    {
        Go(TEXT("coop"),TEXT("address")); return true;
    }
    if (Scenario==TEXT("confirm"))
        return Key(EKeys::Two,IE_Pressed) && ChosenBoon==TEXT("gold_answer") &&
            Dialog.Message.Contains(TEXT("Every gold shatter heals the party for 8.")) && !Dialog.Message.Contains(TEXT("dodge"));
    if (Scenario==TEXT("done"))
    {
        if (EquippedSet(Account(),Owner)!=TEXT("mattock") || Owner.Bag[0].UID!=172 || !Owner.Bag[0].bBound) return false;
        Review->Sandbox.Reset(); Review->RewardFrame.Reset();
        bOriginalNight=bBellfounder=bSounder=bHour=bKeeper=false;
        State=TEXT("gilded"); Difficulty=TEXT("lamplight");
        bMouse=bPad=false; MX=MY=-1000;
        Go(TEXT("title")); return true;
    }
    Review->RewardFrame=MakeShared<FVigilFrame>();
    auto& D=*Review->RewardFrame;
    Owner.Hero=TEXT("martim");
    const bool Last=Scenario==TEXT("last"), Terms=Scenario==TEXT("terms"), Vote=Scenario==TEXT("vote");
    const bool WaitingForHost=Scenario==TEXT("waiting");
    D.Original=true; D.Online=Last || Vote || WaitingForHost;
    D.State=Last?TEXT("burning"):TEXT("gilded"); D.Difficulty=TEXT("lamplight");
    D.LocalId=1; D.Host=D.Online?2:1; D.Tick=120;
    D.Bodies.SetNum(D.Online?2:1);
    auto& Me=D.Bodies[0];
    Me.Id=1; Me.Kind=Owner.Hero; Me.Name=Owner.Name; Me.Hp=Me.MaxHp=110;
    Me.BaseLoot=875; Me.Drops={TEXT("body1"),TEXT("charm1")}; Me.Purse=Me.Drops[0];
    if (D.Online)
    {
        auto& Ally=D.Bodies[1];
        Ally.Id=2; Ally.Kind=TEXT("toxotes"); Ally.Name=TEXT("Eudokia"); Ally.Hp=Ally.MaxHp=92; Ally.Ready=true;
        if (Vote) Ally.Vote=TEXT("keep_vigil");
        if (Last) Ally.Picked=TEXT("kindling");
    }
    if (WaitingForHost)
    {
        D.Phase=TEXT("waiting"); D.Address=TEXT("192.0.2.42:7777");
        Go(TEXT("waiting"),TEXT("ready"));
        return ActiveWeaponSet().IsNone();
    }
    if (Scenario==TEXT("dawn"))
    {
        D.Phase=TEXT("over"); D.Watch=9; D.Result=TEXT("dawn"); D.DawnSeconds=5.f;
        D.NightId=TEXT("OriginalReview"); Me.Banked=2876;
        Owner.Level=8; Owner.XP=127;
        auto& Receipt=Review->Sandbox->Last;
        Receipt={}; Receipt.Id=TEXT("OriginalReview_1"); Receipt.Watch=9; Receipt.Outcome=TEXT("dawn");
        Receipt.Banked=Me.Banked; Receipt.XP=260; Receipt.PreviousLevel=7; Receipt.Drops=Me.Drops;
        Go(TEXT("result"),TEXT("return"));
        return DawnShot();
    }
    const bool Paused=Scenario==TEXT("pause");
    if (!Last && !Terms && !Vote && !Paused && Scenario!=TEXT("boon")) return false;
    D.Phase=Paused?TEXT("wave"):Terms || Vote?TEXT("choice"):TEXT("boon");
    D.Watch=Paused?9:Last || Vote?8:3;
    D.Paused=Paused;
    D.Until=Paused?0:D.Tick+(Terms || Vote?35:20)*Vigil::Rate;
    D.Oaths={TEXT("full_benches"),TEXT("two_captains")};
    Me.Boons={TEXT("last_leaf"),TEXT("gilders_hand")};
    if (D.Watch>=8)
    {
        D.Oaths.Append({TEXT("oil_on_water"),TEXT("second_breath"),TEXT("dry_throat"),TEXT("heavy_hands"),TEXT("keep_vigil")});
        Me.Boons.Append({TEXT("ember_step"),TEXT("lit_edge"),TEXT("toll"),TEXT("deep_voice"),TEXT("aftersound")});
    }
    if (Paused) D.Oaths.Add(TEXT("keep_vigil"));
    if (Terms || Vote || Paused) Me.Boons.Add(TEXT("gold_answer"));
    float Rate=1.f+.15f*(Paused?D.Watch-1:D.Watch);
    for (const FName Oath:D.Oaths) Rate+=.01f*FindOffer(Oath)->Bonus;
    D.RewardNow=Rate*(Last?1.8f:!Paused && D.Watch%3==0?1.2f:1.f);
    Me.Tesserae=FMath::RoundToInt(Me.BaseLoot*D.RewardNow);
    if (Paused) Go(TEXT("pause"),TEXT("resume"));
    else if (Terms || Vote)
    {
        if (Vote) D.OathOffers={TEXT("keep_vigil")};
        else D.OathOffers={TEXT("oil_on_water"),TEXT("dry_throat"),TEXT("heavy_hands")};
        Go(TEXT("choice"),TEXT("oath ")+D.OathOffers[0].ToString());
    }
    else
    {
        if (Last) Me.Offers={TEXT("kindling"),TEXT("gold_answer")};
        else Me.Offers={TEXT("lit_edge"),TEXT("gold_answer"),TEXT("aftersound")};
        Go(TEXT("boon"),TEXT("boon ")+Me.Offers[0].ToString());
    }
    return ActiveWeaponSet().IsNone();
}

bool FVigilMenus::SampleAccess(const FString& Scenario)
{
    if (!Review || !Review->bAccess || PC.Frame().Phase!=TEXT("hub")) return false;
    if (Scenario==TEXT("begin"))
    {
        Review->Sandbox=MakeShared<FVigilProfile>(Profile);
        auto& S=Review->Sandbox->Settings;
        S=FVigilSettings();
        S.bCaptions=S.bToggleCharge=S.bToggleInteract=S.bReducedMotion=S.bGentleTiming=true;
        S.Rumble=.65f;
        S.Master=S.Effects=S.Music=S.Ambience=0;
        S.UIScale=1.2f;
        bPad=bMouse=false;
        Go(TEXT("settings"));
        return Bind(TEXT("heavy"))==TEXT("T") && S.PadKeys.Num()==10;
    }
    if (!Review->Sandbox) return false;
    if (Scenario==TEXT("done"))
    {
        for (const auto& Role:PadRoles) if (Account().Settings.PadKeys.FindRef(Role.Button)!=Role.Button) return false;
        Review->RewardFrame.Reset();
        Review->Sandbox.Reset();
        bPad=bMouse=false;
        Go(TEXT("title"));
        return true;
    }
    if (Scenario==TEXT("jam"))
    {
        // Simulate a late read one second before the hands restart. The
        // crescents have expired and no current dial can be indexed.
        Review->RewardFrame=MakeShared<FVigilFrame>();
        auto& D=*Review->RewardFrame;
        D.Phase=TEXT("wave"); D.LocalId=1; D.Watch=9; D.Tick=600; D.Hour=D.Boss=true;
        D.Volume=D.Effects=D.Music=D.Ambience=0;
        PC.GetPlayerViewPoint(D.Camera,D.View);
        D.Bodies.SetNum(2);
        auto& Me=D.Bodies[0]; Me.Kind=TEXT("martim"); Me.Id=1; Me.Name=TEXT("Martim Anes");
        auto& Boss=D.Bodies[1]; Boss.Kind=TEXT("horologist"); Boss.Id=2; Boss.Height=3.6f;
        Boss.Hp=1902; Boss.MaxHp=3900; Boss.Z=7; Boss.Stagger=Boss.MaxStagger;
        Boss.Act(D.Tick-120,TEXT("staggered"),180);
        auto& E=D.Events.AddDefaulted_GetRef();
        E.Type=TEXT("hourBroken"); E.By=E.Id=Boss.Id; E.Kind=Boss.Kind; E.Tick=Boss.ActionTick;
        bPad=false;
        Go(TEXT("fight"));
        return true;
    }
    if (Scenario==TEXT("flight"))
    {
        // Keep all three teammates and the arrow behind the real camera.
        // Project them through the normal HUD even on a very wide display.
        Review->RewardFrame=MakeShared<FVigilFrame>();
        auto& D=*Review->RewardFrame;
        D.Phase=TEXT("wave"); D.LocalId=1; D.Watch=5; D.Tick=360; D.Online=true;
        D.Volume=D.Effects=D.Music=D.Ambience=0;
        PC.GetPlayerViewPoint(D.Camera,D.View);
        const FRotator Yaw(0,D.View.Yaw,0);
        const auto At=[&](double Ahead,double Side)
        {
            const FVector P=D.Camera+Yaw.RotateVector(FVector(Ahead*100,Side*100,0));
            return FVector2D(-P.Y*.01,P.X*.01);
        };
        const auto Member=[&](const TCHAR* Kind,const TCHAR* Title,FVector2D P)
        {
            auto& Body=D.Bodies.AddDefaulted_GetRef();
            Body.Kind=Kind; Body.Name=Title; Body.Id=D.Bodies.Num();
            Body.X=float(P.X); Body.Z=float(P.Y); Body.Y=float(D.Camera.Z*.01);
            Body.Fervour=100;
        };
        Member(TEXT("martim"),TEXT("Martim Anes"),At(0,0));
        Member(TEXT("toxotes"),TEXT("Eudokia of Blachernae"),At(-6,-8));
        Member(TEXT("melodos"),TEXT("Irene"),At(-11,0));
        Member(TEXT("spatharios"),TEXT("Niketas the Younger"),At(-5,7));
        const auto AddBolt=[&](double Side,bool Friendly)
        {
            const FVector2D P=At(-12,Side);
            auto& Bolt=D.Shots.AddDefaulted_GetRef();
            Bolt.Kind=TEXT("cinder_arrow"); Bolt.Id=20+D.Shots.Num(); Bolt.Friendly=Friendly;
            Bolt.X=float(P.X); Bolt.Z=float(P.Y); Bolt.Y=float(D.Camera.Z*.01);
            Bolt.Vx=(D.Bodies[0].X-Bolt.X)*1.4f;
            Bolt.Vz=(D.Bodies[0].Z-Bolt.Z)*1.4f;
        };
        AddBolt(9,false); AddBolt(9,false); AddBolt(-6,true);
        bPad=true;
        Go(TEXT("fight"));
        return true;
    }
    const bool Company=Scenario==TEXT("help");
    if (!Company && Scenario!=TEXT("flank")) return false;
    // Exercise actual presentation code on a silent, stationary frame.
    // The player controller, camera, profile and world stay in the hub.
    Review->RewardFrame=MakeShared<FVigilFrame>();
    auto& D=*Review->RewardFrame;
    D.Phase=TEXT("wave"); D.LocalId=1; D.Watch=4; D.Tick=Company?240:120;
    D.Volume=D.Effects=D.Music=D.Ambience=0;
    D.GentleTiming=!Company; D.Online=Company;
    auto& Me=D.Bodies.AddDefaulted_GetRef();
    Me.Kind=TEXT("martim"); Me.Id=1; Me.Name=TEXT("Martim Anes"); Me.Fervour=100;
    auto& Other=D.Bodies.AddDefaulted_GetRef();
    Other.Id=2; Other.X=Company?-5.f:5.f; Other.Z=Company?-3.f:1.f;
    auto& E=D.Events.AddDefaulted_GetRef();
    E.Type=Company?TEXT("down"):TEXT("telegraph"); E.Tick=D.Tick;
    E.By=2; E.Target=Company?2:1; E.Id=7;
    if (Company)
    {
        Other.Kind=TEXT("toxotes"); Other.Name=TEXT("Eudokia");
        Other.Hp=0; Other.DownUntil=D.Tick+600;
    }
    else
    {
        Other.Kind=TEXT("cinder_archer");
        auto& W=D.Warnings.AddDefaulted_GetRef();
        W.Id=7; W.By=2; W.Red=true; W.Lands=D.Tick+49;
        W.Shape=TEXT("line"); W.X=Other.X; W.Z=Other.Z; W.Width=1; W.Length=11;
        W.Yaw=FMath::Atan2(-W.X,-W.Z);
        // Replay a short silent crowd before the real layout samples. An
        // urgent warning displaces a footstep, stays put when the camera
        // turns and cannot be spammed by repeated packets. The downed ally
        // gets the next slot before a low-priority sound can interrupt it.
        FVigilFrame Burst=D;
        Burst.Online=true; Burst.GentleTiming=false;
        Burst.Tick=110; Burst.Events[0].Type=TEXT("waveStart"); Burst.Events[0].Tick=Burst.Tick;
        Listen(Burst);
        if (Caption.Topic!=TEXT("wave")) return false;
        Burst.Tick=120; Burst.Events=D.Events;
        Listen(Burst);
        if (Caption.Topic!=TEXT("red") || Caption.Bearing!=TEXT("Left")) return false;
        Burst.View.Yaw=180.;
        Burst.Tick=125;
        Listen(Burst);
        if (Caption.Born!=120 || Caption.Bearing!=TEXT("Left")) return false;
        auto& Ally=Burst.Bodies.AddDefaulted_GetRef();
        Ally.Id=3; Ally.Kind=TEXT("melodos"); Ally.Name=TEXT("Irene"); Ally.Hp=0; Ally.DownUntil=600;
        auto& Cry=Burst.Events.AddDefaulted_GetRef();
        Cry.Type=TEXT("down"); Cry.By=Cry.Target=3; Cry.Tick=Burst.Tick=128;
        Listen(Burst);
        if (Caption.Topic!=TEXT("red") || Queued.Topic!=TEXT("allyDown")) return false;
        Burst.Events.Reset(); Burst.Tick=139;
        Listen(Burst);
        if (Caption.Topic!=TEXT("allyDown") || Queued.Rank) return false;
        Burst.Phase=TEXT("hub");
        Listen(Burst);
        if (Caption.Rank || Queued.Rank || !RepeatAfter.IsEmpty()) return false;
    }
    bPad=true;
    Go(TEXT("fight"));
    return Bind(TEXT("q"))==TEXT("RB + Y") && UseKey()==TEXT("Tap Y") && ChargeKey()==TEXT("Tap RT");
}

bool FVigilMenus::SampleDawn(const FString& Scenario)
{
    if (!Review || !Review->bDawn || PC.Frame().Phase!=TEXT("hub")) return false;
    if (Scenario==TEXT("solo") && !CheckLocalRecap()) return false;
    if (Scenario==TEXT("done"))
    {
        Review->RewardFrame.Reset();
        Review->Sandbox.Reset();
        bPad=bMouse=false;
        Go(TEXT("title"));
        return true;
    }
    const bool Many=Scenario==TEXT("company");
    const bool Mouse=Scenario==TEXT("mouse");
    const bool Settled=Scenario==TEXT("settled");
    const bool Earlier=Scenario==TEXT("ring") || Scenario==TEXT("ten") || Scenario==TEXT("eleven");
    const bool EarlyExit=Scenario==TEXT("continue"), LostGear=Scenario==TEXT("fell");
    const bool CashOut=Scenario==TEXT("bank");
    if (!Many && !Mouse && !Settled && !Earlier && !EarlyExit && !LostGear && !CashOut && Scenario!=TEXT("solo")) return false;
    // Draw the real result controls against private data. The camera and
    // world remain in the narthex. No receipt is banked or persisted.
    Review->RewardFrame=MakeShared<FVigilFrame>();
    Review->Sandbox=MakeShared<FVigilProfile>(Profile);
    auto& D=*Review->RewardFrame;
    auto& Copy=*Review->Sandbox;
    if (!Copy.Roster.IsValidIndex(Copy.Active)) return false;
    auto& Player=Copy.Roster[Copy.Active];
    Copy.Settings.UIScale=1.2f;
    Player.Hero=TEXT("martim");
    Player.Bag.Reset(); Player.Equipped.Reset();
    for (const TCHAR* Slot:Slots)
    {
        const FName Rule(*(FString(Slot)+TEXT("0")));
        if (!Copy.Definition(Rule)) return false;
        auto& Gear=Player.Bag.AddDefaulted_GetRef();
        Gear.UID=300+Player.Bag.Num(); Gear.Rank=2; Gear.Id=Rule;
        Player.Equipped.Add(Slot,Gear.UID);
    }
    Player.Name=Many?TEXT("Theodora of Blachernae"):TEXT("Martim Anes");
    Player.Level=Many?20:8; Player.XP=Many?0:127;
    D.Phase=EarlyExit?TEXT("wave"):TEXT("over");
    D.Result=EarlyExit?NAME_None:LostGear?FName(TEXT("fell")):CashOut?FName(TEXT("rang_out")):FName(TEXT("dawn"));
    D.Online=Many || EarlyExit;
    D.Watch=EarlyExit || Scenario==TEXT("ten")?10:Scenario==TEXT("eleven")?11:Earlier?9:LostGear?8:CashOut?5:12;
    D.NightId=TEXT("DawnReview"); D.LocalId=D.Host=1;
    // A fresh skip with an attack binding is valid after 1.5 s. Early
    // leavers and failures always retain the ordinary summary.
    D.DawnSeconds=EarlyExit || LostGear || CashOut?-1.f:Settled || Earlier?5.f:1.8f;
    auto& Me=D.Bodies.AddDefaulted_GetRef();
    Me.Kind=Player.Hero; Me.Id=1; Me.Name=Player.Name;
    Me.MaxHp=110; Me.Hp=LostGear?0:110; Me.Out=LostGear;
    Me.RungOut=Earlier || EarlyExit || CashOut;
    Me.RungWatch=EarlyExit?9:(Me.RungOut || LostGear)?D.Watch:0;
    Me.RungDawn=Earlier || EarlyExit;
    auto& Receipt=Copy.Last;
    Receipt={};
    Receipt.Id=TEXT("DawnReview_1"); Receipt.Watch=EarlyExit?9:D.Watch;
    Receipt.Banked=LostGear?0:Many?106425:872; Receipt.XP=Many?19430:260;
    Receipt.Outcome=LostGear?TEXT("fell"):CashOut?TEXT("rang_out"):TEXT("dawn");
    Receipt.PreviousLevel=Many?13:7;
    if (LostGear)
    {
        Receipt.Lost=1487; Receipt.Killer=TEXT("cinder_archer"); Receipt.Purse=TEXT("hands3");
        Receipt.Drops={TEXT("body3"),TEXT("hands3"),TEXT("weapon3"),TEXT("hands3"),TEXT("head3"),TEXT("feet3"),TEXT("weapon3")};
    }
    else if (Many || CashOut || EarlyExit)
        Receipt.Drops={TEXT("hands3"),TEXT("weapon3"),TEXT("charm3"),TEXT("feet3"),
            TEXT("body1"),TEXT("head3"),TEXT("hands3")};
    else if (Earlier) Receipt.Drops={TEXT("weapon3"),TEXT("head3"),TEXT("hands3")};
    else if (!Settled) Receipt.Drops={TEXT("body3")};
    if (EarlyExit)
    {
        auto& Ally=D.Bodies.AddDefaulted_GetRef();
        Ally.Id=2; Ally.Kind=TEXT("melodos"); Ally.Name=TEXT("Irene"); Ally.Hp=Ally.MaxHp=120;
    }
    bPad=Many; bMouse=Mouse;
    Go(TEXT("result"),EarlyExit?TEXT("watch"):TEXT("return"));
    return DawnShot()==(D.DawnSeconds>=0) && CanWatch()==EarlyExit;
}

bool FVigilMenus::SampleRewards(const FString& Scenario)
{
    if (!Review || !Review->bRewards) return false;
    if (Scenario==TEXT("done"))
    {
        Review->RewardFrame.Reset();
        Go(TEXT("title"));
        return true;
    }
    Review->RewardFrame=MakeShared<FVigilFrame>();
    auto& D=*Review->RewardFrame;
    const bool NewTerms=Scenario==TEXT("new_terms");
    const bool Premium=Scenario==TEXT("premium");
    const bool Terms=Scenario==TEXT("burdens") || Scenario==TEXT("company") || Scenario==TEXT("tithe") || NewTerms || Premium;
    const bool Complete=Scenario==TEXT("full");
    const bool Paused=Scenario==TEXT("pause") || Complete;
    const bool Personal=Scenario.StartsWith(TEXT("seal_"));
    const bool Narrow=Scenario==TEXT("seal_toxotes") || Scenario==TEXT("seal_kandelaptes");
    D.Phase=Paused?TEXT("wave"):Terms?TEXT("choice"):TEXT("boon");
    D.Online=Scenario==TEXT("company") || Scenario==TEXT("chord") || Scenario==TEXT("seal_toxotes") || NewTerms || Complete;
    D.Paused=Paused;
    D.Watch=Personal || Premium?3:NewTerms?6:Complete?AllBoons+1:Paused?16:D.Online?9:Scenario==TEXT("tithe")?11:Scenario==TEXT("water")?1:4;
    D.State=Scenario==TEXT("revised")?TEXT("burning"):TEXT("gilded");
    D.Difficulty=TEXT("lamplight");
    D.Until=D.Online?(Terms?35:20)*Vigil::Rate:0;
    D.Bodies.SetNum(D.Online?4:1);
    D.LocalId=1;
    auto& Me=D.Bodies[0];
    Me.Id=1; Me.Kind=TEXT("martim"); Me.Name=TEXT("Martim Anes");
    Me.Drops={TEXT("feet1"),TEXT("charm0")};
    Me.Purse=Me.Drops[0];
    if (Personal)
    {
        Me.Kind=FName(*Scenario.Mid(5));
        if (!Vigil::Hero(Me.Kind)) return false;
        Me.Name=Info(Me.Kind).Player;
        const FName Signature=VigilDeck::Signature(Me.Kind);
        const FName Material=VigilDeck::Material(Signature);
        if (Signature.IsNone() || Material.IsNone()) return false;
        FName First=TEXT("thin_glass"),Third=TEXT("passing_bell");
        if (Material==TEXT("glass"))
        {
            Me.Boons={TEXT("cut_glass"),TEXT("thin_glass")};
            First=TEXT("assay"); Third=TEXT("hot_wine");
        }
        else if (Material==TEXT("gold"))
        {
            Me.Boons={TEXT("last_leaf"),TEXT("assay")};
            First=TEXT("hot_wine"); Third=TEXT("backwash");
        }
        else if (Material==TEXT("bronze"))
        {
            Me.Boons={TEXT("toll"),TEXT("deep_voice")};
            Third=TEXT("assay");
        }
        else if (Material==TEXT("water"))
        {
            Me.Boons={TEXT("river_step"),TEXT("cool_blood")};
            First=TEXT("backwash");
        }
        else Me.Boons={TEXT("lit_edge"),TEXT("kindling")};
        Me.Offers={First,Signature};
        if (Narrow) D.Oaths.Add(TEXT("narrow_choice"));
        else Me.Offers.Add(Third);
    }
    else if (NewTerms) D.OathOffers={TEXT("all_at_once"),TEXT("honour_guard"),TEXT("narrow_choice")};
    else if (Scenario==TEXT("water")) Me.Offers={TEXT("undertow"),TEXT("river_step"),TEXT("cool_blood")};
    else if (Scenario==TEXT("revised"))
    {
        Me.Boons={TEXT("gilders_hand"),TEXT("last_leaf")};
        Me.Offers={TEXT("gold_answer"),TEXT("lit_edge"),TEXT("river_step")};
    }
    else if (Scenario==TEXT("glass")) Me.Offers={TEXT("cut_glass"),TEXT("starfall"),TEXT("clear_pane")};
    else if (Scenario==TEXT("chord"))
    {
        Me.Boons={TEXT("cut_glass"),TEXT("starfall"),TEXT("river_step"),TEXT("cool_blood"),
            TEXT("gold_answer"),TEXT("last_leaf"),TEXT("toll"),TEXT("lit_edge")};
        Me.Offers={TEXT("clear_pane"),TEXT("undertow"),TEXT("gilders_hand")};
    }
    else if (Premium)
    {
        D.Oaths={TEXT("dry_throat"),TEXT("oil_on_water")};
        D.OathOffers={TEXT("heavy_hands"),TEXT("full_benches"),TEXT("two_captains")};
    }
    else if (Scenario==TEXT("burdens")) D.OathOffers={TEXT("short_wick"),TEXT("stone_nerves"),TEXT("shallow_cup")};
    else if (Scenario==TEXT("company")) D.OathOffers={TEXT("twin_hounds"),TEXT("long_draw"),TEXT("quickening")};
    else if (Scenario==TEXT("tithe")) D.OathOffers={TEXT("lamp_tithe"),TEXT("second_breath"),TEXT("heavy_hands")};
    else if (!Paused) return false;
    for (const auto& O:OffersById)
    {
        const FName Id(O.Id);
        if (O.Bonus>0 && !D.OathOffers.Contains(Id) && D.Oaths.Num()<D.Watch-1) D.Oaths.AddUnique(Id);
        if (!O.Bonus && !Me.Offers.Contains(Id) && Me.Boons.Num()<D.Watch-1)
        {
            const auto& Deck=VigilDeck::Cards;
            for (const auto& Card:Deck) if (Card.Id==Id && (Card.Hero.IsNone() || Card.Hero==Me.Kind))
                Me.Boons.AddUnique(Id);
        }
    }
    if (Paused) D.Oaths.AddUnique(TEXT("keep_vigil"));
    if (Complete && (Me.Boons.Num()!=AllBoons || D.Oaths.Num()!=17 || InChord(Me,TEXT("Gold"))!=5))
        return false;
    float Haul=1.f+.15f*(D.Watch-int32(Paused));
    for (FName Id:D.Oaths) if (const FOffer* O=FindOffer(Id)) Haul+=O->Bonus*.01f;
    D.RewardNow=Haul*(D.Watch%3==0?1.2f:1.f);
    D.RewardNext=Haul+.15f;
    Me.BaseLoot=Premium?200:1453;
    Me.Tesserae=FMath::RoundToInt(Me.BaseLoot*D.RewardNow);
    if (Premium)
    {
        constexpr int32 Expected[]={430,440,450};
        if (Me.Tesserae!=444 || D.OathOffers.Num()!=3) return false;
        for (int32 I=0;I<3;++I)
        {
            const auto* O=FindOffer(D.OathOffers[I]);
            if (!O || After(D,Me,*O)!=Expected[I]) return false;
        }
    }
    const TCHAR* Names[]={TEXT("Irene of Blachernae"),TEXT("Niketas the Younger"),TEXT("Ragna")};
    for (int32 I=1;I<D.Bodies.Num();++I)
    {
        auto& Ally=D.Bodies[I];
        Ally.Id=I+1; Ally.Kind=TEXT("melodos"); Ally.Name=Names[I-1];
        if (Terms) Ally.Vote=D.OathOffers[I-1];
        else if (!Me.Offers.IsEmpty()) Ally.Picked=Me.Offers[(I-1)%Me.Offers.Num()];
    }
    if (Paused) Go(TEXT("pause"),TEXT("resume"));
    else if (Terms) Go(TEXT("choice"),TEXT("oath ")+D.OathOffers[0].ToString());
    else Go(TEXT("boon"),TEXT("boon ")+Me.Offers[Personal?1:0].ToString());
    return true;
}

void FVigilMenus::Offers()
{
    const auto& D=Frame();
    const FVigilBody* Me=D.Local();
    if (!Me) return;
    const bool Boon=Page==TEXT("boon");
    const FName Picked=Me->Picked.IsNone()?SentBoon:Me->Picked;
    const auto& List=Boon?Me->Offers:D.OathOffers;
    const int32 Seconds=FMath::DivideAndRoundUp(FMath::Max(0,D.Until-D.Tick),Vigil::Rate);
    if (Boon) { Fit(TEXT("choice"),Screen); Fade(.54f); }
    else
    {
        // Ring and lamp remain visible in the physical nave above the cards.
        Image(TEXT("g_wash"),{Screen.X,Screen.Y,Screen.W,339-Screen.Y},Ink(0x0B0708,.67f));
        Image(TEXT("g_wash"),{Screen.X,268,Screen.W,Screen.B()-268},Ink(0x0B0708,.94f),{0,1,1,-1});
    }
    Fill({62,26,1796,75},Ink(0x100B09,.87f));
    Caps(FString(D.Original?TEXT("Original   ·   Watch "):TEXT("Watch "))+Roman(D.Watch)+TEXT(" cleared"),98,64,502,Left,Leaf,19);
    Money(Me->Tesserae,953,64,41);
    Label(Mult(D.RewardNow),986,64,24,Leaf,Strong);
    if (D.Until>0) Caps(Number(Seconds)+TEXT(" s remaining"),1815,64,453,Right,Seconds<=5?Rose:Leaf,19);
    else Caps(Human(D.State)+TEXT("    ·    ")+Human(D.Difficulty),1815,64,453,Right,Leaf,19);
    if (Boon)
    {
        if (List.IsEmpty())
        {
            bool Full=Me->Boons.Num()>=AllBoons;
            if (!Full)
            {
                Full=true;
                for (const auto& Chord:Chords) if (InChord(*Me,Chord.Group)<ChordSize) { Full=false; break; }
            }
            Banner(Full?TEXT("Every chord has awakened"):TEXT("The company is choosing"),443,54);
            Label(TEXT("Your party will gather at the lamp shortly."),960,519,27,Paper,Read,Mid,1280);
            if (Full)
            {
                for (int32 I=0;I<int32(UE_ARRAY_COUNT(Chords));++I)
                {
                    const float X=960.f+(I-2)*206.f;
                    Badge(Chords[I].Icon,X,639,54);
                    Label(Chords[I].Title,X,736,26,Leaf,Name,Mid,196);
                }
            }
        }
        else
        {
            Banner(TEXT("Choose a blessing"),168,58);
            Label(D.Oaths.Contains(TEXT("narrow_choice"))?TEXT("Narrow Choice offers two blessings. Collect three of one material to awaken its chord."):
                TEXT("A blessing lasts for the night. Collect three of one material to awaken its chord."),960,232,24,Paper,Read,Mid,1410);
        }
    }
    else
    {
        const Box Ring{119,431,436,487};
        const bool Active=Hit(TEXT("ring"),Ring);
        Panel(Ring,TEXT("f_boon"),Ink(0x101B1B));
        if (Active) Highlight(Ring,true);
        Caps(TEXT("1    The semantron"),Ring.CX(),488,366,Mid);
        Badge(TEXT("i_ring"),Ring.CX(),577,59);
        Label(D.Watch>=9?TEXT("Ring out at dawn"):TEXT("Ring out"),Ring.CX(),688,48,Paper,Name,Mid,350);
        Money(Me->Tesserae,Ring.CX(),760,38,Mid);
        Paragraph(D.Watch%3==0?TEXT("Includes the 20% boss bonus. You give it up if you stay."):TEXT("Keep your haul and return to the narthex."),
            {Ring.X+37,803,362,80},22,Parchment,Mid);
    }
    const int32 Count=FMath::Min(3,List.Num());
    const float W=Boon?(Count==2?484:414):388,Gap=30,Middle=Boon?960:1213;
    const FName Signature=Boon && !D.Original?VigilDeck::Signature(Me->Kind):NAME_None;
    const float Start=Middle-(W*Count+Gap*FMath::Max(0,Count-1))/2;
    if (!Boon && Count>0)
    {
        // Keep this heading below the full lamp, including its bronze foot.
        // The two choices now share a top and a bottom edge.
        // Keep the forecast and risk together even when only a single oath
        // remains. The lower strip stays free for the purse and vote clock.
        const Box Band{601,431,1224,70};
        Fill(Band,Ink(0x100B08,.91f));
        const Color Risk=Account().Settings.bColourBlind?Gold:Rose;
        Label(D.Watch>=9?TEXT("Stay past dawn"):TEXT("Light another lamp"),795,Band.CY(),32,Lit,Name,Mid,350);
        Line(989,Band.Y+13,989,Band.B()-13,Alpha(Bronze,.81f),1);
        Label(TEXT("Your haul after Watch ")+Roman(D.Watch+1)+TEXT(", before new finds"),
            1411,450,22,Paper,Read,Mid,766);
        Label(TEXT("Fall and lose ")+Number(Me->Tesserae)+TEXT(" tesserae."),1411,481,21,Risk,Strong,Mid,766);
    }
    for (int32 I=0;I<Count;++I)
    {
        const FName Id=List[I];
        const FOffer* O=FindOffer(Id);
        const Box R{Start+I*(W+Gap),Boon?286.f:510.f,W,Boon?632.f:408.f};
        const bool Voted=Boon ? Picked==Id : Me->Vote==Id;
        const FString Command=FString(Boon?TEXT("boon "):TEXT("oath "))+Id.ToString();
        const bool Active=Hit(Command,R,!Boon || Picked.IsNone());
        Panel(R,Boon?TEXT("f_boon"):TEXT("f_oath"),Ink(Boon?0x0F1A1B:0x211313),.97f,27);
        if (Active) Highlight(R,true);
        const float Top=R.Y+(Boon?47:33);
        const bool Personal=Boon && Id==Signature;
        const FString Identity=Number(I+(Boon?1:2))+TEXT("    ")+(O?FString(O->Group):FString(TEXT("Vigil")));
        if (Personal) Caps(Identity+TEXT("    ·    Signature"),R.CX(),Top,W-102,Mid,Lit,17,1.6f);
        else Caps(Identity,R.CX(),Top,W-70,Mid);
        Badge(TEXT("m_")+Id.ToString(),R.CX(),R.Y+(Boon?172:105),Boon?89:49);
        if (Personal) Badge(Seal(Me->Kind),R.CX()+68,R.Y+233,26);
        Label(O?FString(O->Title):Human(Id),R.CX(),R.Y+(Boon?310:181),Boon?36:34,Paper,Name,Mid,W-52);
        Paragraph(O?FString(OfferEffect(*O,D.Original)):FString(),{R.X+30,R.Y+(Boon?349.f:208.f),W-60,Boon?100.f:65.f},22,Parchment,Mid);
        if (Boon && O)
        {
            const FString Group=O->Group;
            const int32 Owned=FMath::Clamp(InChord(*Me,Group)+(Me->Boons.Contains(Id)?0:1),1,ChordSize);
            Rule(R.X+44,R.Y+470,W-88,.71f);
            const FChordText& Chord=ChordFor(Group);
            const FString CountText=Me->Boons.Contains(Id)?TEXT("   ·   "):TEXT("   ·   With this, ");
            Caps(FString(Chord.Title)+CountText+Number(Owned)+TEXT(" / 3"),R.CX(),R.Y+507,W-61,Mid,Owned==ChordSize?Lit:Gold,16,1.1f);
            for (int32 J=0;J<ChordSize;++J) Gem(R.CX()+(J-1)*22,R.Y+536,7,J<Owned?Gold:Bronze);
            Paragraph(ChordEffect(Chord,D.State,D.Original),{R.X+35,R.Y+551,W-70,57},19,Parchment,Mid);
        }
        else if (O)
        {
            const int32 Total=After(D,*Me,*O);
            const int32 ChangeInHaul=Total-Me->Tesserae;
            const bool Contrast=Account().Settings.bColourBlind;
            const Color DeltaInk=ChangeInHaul<0?(Contrast?Gold:Rose):ChangeInHaul>0?(Contrast?Lapis:Jade):Parchment;
            Rule(R.X+45,R.Y+283,W-90,.74f);
            Money(Total,R.CX(),R.Y+311,29,Mid);
            const FString Delta=ChangeInHaul==0?FString(TEXT("No change")):
                FString::Printf(TEXT("%+d tesserae"),ChangeInHaul);
            Label(Delta,R.CX(),R.Y+346,21,DeltaInk,Strong,Mid,W-60);
            Caps(FString::Printf(TEXT("Oath bonus +%d%%"),O->Bonus),R.CX(),R.Y+378,W-65,Mid,Leaf,16,1.1f);
        }
        if (Voted) { Badge(TEXT("i_check"),R.R()-43,Top,17); }
    }
    if (D.Online)
    {
        FString CompanyText;
        for (const FVigilBody& B:D.Bodies) if (B.IsHero() && !B.Out)
        {
            if (!CompanyText.IsEmpty()) CompanyText+=TEXT("         ");
            CompanyText+=(B.Id==D.LocalId?FString(TEXT("You")):B.Name)+TEXT("   ·   ");
            CompanyText+=B.RungOut?TEXT("Rang out"):Boon?(B.Picked.IsNone()?TEXT("Choosing"):TEXT("Ready")):B.Vote.IsNone()?FString(TEXT("Choosing")):Human(B.Vote);
        }
        Label(CompanyText,960,951,21,Leaf,Strong,Mid,1550,0,true);
    }
    Fill({63,985,1794,69},Ink(0x100B09,.9f));
    if (Boon)
    {
        const TCHAR* Hint=!Picked.IsNone() || List.IsEmpty()?TEXT("Blessings last for this night."):
            List.Contains(Signature)?TEXT("The seal marks your signature blessing."):TEXT("Choose one blessing.");
        Label(Hint,98,1019,22,Parchment,Read,Left,490);
    }
    else if (Me->Drops.Num())
    {
        const bool CanSwitch=Me->Purse.IsNone() || Me->Drops.ContainsByPredicate([Me](FName Drop){return Drop!=Me->Purse;});
        const FString Kept=Me->Purse.IsNone()?FString(TEXT("Choose an item")):ShortName(Profile,Me->Purse);
        if (CanSwitch)
        {
            Button(TEXT("purse"),Prompt(TEXT("P    Purse    "),TEXT("Y    Purse    "))+Kept+TEXT("    ›"),{78,993,502,53},Quiet,true,23);
        }
        else
        {
            Badge(TEXT("i_purse"),115,1019,17);
            Label(TEXT("Purse    ")+Kept,145,1019,22,Parchment,Read,Left,443);
        }
    }
    if (D.Until>0) Label(Deadline(*Me),947,1019,21,Leaf,Read,Mid,673);
    else if (!Boon && !Me->Purse.IsNone()) Label(TEXT("Your purse protects one item if you fall."),947,1019,21,Leaf,Read,Mid,673);
    Label(D.Online && Boon && (!Picked.IsNone() || List.IsEmpty())?FString(TEXT("Waiting for your party…")):Prompt(TEXT("Arrows   Browse     Enter   Select"),TEXT("D-pad   Browse     A   Select")),
        1826,1019,21,Leaf,Strong,Right,540);
}

void FVigilMenus::Results()
{
    const bool Tableau=DawnShot();
    if (Tableau && Frame().DawnSeconds<5.f)
    {
        bShowingDawn=true;
        if (Frame().Keeper && Account().Settings.bCaptions)
        {
            const Box Note{1164,979,397,57};
            Fill(Note,Ink(0x110D09,.82f));
            Badge(TEXT("i_lamp"),Note.X+31,Note.CY(),19);
            Label(TEXT("The voices return"),Note.X+63,Note.CY(),24,Lapis,Strong,Left,Note.W-78);
        }
        const Box Chip{1585,979,273,57};
        const bool Hot=Hit(TEXT("skipdawn"),Chip);
        Fill(Chip,Ink(0x110D09,Hot?.83f:.73f));
        Line(Chip.X+10,Chip.B()-2,Chip.R()-10,Chip.B()-2,Alpha(Bronze,.79f),1.5f);
        Keycap(bMouse?FString(TEXT("LMB")):Prompt(TEXT("Enter"),TEXT("A")),{Chip.X+16,Chip.Y+10,86,37});
        Label(TEXT("Skip"),Chip.X+178,Chip.CY(),25,Hot?Lit:Paper,Strong,Mid,134);
        return;
    }
    if (bShowingDawn)
    {
        // A skip may settle the camera in the same frame. Only a new
        // press after this transition can dismiss the reward summary.
        bShowingDawn=false;
        Focus=Default=TEXT("return");
        GuardSelection();
    }
    const FVigilNightResult& R=Account().Last;
    const auto& D=Frame();
    const auto* Me=D.Local();
    // A companion may play on for several Watches after our own settlement.
    // Never substitute the party's final outcome for the local receipt.
    const auto Recap=RecapFor(D,R);
    const int32 Watch=Recap.Watch;
    const bool Recorded=Recap.Recorded;
    const bool Fell=Recap.Outcome==TEXT("fell");
    const bool Dawn=Recap.Outcome==TEXT("dawn");
    const bool WatchOn=CanWatch();
    const FName Killer=Recorded?R.Killer:Me?Me->Killer:NAME_None;
    const int32 Reward=Recorded?(Fell?R.Lost:R.Banked):Me?(Fell?Me->Tesserae:Me->Banked):0;
    const int32 Experience=Recorded?R.XP:Me?Me->Experience:0;
    const int32 Before=Recorded?R.PreviousLevel:Fighter().Level;
    const int32 Level=Fighter().Level;
    const int32 Earned=FMath::Max(0,Level/2-Before/2);
    const FString Progress=Before==Level?Number(Level):Number(Before)+TEXT(" → ")+Number(Level);
    const float Fraction=Level>=20?1.f:float(Fighter().XP)/FMath::Max(1,Account().XPNeeded());
    TArray<FName> Loot;
    if (Recorded) Loot=R.Drops;
    else if (Me) Loot=Me->Drops;
    const int32 Pages=FMath::Max(1,(Loot.Num()+2)/3);
    Index=FMath::Clamp(Index,0,Pages-1);
    const int32 N=FMath::Min(3,Loot.Num()-Index*3);
    const FName Purse=Recorded?R.Purse:Me?Me->Purse:NAME_None;
    // One protected copy comes first. Repeated drops stay separate, even
    // when the same item appears on both sides of a page break.
    const bool Kept=Fell && !Purse.IsNone() && Loot.RemoveSingle(Purse)>0;
    if (Kept) Loot.Insert(Purse,0);
    const int32 Lost=Fell?Loot.Num()-int32(Kept):0;
    const bool Sunrise=Tableau && Dawn && !WatchOn;
    const Box Card=Sunrise?Box{1100,90,760,900}:Box{432,50,1056,980};
    const float L=Card.X+(Sunrise?54.f:103.f),MidX=Card.CX(),W=2*(MidX-L);
    if (Sunrise) Panel(Card,TEXT("f_boon"),Ink(0x120E0E),.96f,30);
    else { Fade(.66f); Panel(Card); }
    const FString Identity=FString(D.Original?TEXT("Original   ·   Watch "):TEXT("Watch "))+Roman(Watch)+TEXT("    ·    ")+Fighter().Name;
    Caps(Identity,MidX,Sunrise?140:107,W,Mid,Leaf,18,2.1f);
    const bool ShowKiller=Fell && !Killer.IsNone();
    Label(Fell?TEXT("You fell"):Dawn?TEXT("Dawn"):TEXT("The bell sounds"),
        MidX,Sunrise?199:ShowKiller?172:184,Sunrise?64:68,Paper,Name,Mid,W);
    if (ShowKiller) Label(TEXT("Felled by ")+Human(Killer),MidX,234,24,Parchment,Quote,Mid,W);
    Rule(L,Sunrise?245:267,W,.85f);
    const float BankY=Sunrise?288.f:309.f,LevelY=Sunrise?343.f:362.f;
    Money(Reward,MidX-18,BankY,41,Right,Fell?Rose:Lit);
    Caps(Fell?TEXT("Lost"):TEXT("Banked"),MidX+18,BankY,249,Left,Fell?Rose:Gold,19);
    Label(TEXT("Level ")+Progress,L,LevelY,23,Leaf,Strong,Left,187);
    if (Earned)
    {
        Badge(TEXT("i_mosaic"),MidX-104,LevelY,16);
        Label(TEXT("+")+Number(Earned)+(Earned==1?TEXT(" mosaic tile"):TEXT(" mosaic tiles")),
            MidX-80,LevelY,21,Jade,Strong,Left,202);
    }
    Label(TEXT("+")+Number(Experience)+TEXT(" XP"),L+W,LevelY,23,Leaf,Strong,Right,186);
    Bar({L,LevelY+22,W,9},Fraction,Gold);

    const float HeaderY=Sunrise?412.f:435.f;
    if (N>0)
    {
        FString Summary=Fell?(Kept?TEXT("One kept in your purse"):TEXT("No gear recovered")):TEXT("Recovered gear");
        if (Lost) Summary+=TEXT("   ·   ")+Number(Lost)+TEXT(" lost");
        if (Pages>1)
        {
            Summary+=TEXT("   ·   ")+Number(Index+1)+TEXT(" / ")+Number(Pages);
            if ((Index==0 && Focus==TEXT("prev")) || (Index==Pages-1 && Focus==TEXT("next")))
                Focus=Index==0?TEXT("next"):TEXT("prev");
            Button(TEXT("prev"),TEXT("‹"),{L,HeaderY-24,73,48},DefaultButton,Index>0);
            Button(TEXT("next"),TEXT("›"),{L+W-73,HeaderY-24,73,48},DefaultButton,Index+1<Pages);
        }
        Caps(Summary,MidX,HeaderY,Pages>1?W-169:W,Mid,Leaf,17,1.6f);
        // Use the Armoury renderer for all slots and ranks, including its
        // dedicated line for traits that would run into the stat deltas.
        constexpr float RowHeight=128.f;
        for (int32 I=0;I<N;++I)
        {
            const int32 At=Index*3+I;
            const float Y=HeaderY+34+(I+(3-N)*.5f)*RowHeight;
            const Box Row{L,Y,W-(Fell?111.f:0.f),RowHeight};
            if (const FVigilItem* Entry=Account().Definition(Loot[At])) Item(*Entry,nullptr,Row);
            else Label(Human(Loot[At]),Row.CX(),Row.CY(),25,Paper,Read,Mid,Row.W);
            if (Fell)
            {
                const bool Protected=Kept && At==0;
                Caps(Protected?TEXT("Kept"):TEXT("Lost"),L+W-44,Row.CY(),85,Mid,Protected?Jade:Rose,16);
            }
        }
    }
    else
    {
        Badge(TEXT("i_lamp"),MidX,HeaderY+155,61);
        Label(TEXT("No gear recovered"),MidX,HeaderY+263,28,Parchment,Quote,Mid,W);
    }
    const float ReturnY=Sunrise?858.f:888.f;
    if (WatchOn) Button(TEXT("watch"),TEXT("Watch on"),{L,ReturnY,293,76},Primary);
    const float Offset=WatchOn?313.f:0.f;
    Button(TEXT("return"),TEXT("Return to the narthex"),{L+Offset,ReturnY,W-Offset,76},
        WatchOn?DefaultButton:Primary,true,29);
}

