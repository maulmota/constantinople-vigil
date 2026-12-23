#include "VigilEconomy.h"

#include "VigilProfile.h"
#include "VigilProfile.Json.h"
#include "Misc/Paths.h"

namespace VigilEconomyPrivate
{
    struct FHeroRule
    {
        const TCHAR *Id, *Weapon, *Face, *Build, *Skin, *Hair, *Voice, *Dye;
    };

    constexpr FHeroRule Heroes[] =
    {
        {TEXT("martim"),      TEXT("weapon"), TEXT("Martim"),  TEXT("Stout"), TEXT("Olive"),  TEXT("Iron grey"),     TEXT("Gravel"), TEXT("Madder")},
        {TEXT("toxotes"),     TEXT("bow"),    TEXT("Eudokia"), TEXT("Lean"),  TEXT("Olive"),  TEXT("Red headcloth"), TEXT("Clear"),  TEXT("Indigo")},
        {TEXT("kandelaptes"), TEXT("staff"),  TEXT("Thekla"),  TEXT("Stout"), TEXT("Bronze"), TEXT("Silver braid"),  TEXT("Low"),    TEXT("Ochre")},
        {TEXT("varangian"),   TEXT("axe"),    TEXT("Ragna"),   TEXT("Tall"),  TEXT("Ivory"),  TEXT("Auburn"),        TEXT("Low"),    TEXT("Madder")},
        {TEXT("spatharios"),  TEXT("sabre"),  TEXT("Niketas"), TEXT("Lean"),  TEXT("Olive"),  TEXT("Black"),         TEXT("Clear"),  TEXT("Indigo")},
        {TEXT("melodos"),     TEXT("mace"),   TEXT("Irene"),   TEXT("Lean"),  TEXT("Umber"),  TEXT("Black"),         TEXT("Clear"),  TEXT("Tyrian")},
        {TEXT("alchemist"),   TEXT("siphon"), TEXT("Yusuf"),   TEXT("Tall"),  TEXT("Bronze"), TEXT("Shaved"),        TEXT("Low"),    TEXT("Pine")}
    };
    constexpr const TCHAR* Slots[] = {TEXT("weapon"), TEXT("head"), TEXT("body"), TEXT("hands"), TEXT("feet"), TEXT("charm")};
    constexpr const TCHAR* Grades[] = {TEXT("Plain"), TEXT("Worked"), TEXT("Gilded"), TEXT("Imperial")};
    // A refit changes the weapon's rule ID. The hero and its default kit stay the same.
    struct FRefitRule { const TCHAR *Hero, *Prefix; };
    constexpr FRefitRule Refits[] =
    {
        {TEXT("martim"), TEXT("mattock")},
        {TEXT("toxotes"), TEXT("crossbow")},
        {TEXT("kandelaptes"), TEXT("codex")}
    };
    constexpr const TCHAR* Silks[] = {TEXT("Indigo"), TEXT("Tyrian"), TEXT("Peacock")};
    constexpr const TCHAR* LookKeys[] = {TEXT("face"), TEXT("build"), TEXT("skin"), TEXT("hair"), TEXT("voice"), TEXT("dye")};
    constexpr int32 MaxLevel = 20;

    const FHeroRule* HeroFor(FName Hero)
    {
        for (const FHeroRule& Rule : Heroes) if (Hero == Rule.Id) return &Rule;
        return nullptr;
    }

    const TCHAR* RefitFor(FName Hero)
    {
        for (const FRefitRule& Rule : Refits) if (Hero == Rule.Hero) return Rule.Prefix;
        return nullptr;
    }

    int32 SlotIndex(FName Slot)
    {
        for (int32 I = 0; I < int32(UE_ARRAY_COUNT(Slots)); ++I) if (Slot == Slots[I]) return I;
        return INDEX_NONE;
    }

    int32 LevelCost(int32 Level)
    {
        // First-build night.json. Round each threshold independently.
        return FMath::RoundToInt32(600.0 * FMath::Pow(1.22, double(Level - 1)));
    }

    bool IsPlainText(const FString& Value, int32 Limit)
    {
        if (Value.IsEmpty() || Value.Len() > Limit || Value != Value.TrimStartAndEnd()) return false;
        for (const TCHAR Ch : Value)
            if (Ch < 32 || (Ch >= 127 && Ch <= 159) || (Ch >= 0x2028 && Ch <= 0x202e)
                || (Ch >= 0x2066 && Ch <= 0x2069)) return false;
        return true;
    }

    bool ParseIndex(const FString& Arg, int32& Out)
    {
        if (Arg.IsEmpty() || Arg.Len() > 10) return false;
        int64 Value = 0;
        for (const TCHAR Ch : Arg)
        {
            if (Ch < '0' || Ch > '9') return false;
            Value = Value * 10 + (Ch - '0');
        }
        if (Value > MAX_int32) return false;
        Out = int32(Value);
        return true;
    }

    TMap<FName, FString> DefaultLook(const FHeroRule& Rule)
    {
        return {{TEXT("face"), Rule.Face}, {TEXT("build"), Rule.Build}, {TEXT("skin"), Rule.Skin},
                {TEXT("hair"), Rule.Hair}, {TEXT("voice"), Rule.Voice}, {TEXT("dye"), Rule.Dye}};
    }

    TArray<FString> Options(const FHeroRule& Rule, FName Key)
    {
        if (Key == TEXT("face")) return {Rule.Face, TEXT("Aquiline"), TEXT("Broad")};
        if (Key == TEXT("build")) return {TEXT("Stout"), TEXT("Lean"), TEXT("Tall")};
        if (Key == TEXT("skin")) return {TEXT("Olive"), TEXT("Umber"), TEXT("Ivory"), TEXT("Bronze")};
        if (Key == TEXT("hair")) return {TEXT("Iron grey"), TEXT("Black"), TEXT("Auburn"), TEXT("Shaved"), TEXT("Red headcloth"), TEXT("Silver braid")};
        if (Key == TEXT("voice")) return {TEXT("Gravel"), TEXT("Clear"), TEXT("Low")};
        if (Key == TEXT("dye")) return {TEXT("Madder"), TEXT("Ochre"), TEXT("Pine"), Silks[0], Silks[1], Silks[2]};
        return {};
    }

    bool ReadItem(const VigilProfileJson::FObject& Obj, FVigilItem& Item)
    {
        using namespace VigilProfileJson;
        static const TMap<FName, FString> Traits = {
            {TEXT("stagger"), TEXT("+5% stagger")}, {TEXT("guard"), TEXT("-5% guard cost")},
            {TEXT("health"), TEXT("+5% health")}, {TEXT("damage"), TEXT("+5% damage")},
            {TEXT("dodge"), TEXT("-5% dodge cost")}, {TEXT("skill"), TEXT("+5% skill damage")},
            {TEXT("execution"), TEXT("+25% execution damage")}, {TEXT("perfect"), TEXT("+20% perfect window")},
            {TEXT("stamina"), TEXT("+15% stamina")}, {TEXT("critical"), TEXT("+8% critical chance")},
            {TEXT("evasion"), TEXT("-20% dodge cost")}, {TEXT("devotion"), TEXT("+25% fervour gain")}
        };
        if (!Name(Obj, TEXT("id"), Item.Id) || !String(Obj, TEXT("name"), Item.Name) || Item.Name.IsEmpty()
            || !Name(Obj, TEXT("slot"), Item.Slot) || SlotIndex(Item.Slot) == INDEX_NONE
            || !Whole(Obj, TEXT("price"), Item.Price) || Item.Price <= 0
            || !String(Obj, TEXT("grade"), Item.Grade)) return false;
        if (Obj->HasField(TEXT("hero")) && !Name(Obj, TEXT("hero"), Item.Hero)) return false;
        const bool bWeapon = Item.Slot == TEXT("weapon");
        if (bWeapon ? !HeroFor(Item.Hero) : !Item.Hero.IsNone()) return false;
        if (Obj->HasField(TEXT("weaponSet")) && (!bWeapon || !Name(Obj, TEXT("weaponSet"), Item.WeaponSet))) return false;
        Item.Tier = 0;
        for (int32 I = 0; I < int32(UE_ARRAY_COUNT(Grades)); ++I) if (Item.Grade == Grades[I]) Item.Tier = I + 1;
        if (Item.Tier == 0) return false;
        const FName Expected = bWeapon ? FVigilProfile::WeaponId(Item.Hero, Item.Tier - 1, Item.WeaponSet)
            : FName(*(Item.Slot.ToString() + FString::FromInt(Item.Tier - 1)));
        if (Item.Id != Expected) return false;

        if (Obj->HasField(TEXT("trait")))
        {
            if (!Name(Obj, TEXT("trait"), Item.Trait) || !Traits.Contains(Item.Trait)) return false;
            Item.TraitText = Traits.FindChecked(Item.Trait);
        }
        if ((Item.Tier < 3) != Item.Trait.IsNone()) return false;
        const FObject Stats = Object(Obj->TryGetField(TEXT("stats")));
        if (!Stats || Stats->Values.Num() != (Item.Tier == 1 ? 1 : 2)) return false;
        for (const auto& Stat : Stats->Values)
        {
            if (Stat.Key.Len() > 12) return false;
            const FName Key(*Stat.Key);
            int32 Value = 0;
            if ((Key != TEXT("might") && Key != TEXT("vigour") && Key != TEXT("fervour") && Key != TEXT("grace"))
                || !Whole(Stat.Value, Value) || Value < 1 || Value > 99 || Item.Stats.Contains(Key)) return false;
            // The original first stat is always the stronger one. Record it
            // explicitly so map iteration or JSON key ordering cannot change upgrades.
            if (Value > Item.Stats.FindRef(Item.Primary)) Item.Primary = Key;
            Item.Stats.Add(Key, Value);
        }
        return true;
    }

    bool ReadPaths(const VigilProfileJson::FArray* Paths, TArray<FVigilTalentPath>& Out, TSet<FName>& Seen)
    {
        using namespace VigilProfileJson;
        if (!Paths || Paths->Num() != 3) return false;
        for (const FValue& Entry : *Paths)
        {
            const FObject Obj = Object(Entry);
            const FArray* Tiles = Array(Obj, TEXT("tiles"));
            FVigilTalentPath& Path = Out.AddDefaulted_GetRef();
            if (!Tiles || Tiles->Num() != 5 || !String(Obj, TEXT("name"), Path.Name) || Path.Name.IsEmpty()) return false;
            for (const FValue& Value : *Tiles)
            {
                const FObject Tile = Object(Value);
                FVigilTalent& Talent = Path.Tiles.AddDefaulted_GetRef();
                if (!Name(Tile, TEXT("id"), Talent.Id) || Seen.Contains(Talent.Id)
                    || !String(Tile, TEXT("label"), Talent.Label) || Talent.Label.IsEmpty()
                    || (Tile->HasField(TEXT("text")) && !String(Tile, TEXT("text"), Talent.Text))) return false;
                Seen.Add(Talent.Id);
            }
        }
        return true;
    }
}

using namespace VigilEconomyPrivate;

bool FVigilProfile::LoadRules()
{
    using namespace VigilProfileJson;
    const FString Root = FPaths::ProjectContentDir() / TEXT("Rules");
    FArray Catalog, Alternatives;
    FObject Original, More;
    constexpr int32 BaseItemCount = UE_ARRAY_COUNT(Grades) * (UE_ARRAY_COUNT(Heroes) + UE_ARRAY_COUNT(Slots) - 1);
    constexpr int32 RefitCount = UE_ARRAY_COUNT(Grades) * UE_ARRAY_COUNT(Refits);
    if (!Read(Root / TEXT("items.json"), Catalog) || Catalog.Num() != BaseItemCount
        || !Read(Root / TEXT("talents.json"), Original) || !Original
        || !Read(Root / TEXT("more_talents.json"), More) || !More)
        return Fail(TEXT("Could not read the gear and talent rules."));
    if (!Read(Root / TEXT("refits.json"), Alternatives) || Alternatives.Num() != RefitCount)
        return Fail(TEXT("Could not read the weapon refit rules."));

    TArray<FVigilItem> NewItems;
    NewItems.Reserve(BaseItemCount + RefitCount);
    TMap<FName, TArray<FVigilTalentPath>> NewTalents;
    TSet<FName> Seen;
    for (const FValue& Entry : Catalog)
    {
        FVigilItem& Item = NewItems.AddDefaulted_GetRef();
        if (!ReadItem(Object(Entry), Item) || !Item.WeaponSet.IsNone() || Seen.Contains(Item.Id))
            return Fail(FString::Printf(TEXT("Invalid item at row %d."), NewItems.Num()));
        Seen.Add(Item.Id);
    }
    // A free swap must never change a primary attribute, upgrade, trait or sale price.
    for (const FValue& Entry : Alternatives)
    {
        FVigilItem& Item = NewItems.AddDefaulted_GetRef();
        if (!ReadItem(Object(Entry), Item) || Item.WeaponSet.IsNone() || Seen.Contains(Item.Id))
            return Fail(FString::Printf(TEXT("Invalid refit at row %d."), NewItems.Num() - BaseItemCount));
        const FName BaseId = WeaponId(Item.Hero, Item.Tier - 1);
        const FVigilItem* Base = NewItems.FindByPredicate([BaseId](const FVigilItem& D) { return D.Id == BaseId; });
        if (!Base || Base->Price != Item.Price || Base->Trait != Item.Trait || Base->Primary != Item.Primary
            || !Base->Stats.OrderIndependentCompareEqual(Item.Stats))
            return Fail(FString::Printf(TEXT("Refit does not match %s."), *BaseId.ToString()));
        Seen.Add(Item.Id);
    }
    Seen.Reset();
    for (const FHeroRule& Rule : Heroes)
    {
        const FName Hero(Rule.Id);
        const TCHAR* ClassId = Hero == TEXT("martim") ? TEXT("kontaratos") : Rule.Id;
        const FArray* Paths = Array(Original, ClassId);
        if (!Paths) Paths = Array(More, ClassId);
        if (!ReadPaths(Paths, NewTalents.Add(Hero), Seen))
            return Fail(FString::Printf(TEXT("Invalid talent paths for %s."), ClassId));
    }
    Items = MoveTemp(NewItems);
    Talents = MoveTemp(NewTalents);
    return true;
}

FName FVigilProfile::WeaponId(FName Hero, int32 Grade, FName WeaponSet)
{
    const FHeroRule* Rule = HeroFor(Hero);
    if (!Rule || Grade < 0 || Grade >= int32(UE_ARRAY_COUNT(Grades))) return NAME_None;
    const TCHAR* Prefix = WeaponSet.IsNone() ? Rule->Weapon : RefitFor(Hero);
    if (!Prefix || (!WeaponSet.IsNone() && WeaponSet != Prefix)) return NAME_None;
    return FName(*(FString(Prefix) + FString::FromInt(Grade)));
}

const FVigilItem* FVigilProfile::Definition(FName Id) const
{
    return Items.FindByPredicate([Id](const FVigilItem& D) { return D.Id == Id; });
}

const TArray<FVigilTalentPath>& FVigilProfile::PathsFor(FName Hero) const
{
    static const TArray<FVigilTalentPath> Empty;
    const TArray<FVigilTalentPath>* Paths = Talents.Find(Hero);
    return Paths ? *Paths : Empty;
}

TArray<FString> FVigilProfile::LooksFor(FName Key) const
{
    const FHeroRule* Rule = HeroFor(Current().Hero);
    if (Rule && Key == TEXT("dye"))
    {
        // A class may wear its starting silk without buying it for everyone.
        TArray<FString> Choices = Dyes;
        Choices.AddUnique(Rule->Dye);
        return Choices;
    }
    return Rule ? Options(*Rule, Key) : TArray<FString>();
}

FVigilStock FVigilProfile::Stock() const
{
    const int32 Nights = Receipts.Num();
    return {FName(*FString::Printf(TEXT("charm%d"), Nights % 4)), Silks[Nights % 3], 45};
}

int32 FVigilProfile::XPNeeded() const
{
    return LevelCost(Current().Level);
}

int32 FVigilProfile::SellPrice(const FVigilGear& Gear) const
{
    const FVigilItem* D = Definition(Gear.Id);
    return D ? D->Price / 2 + Gear.Rank * 8 : 0;
}

TMap<FName, int32> FVigilProfile::ItemStats(const FVigilGear& Gear) const
{
    const FVigilItem* D = Definition(Gear.Id);
    if (!D) return {};
    TMap<FName, int32> Stats = D->Stats;
    Stats.FindChecked(D->Primary) += Gear.Rank;
    return Stats;
}

static TMap<FName, int32> CollectGear(const FVigilProfile& Profile, const FVigilFighter& Fighter, FVigilBuild* Build)
{
    TMap<FName, int32> Totals = {{TEXT("might"), 0}, {TEXT("vigour"), 0}, {TEXT("fervour"), 0}, {TEXT("grace"), 0}};
    for (int32 I = 0; I < int32(UE_ARRAY_COUNT(Slots)); ++I)
    {
        const int32 UID = Fighter.Equipped.FindRef(Slots[I]);
        const FVigilGear* Gear = UID ? Fighter.FindGear(UID) : nullptr;
        const FVigilItem* D = Gear ? Profile.Definition(Gear->Id) : nullptr;
        if (!D || D->Slot != Slots[I] || (!D->Hero.IsNone() && D->Hero != Fighter.Hero)) continue;
        for (const auto& Stat : D->Stats) Totals.FindChecked(Stat.Key) += Stat.Value;
        Totals.FindChecked(D->Primary) += Gear->Rank;
        if (Build)
        {
            if (D->Slot == TEXT("weapon")) Build->WeaponSet = D->WeaponSet;
            if (!D->Trait.IsNone()) Build->Perks.Add(D->Trait);
            Build->Gear |= (D->Tier - 1) << (2 * I);
        }
    }
    return Totals;
}

TMap<FName, int32> FVigilProfile::Attributes(const FVigilFighter& Fighter) const
{
    return CollectGear(*this, Fighter, nullptr);
}

FVigilBuild FVigilProfile::ComputeStats(const FVigilFighter& Fighter) const
{
    FVigilBuild Build;
    Build.Hero = Fighter.Hero;
    Build.Look = Fighter.Look;
    const auto Stats = CollectGear(*this, Fighter, &Build);
    Build.Tier = 1 + (Build.Gear & 3);

    const auto& Paths = PathsFor(Fighter.Hero);
    for (int32 Path = 0; Path < Paths.Num() && Fighter.Tiles.IsValidIndex(Path); ++Path)
    {
        const auto& Tiles = Paths[Path].Tiles;
        for (int32 I = 0; I < Fighter.Tiles[Path] && Tiles.IsValidIndex(I); ++I) Build.Talents.Add(Tiles[I].Id);
    }

    const auto Bonus = [&Build](FName Trait, float Value = .05f) { return Build.Perks.Contains(Trait) ? Value : 0.f; };
    const float Might = Stats.FindRef(TEXT("might")) * .01f;
    const float Vigour = Stats.FindRef(TEXT("vigour")) * .01f;
    const float Fervour = Stats.FindRef(TEXT("fervour")) * .01f;
    const float Grace = Stats.FindRef(TEXT("grace")) * .01f;
    Build.Damage = 1.f + Might + Bonus(TEXT("damage"));
    Build.Stagger = 1.f + Might + Bonus(TEXT("stagger"));
    Build.Health = 1.f + Vigour + Bonus(TEXT("health"));
    Build.Stamina = 1.f + Vigour + Bonus(TEXT("stamina"), .15f);
    Build.SkillDamage = 1.f + Fervour + Bonus(TEXT("skill"));
    Build.FervourGain = 1.f + Fervour + Bonus(TEXT("devotion"), .25f);
    Build.CritChance = .06f + Grace * .2f + Bonus(TEXT("critical"), .08f);
    Build.DodgeCost = 1.f - Grace * .5f - Bonus(TEXT("dodge")) - Bonus(TEXT("evasion"), .2f);
    Build.PerfectWindow = 1.f + Grace + Bonus(TEXT("perfect"), .2f);
    Build.Execution = 1.f + Bonus(TEXT("execution"), .25f);
    Build.GuardCost = (Build.Talents.Contains(TEXT("frugal_guard")) ? .8f : 1.f) * (1.f - Bonus(TEXT("guard")));
    return Build;
}

FVigilBuild FVigilProfile::StarterBuild(FName Hero)
{
    // Use the same fresh inventory and dyes as creation, without writing a save.
    FVigilProfile Temp;
    if (Hero != Temp.Current().Hero) Temp.CreateFighter(Hero, FString());
    return Temp.ComputeStats();
}

bool FVigilProfile::CreateFighter(FName Hero, const FString& Name)
{
    const FHeroRule* Rule = HeroFor(Hero);
    if (!Rule) return Fail(TEXT("Unknown fighter class."));
    if (Roster.Num() >= MaxRoster) return Fail(FString::Printf(TEXT("All %d roster places are full."), MaxRoster));
    if (NextId > MAX_int32 - 2) return Fail(TEXT("No more gear can be added."));
    const TCHAR* DefaultName = Hero == TEXT("martim") ? TEXT("Martim Anes") : Rule->Face;
    const FString Chosen = Name.IsEmpty() ? FString(DefaultName) : Name.TrimStartAndEnd();
    if (!IsPlainText(Chosen, 24)) return Fail(TEXT("Choose a name of 1 to 24 characters."));

    Active = Roster.AddDefaulted();
    FVigilFighter& Fighter = Roster[Active];
    Fighter.Hero = Hero;
    Fighter.Name = Chosen;
    Fighter.Look = DefaultLook(*Rule);
    Fighter.Equipped.Add(TEXT("weapon"), NextId);
    Fighter.Bag.Add(FVigilGear{NextId++, WeaponId(Hero, 0), 0, true});
    Fighter.Equipped.Add(TEXT("body"), NextId);
    Fighter.Bag.Add(FVigilGear{NextId++, TEXT("body0"), 0, true});
    // The browser shares Eudokia's starter silk, even for a renamed archer.
    // Spatharios and Melodos keep their own class-only starting colours.
    if (Hero == TEXT("toxotes")) Dyes.AddUnique(Rule->Dye);
    return true;
}

bool FVigilProfile::Buy(const FString& Arg)
{
    const FVigilStock Offer = Stock();
    if (Arg.Equals(Offer.Dye, ESearchCase::IgnoreCase))
    {
        if (Dyes.Contains(Offer.Dye)) return Fail(TEXT("You already own this dye."));
        if (Tesserae < Offer.DyePrice) return Fail(TEXT("Not enough tesserae."));
        Tesserae -= Offer.DyePrice;
        Dyes.Add(Offer.Dye);
        Message = Offer.Dye + TEXT(" is available at the mirror.");
        return true;
    }
    const FVigilItem* D = Definition(FName(*Arg));
    if (!D) return Fail(TEXT("This item is unavailable."));
    if (!CanWear(*D)) return Fail(TEXT("This weapon belongs to another class."));
    if (Tesserae < D->Price) return Fail(TEXT("Not enough tesserae."));
    if (NextId == MAX_int32) return Fail(TEXT("No more gear can be added."));
    Tesserae -= D->Price;
    Roster[Active].Bag.Add(FVigilGear{NextId++, D->Id});
    Message = D->Name + TEXT(" added to your pack.");
    return true;
}

bool FVigilProfile::ChangeGear(FName Action, int32 UID)
{
    FVigilFighter& Fighter = Roster[Active];
    const bool bTaking = Action == TEXT("take");
    TArray<FVigilGear>& Source = bTaking ? Stash : Fighter.Bag;
    const int32 Index = Source.IndexOfByPredicate([UID](const FVigilGear& G) { return G.UID == UID; });
    if (Index == INDEX_NONE) return Fail(TEXT("This piece has moved."));
    FVigilGear& Gear = Source[Index];
    const FVigilItem* D = Definition(Gear.Id);
    if (!D) return Fail(TEXT("Unknown gear."));
    const bool bWorn = Fighter.Equipped.FindRef(D->Slot) == UID;
    if (Action == TEXT("refit"))
    {
        const TCHAR* Alternate = RefitFor(Fighter.Hero);
        if (!Alternate) return Fail(TEXT("This class has no alternate weapon."));
        if (!bWorn || D->Slot != TEXT("weapon") || D->Hero != Fighter.Hero) return Fail(TEXT("Equip a weapon first."));
        const FName NextSet = D->WeaponSet.IsNone() ? FName(Alternate) : NAME_None;
        const FVigilItem* Other = Definition(WeaponId(Fighter.Hero, D->Tier - 1, NextSet));
        if (!Other) return Fail(TEXT("The matching weapon is unavailable."));
        // Builds track a particular UID. Every build using it follows the refit,
        // just as it follows an improvement. Other copies keep their own form.
        Gear.Id = Other->Id;
        Message = Other->Name + TEXT(" equipped.");
        return true;
    }
    if (Action == TEXT("equip"))
    {
        if (!CanWear(*D)) return Fail(TEXT("This weapon belongs to another class."));
        Fighter.Equipped.Add(D->Slot, UID);
        return true;
    }
    if (Action == TEXT("remove"))
    {
        if (!bWorn) return Fail(TEXT("This piece is not equipped."));
        Fighter.Equipped.Remove(D->Slot);
        return true;
    }
    if (Action == TEXT("improve"))
    {
        if (Gear.Rank >= 3) return Fail(TEXT("This piece is fully improved."));
        const int32 Cost = ImproveCost(Gear);
        if (Cost > Tesserae) return Fail(TEXT("Not enough tesserae."));
        Tesserae -= Cost;
        ++Gear.Rank;
        Message = FString::Printf(TEXT("%s +%d"), *D->Name, Gear.Rank);
        return true;
    }
    if (Gear.bBound) return Fail(TEXT("Bound gear stays with its fighter."));
    if (bWorn) return Fail(TEXT("Remove this piece first."));
    if (bTaking)
    {
        Fighter.Bag.Add(Gear);
    }
    else if (Action == TEXT("store"))
    {
        Stash.Add(Gear);
    }
    else if (Action == TEXT("sell"))
    {
        const int32 Price = SellPrice(Gear);
        if (Price > MAX_int32 - Tesserae) return Fail(TEXT("Your purse is full."));
        Tesserae += Price;
        Message = FString::Printf(TEXT("Sold %s for %d tesserae."), *D->Name, Price);
    }
    else return Fail(TEXT("Unknown gear action."));
    Source.RemoveAt(Index);
    return true;
}

bool FVigilProfile::CanLoad(int32 Index) const
{
    const FVigilFighter& Fighter = Current();
    return Fighter.Builds.IsValidIndex(Index) && Fighter.Builds[Index].bSaved
        && ValidEquipment(Fighter.Builds[Index], Fighter, NextId);
}

bool FVigilProfile::EditFighter(FName Action, const FString& Arg)
{
    FString Key, Value;
    if (!Arg.Split(TEXT(" "), &Key, &Value)) Key = Arg;
    Value.TrimStartAndEndInline();
    int32 Index = 0;
    if (Action == TEXT("hero") || Action == TEXT("create"))
    {
        const FName Hero(*Key);
        if (Action == TEXT("hero"))
        {
            if (!Value.IsEmpty()) return Fail(TEXT("Choose one class."));
            Index = Roster.IndexOfByPredicate([Hero](const FVigilFighter& F) { return F.Hero == Hero; });
            if (Index != INDEX_NONE)
            {
                Active = Index;
                return true;
            }
        }
        return CreateFighter(Hero, Value);
    }
    if (Action == TEXT("active"))
    {
        if (!ParseIndex(Arg, Index) || !Roster.IsValidIndex(Index)) return Fail(TEXT("Choose a saved fighter."));
        Active = Index;
        return true;
    }
    FVigilFighter& Fighter = Roster[Active];
    if (Action == TEXT("rename"))
    {
        if (!IsPlainText(Arg, 24)) return Fail(TEXT("Choose a name of 1 to 24 characters."));
        Fighter.Name = Arg;
        return true;
    }
    if (Action == TEXT("look") || Action == TEXT("dye"))
    {
        const FName Field = Action == TEXT("dye") ? FName(TEXT("dye")) : FName(*Key);
        const FString& Choice = Action == TEXT("dye") ? Arg : Value;
        for (const FString& Option : LooksFor(Field))
        {
            if (!Option.Equals(Choice, ESearchCase::IgnoreCase)) continue;
            Fighter.Look.Add(Field, Option);
            return true;
        }
        return Fail(TEXT("This choice is unavailable at the mirror."));
    }
    if (Action == TEXT("resetlook") && Arg.IsEmpty())
    {
        Fighter.Look = DefaultLook(*HeroFor(Fighter.Hero));
        return true;
    }
    if (Action == TEXT("buy")) return Buy(Arg);
    if (Action == TEXT("refit"))
    {
        if (!Arg.IsEmpty()) return Fail(TEXT("Refit takes no arguments."));
        const int32 UID = Fighter.Equipped.FindRef(TEXT("weapon"));
        if (!UID) return Fail(TEXT("Equip a weapon first."));
        return ChangeGear(Action, UID);
    }
    if (Action == TEXT("tile"))
    {
        int32 Tile = 0;
        const auto& Paths = PathsFor(Fighter.Hero);
        if (!ParseIndex(Key, Index) || !ParseIndex(Value, Tile) || !Paths.IsValidIndex(Index)
            || !Paths[Index].Tiles.IsValidIndex(Tile)) return Fail(TEXT("Choose a tile in the mosaic."));
        if (Fighter.Tiles[Index] != Tile) return Fail(TEXT("Lay each path in order."));
        if (Points() < 1) return Fail(TEXT("Earn a tile every second level."));
        ++Fighter.Tiles[Index];
        Message = Paths[Index].Tiles[Tile].Label;
        return true;
    }
    if (Action == TEXT("respec") && Arg.IsEmpty())
    {
        const int32 Cost = Fee();
        if (!Spent()) return Fail(TEXT("The mosaic is already empty."));
        if (Cost > Tesserae) return Fail(TEXT("Not enough tesserae."));
        Tesserae -= Cost;
        Fighter.Tiles = {0, 0, 0};
        Message = TEXT("Tiles returned.");
        return true;
    }
    if (!ParseIndex(Arg, Index)) return Fail(TEXT("Choose a valid piece or build."));
    if (Action == TEXT("save") || Action == TEXT("load"))
    {
        if (!Fighter.Builds.IsValidIndex(Index)) return Fail(TEXT("Choose a build slot."));
        FVigilLoadout& Snapshot = Fighter.Builds[Index];
        if (Action == TEXT("save"))
        {
            static_cast<FVigilEquipment&>(Snapshot) = Fighter;
            Snapshot.bSaved = true;
            Message = TEXT("Build saved.");
        }
        else
        {
            if (!Snapshot.bSaved) return Fail(TEXT("This build is empty."));
            if (!CanLoad(Index)) return Fail(TEXT("Bring every saved piece back to this pack first."));
            static_cast<FVigilEquipment&>(Fighter) = Snapshot;
            Message = TEXT("Build equipped.");
        }
        return true;
    }
    return ChangeGear(Action, Index);
}

bool FVigilProfile::ValidEquipment(const FVigilEquipment& Equipment, const FVigilFighter& Owner,
                                   int32 IdLimit, const TMap<int32, const FVigilGear*>* SnapshotInventory) const
{
    if (Equipment.Tiles.Num() != 3 || Equipment.Equipped.Num() > 6) return false;
    for (int32 Count : Equipment.Tiles) if (Count < 0 || Count > 5) return false;
    if (Equipment.Spent() > Owner.Level / 2) return false;

    TSet<int32> Seen;
    for (const auto& Piece : Equipment.Equipped)
    {
        if (SlotIndex(Piece.Key) == INDEX_NONE || Piece.Value <= 0 || Piece.Value >= IdLimit || Seen.Contains(Piece.Value)) return false;
        Seen.Add(Piece.Value);
        const FVigilGear* Gear = Owner.FindGear(Piece.Value);
        // A saved UID may have been sold or moved since the snapshot. If it
        // still exists, it must describe a piece the owner could have worn.
        // Actual equipment and requests to wear a build require it in the bag.
        if (!Gear && SnapshotInventory)
        {
            Gear = SnapshotInventory->FindRef(Piece.Value);
            if (!Gear) continue;
            if (Gear->bBound) return false;
        }
        const FVigilItem* D = Gear ? Definition(Gear->Id) : nullptr;
        if (!D || D->Slot != Piece.Key || (!D->Hero.IsNone() && D->Hero != Owner.Hero)) return false;
    }
    return true;
}

bool FVigilProfile::ValidNight(const FVigilNightResult& Result) const
{
    if (!IsPlainText(Result.Id, 256) || Result.Banked < 0 || Result.Lost < 0 || Result.XP < 0 || Result.Watch < 1
        || (Result.Outcome != TEXT("fell") && Result.Outcome != TEXT("dawn") && Result.Outcome != TEXT("rang_out"))
        || (Result.Outcome == TEXT("fell") && Result.Banked != 0) || Result.Killer.GetStringLength() > 96
        || (!Result.Purse.IsNone() && !Result.Drops.Contains(Result.Purse))) return false;
    for (FName Id : Result.Drops) if (!Definition(Id)) return false;
    return true;
}

bool FVigilProfile::Valid(const FVigilProfileData& Data) const
{
    if (!Data.Roster.IsValidIndex(Data.Active) || Data.Roster.Num() > MaxRoster || Data.NextId < 1
        || Data.Tesserae < 0 || Data.Revision < 0 || !Data.Settings.IsValid()) return false;
    TArray<FString> AvailableDyes = Options(Heroes[0], TEXT("dye"));
    if (!Data.Dyes.Contains(TEXT("Madder")) || !Data.Dyes.Contains(TEXT("Ochre")) || !Data.Dyes.Contains(TEXT("Pine"))) return false;
    for (const FString& Dye : Data.Dyes) if (!AvailableDyes.RemoveSingle(Dye)) return false;

    TSet<FString> Paid;
    for (const FString& Receipt : Data.Receipts)
    {
        if (!IsPlainText(Receipt, 256) || Paid.Contains(Receipt)) return false;
        Paid.Add(Receipt);
    }
    // The browser schema made the recap optional. Its absence must not make
    // previously paid receipts disappear during an import.
    if (!Data.Last.Id.IsEmpty() && (Data.Receipts.IsEmpty() || !ValidNight(Data.Last) || Data.Receipts.Last() != Data.Last.Id
        || Data.Last.PreviousLevel < 1 || Data.Last.PreviousLevel > MaxLevel)) return false;

    TMap<int32, const FVigilGear*> Owned;
    const auto CheckPiece = [&](const FVigilGear& Gear, bool bStarter)
    {
        if (!Definition(Gear.Id) || Gear.Rank < 0 || Gear.Rank > 3 || Gear.bBound != bStarter
            || Gear.UID <= 0 || Gear.UID >= Data.NextId || Owned.Contains(Gear.UID)) return false;
        Owned.Add(Gear.UID, &Gear);
        return true;
    };
    for (const FVigilGear& Gear : Data.Stash) if (!CheckPiece(Gear, false)) return false;
    for (const FVigilFighter& F : Data.Roster)
    {
        const FHeroRule* Rule = HeroFor(F.Hero);
        if (F.Bag.Num() < 2) return false;
        const FVigilItem* Starter = Definition(F.Bag[0].Id);
        if (!Rule || !IsPlainText(F.Name, 24) || F.Level < 1 || F.Level > MaxLevel
            || F.XP < 0 || (F.Level == MaxLevel ? F.XP != 0 : F.XP >= LevelCost(F.Level))
            || !Starter || Starter->Id != WeaponId(F.Hero, 0, Starter->WeaponSet) || F.Bag[1].Id != TEXT("body0")
            || F.Builds.Num() != 3 || F.Look.Num() != int32(UE_ARRAY_COUNT(LookKeys))
            || (F.Look.FindRef(TEXT("dye")) != Rule->Dye && !Data.Dyes.Contains(F.Look.FindRef(TEXT("dye"))))) return false;
        for (const TCHAR* Key : LookKeys) if (!Options(*Rule, Key).Contains(F.Look.FindRef(Key))) return false;
        for (int32 I = 0; I < F.Bag.Num(); ++I) if (!CheckPiece(F.Bag[I], I < 2)) return false;
        if (!ValidEquipment(F, F, Data.NextId)) return false;
    }
    for (const FVigilFighter& F : Data.Roster)
    {
        for (const FVigilLoadout& Saved : F.Builds)
            if (Saved.bSaved && !ValidEquipment(Saved, F, Data.NextId, &Owned)) return false;
    }
    return true;
}

bool FVigilProfile::Award(const FVigilNightResult& Result, int32 Fighter)
{
    if (!Roster.IsValidIndex(Fighter) || !ValidNight(Result)) return Fail(TEXT("Invalid night result."));
    if (Receipts.Contains(Result.Id)) return Fail(TEXT("This night has already been counted."));
    const bool bFell = Result.Outcome == TEXT("fell");
    const int32 Count = bFell ? (Result.Purse.IsNone() ? 0 : 1) : Result.Drops.Num();
    if (Count > MAX_int32 - NextId || Result.Banked > MAX_int32 - Tesserae) return Fail(TEXT("Rewards exceed profile limits."));

    FVigilFighter& Owner = Roster[Fighter];
    Last = Result;
    Last.PreviousLevel = Owner.Level;
    int64 Experience = int64(Owner.XP) + Result.XP;
    while (Owner.Level < MaxLevel)
    {
        const int32 Required = LevelCost(Owner.Level);
        if (Experience < Required) break;
        Experience -= Required;
        ++Owner.Level;
    }
    Owner.XP = Owner.Level == MaxLevel ? 0 : int32(Experience);
    Tesserae += Result.Banked;
    for (int32 I = 0; I < Count; ++I)
        Owner.Bag.Add(FVigilGear{NextId++, bFell ? Result.Purse : Result.Drops[I]});
    Receipts.Add(Result.Id);
    return true;
}
