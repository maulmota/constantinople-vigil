// Called by SelfTest only after it has redirected the entire save store.
bool FVigilProfile::TestRefits(TFunctionRef<bool(bool, const TCHAR*)> Test)
{
    if (!VigilProfilePrivate::TestDirectory) return Test(false, TEXT("refit tests require isolated storage"));
    const FString RefitSlot = TEXT("QA_Refit");
    FVigilProfile Shop;
    if (!Test(Shop.LoadForSlot(RefitSlot) && Shop.Items.Num() == 60 && Shop.ComputeStats().WeaponSet.IsNone()
        && WeaponId(TEXT("unknown"), 0).IsNone() && WeaponId(TEXT("martim"), 0, TEXT("weapon")).IsNone()
        && WeaponId(TEXT("martim"), 0, TEXT("unknown")).IsNone(), TEXT("refit catalogue and default kit"))) return false;

    struct FRefitPair { const TCHAR *Hero, *Original, *Set; };
    const FRefitPair Pairs[] = {
        {TEXT("martim"), TEXT("weapon"), TEXT("mattock")},
        {TEXT("toxotes"), TEXT("bow"), TEXT("crossbow")},
        {TEXT("kandelaptes"), TEXT("staff"), TEXT("codex")}
    };
    // Exercise the full matrix in memory. Only the public-command cases below write to QA_Refit.
    int32 RoundTrips = 0;
    for (const FRefitPair& Pair : Pairs)
    {
        const FName Hero(Pair.Hero), Set(Pair.Set);
        FVigilProfile Trial = Shop;
        if (Hero != Trial.Current().Hero && !Trial.CreateFighter(Hero, FString()))
            return Test(false, TEXT("prepare refit fighter"));
        for (const FRefitPair& Other : Pairs)
            if (Set != Other.Set && !WeaponId(Hero, 0, Other.Set).IsNone())
                return Test(false, TEXT("reject another hero's weapon set"));
        if (!WeaponId(Hero, -1, Set).IsNone() || !WeaponId(Hero, 4, Set).IsNone())
            return Test(false, TEXT("reject invalid refit grades"));

        Trial.Tesserae = 0;
        FVigilFighter& Owner = Trial.Roster[Trial.Active];
        Owner.Level = 2;
        Owner.Tiles[0] = 1;
        for (int32 Grade = 0; Grade < 4; ++Grade)
        {
            const FName BaseId(*(FString(Pair.Original) + FString::FromInt(Grade)));
            const FName AltId(*(FString(Pair.Set) + FString::FromInt(Grade)));
            const FVigilItem* Base = Trial.Definition(BaseId);
            const FVigilItem* Alt = Trial.Definition(AltId);
            if (!Base || !Alt || WeaponId(Hero, Grade) != BaseId || WeaponId(Hero, Grade, Set) != AltId
                || !Base->WeaponSet.IsNone() || Alt->WeaponSet != Set || Alt->Hero != Hero || Alt->Slot != TEXT("weapon")
                || Alt->Tier != Grade + 1 || Alt->Grade != Base->Grade || Alt->Price != Base->Price
                || Alt->Primary != Base->Primary || Alt->Trait != Base->Trait || !Alt->Stats.OrderIndependentCompareEqual(Base->Stats))
                return Test(false, TEXT("grade, trait, price and primary attribute match original weapon"));
            // Use the actual bound starter at grade zero and loose weapons above it.
            const int32 Index = Grade ? Owner.Bag.Add(FVigilGear{Trial.NextId++, BaseId}) : 0;
            const int32 UID = Owner.Bag[Index].UID;
            const int32 Next = Trial.NextId;
            Owner.Equipped.Add(TEXT("weapon"), UID);
            for (int32 Rank = 0; Rank <= 3; ++Rank)
            {
                Owner.Bag[Index].Rank = Rank;
                const FVigilGear PriorGear = Owner.Bag[Index];
                const FVigilBuild Before = Trial.ComputeStats();
                if (PriorGear.Id != BaseId || !Before.WeaponSet.IsNone() || !Trial.EditFighter(TEXT("refit"), FString())
                    || !Trial.Valid(Trial)) return Test(false, TEXT("free refit on a valid fighter"));
                const FVigilGear& AfterGear = Owner.Bag[Index];
                const FVigilBuild After = Trial.ComputeStats();
                if (AfterGear.Id != AltId || AfterGear.UID != UID || AfterGear.Rank != Rank || AfterGear.bBound != (Grade == 0)
                    || Trial.Tesserae != 0 || Trial.NextId != Next || Owner.Equipped.FindRef(TEXT("weapon")) != UID
                    || Trial.SellPrice(PriorGear) != Trial.SellPrice(AfterGear) || Trial.ImproveCost(PriorGear) != Trial.ImproveCost(AfterGear)
                    || !Trial.ItemStats(PriorGear).OrderIndependentCompareEqual(Trial.ItemStats(AfterGear))
                    || After.WeaponSet != Set || Before.Hero != After.Hero || Before.Gear != After.Gear || Before.Tier != After.Tier
                    || Before.Perks != After.Perks || Before.Talents != After.Talents || Before.Damage != After.Damage
                    || Before.Stagger != After.Stagger || Before.Health != After.Health || Before.Stamina != After.Stamina
                    || Before.SkillDamage != After.SkillDamage || Before.FervourGain != After.FervourGain
                    || Before.CritChance != After.CritChance || Before.DodgeCost != After.DodgeCost
                    || Before.PerfectWindow != After.PerfectWindow || Before.Execution != After.Execution || Before.GuardCost != After.GuardCost)
                    return Test(false, TEXT("refit preserves copy, rank, loadout, prices and combat multipliers"));
                if (!Trial.EditFighter(TEXT("refit"), FString()) || !Trial.Valid(Trial) || Owner.Bag[Index].Id != BaseId
                    || Owner.Bag[Index].Rank != Rank || Trial.Tesserae != 0 || Trial.NextId != Next || !Trial.ComputeStats().WeaponSet.IsNone())
                    return Test(false, TEXT("reverse refit restores the original weapon"));
                ++RoundTrips;
            }
        }
    }
    if (!Test(RoundTrips == 48, TEXT("refit both ways for three heroes, all four grades and four ranks with an empty purse"))) return false;

    for (const TCHAR* Invalid : {TEXT("mattock1"), TEXT("crossbow0"), TEXT("codex0"), TEXT("head0")})
    {
        FVigilProfileData Forged = Shop;
        Forged.Roster[0].Equipped.Remove(TEXT("weapon"));
        Forged.Roster[0].Bag[0].Id = Invalid;
        if (Shop.Valid(Forged)) return Test(false, TEXT("reject wrong bound starter even while unequipped"));
    }
    for (const TCHAR* Unsupported : {TEXT("varangian"), TEXT("spatharios"), TEXT("melodos"), TEXT("alchemist")})
    {
        FVigilProfile Trial = Shop;
        if (!Trial.CreateFighter(Unsupported, FString()) || Trial.EditFighter(TEXT("refit"), FString())
            || !Trial.ComputeStats().WeaponSet.IsNone()) return Test(false, TEXT("refuse refit on other classes"));
        for (const FRefitPair& Pair : Pairs)
            if (!WeaponId(Unsupported, 0, Pair.Set).IsNone()) return Test(false, TEXT("reject sets on other classes"));
    }
    if (!Test(!Shop.Command(TEXT("refit"), TEXT("1")) && !Shop.Command(TEXT("refit"), TEXT("mattock"))
        && !Shop.Command(TEXT("buy"), TEXT("crossbow0")) && Shop.Revision == 0 && Shop.Current().Bag[0].Id == TEXT("weapon0"),
        TEXT("reject refit arguments and foreign purchases without writing"))) return false;
    {
        TGuardValue<bool> Busy(VigilProfilePrivate::bTestBusy, true);
        if (!Test(!Shop.Command(TEXT("refit")) && !Shop.HasPendingEdits() && Shop.Revision == 0
            && Shop.Current().Bag[0].Id == TEXT("weapon0"), TEXT("busy profile refuses a refit without pending edits"))) return false;
    }

    FVigilProfile Reloaded;
    if (!Test(Shop.Command(TEXT("save"), TEXT("0")) && Shop.Command(TEXT("improve"), TEXT("1"))
        && Shop.Command(TEXT("refit")) && Shop.Revision == 3 && !Shop.bSaveFailed && !Shop.bBackupFailed
        && Reloaded.LoadForSlot(RefitSlot) && !Reloaded.bRepaired && Reloaded.Revision == Shop.Revision
        && Reloaded.Tesserae == 80 && Reloaded.NextId == 3
        && Reloaded.Current().Bag[0].Id == TEXT("mattock0") && Reloaded.Current().Bag[0].bBound
        && Reloaded.Current().Bag[0].Rank == 1 && Reloaded.ComputeStats().WeaponSet == TEXT("mattock")
        && Reloaded.Command(TEXT("remove"), TEXT("1")) && Reloaded.ComputeStats().WeaponSet.IsNone()
        && !Reloaded.Command(TEXT("refit")) && !Reloaded.Command(TEXT("sell"), TEXT("1")) && !Reloaded.Command(TEXT("store"), TEXT("1"))
        && Reloaded.Revision == 4, TEXT("bound refit survives save, refuses empty slot, sale and storage"))) return false;
    if (!Test(Reloaded.Command(TEXT("buy"), TEXT("mattock0")) && Reloaded.Command(TEXT("equip"), TEXT("3"))
        && Reloaded.Command(TEXT("save"), TEXT("1")) && Reloaded.Command(TEXT("refit")) && Reloaded.Tesserae == 56
        && Reloaded.Command(TEXT("load"), TEXT("0")) && Reloaded.ComputeStats().WeaponSet == TEXT("mattock")
        && Reloaded.Current().Equipped.FindRef(TEXT("weapon")) == 1 && Reloaded.Command(TEXT("load"), TEXT("1"))
        && Reloaded.ComputeStats().WeaponSet.IsNone() && Reloaded.Current().Equipped.FindRef(TEXT("weapon")) == 3
        && Reloaded.Command(TEXT("remove"), TEXT("3")) && Reloaded.Command(TEXT("store"), TEXT("3"))
        && !Reloaded.CanLoad(1) && Reloaded.CanLoad(0) && Reloaded.Command(TEXT("take"), TEXT("3")) && Reloaded.CanLoad(1)
        && Reloaded.Command(TEXT("load"), TEXT("0")) && Reloaded.Command(TEXT("refit")) && Shop.LoadForSlot(RefitSlot)
        && Shop.Current().Bag[0].Id == TEXT("weapon0") && Shop.Current().Bag[0].Rank == 1 && Shop.Tesserae == 56,
        TEXT("saved builds follow each refitted UID independently, including removal and return"))) return false;

    // A refit affects the actual copy, never the recorded reward or another fighter's build.
    FVigilNightResult Loot;
    Loot.Id = TEXT("refit-drop");
    Loot.Outcome = TEXT("fell");
    Loot.Drops = {TEXT("crossbow2"), TEXT("codex1")};
    Loot.Purse = TEXT("crossbow2");
    if (!Test(Shop.SelectHero(TEXT("toxotes")) && !Reloaded.Command(TEXT("refit")) && Shop.ApplyNight(Loot)
        && Shop.Command(TEXT("equip"), FString::FromInt(Shop.NextId - 1)) && Shop.ComputeStats().WeaponSet == TEXT("crossbow")
        && Shop.Command(TEXT("refit")) && Shop.Current().Bag.Last().Id == TEXT("bow2") && Shop.ComputeStats().WeaponSet.IsNone()
        && Shop.SelectHero(TEXT("kandelaptes")) && Shop.Command(TEXT("refit")) && Reloaded.LoadForSlot(RefitSlot)
        && Reloaded.ComputeStats().WeaponSet == TEXT("codex") && Reloaded.ComputeStats(Reloaded.Roster[1]).WeaponSet.IsNone()
        && Reloaded.Roster[1].Bag.Last().Id == TEXT("bow2") && Reloaded.Last.Drops == Loot.Drops
        && Reloaded.Last.Purse == Loot.Purse && !Reloaded.ApplyNight(Loot, 1),
        TEXT("stale selection refused, refitted protected drop keeps receipt and recap across reload"))) return false;

    // The original serializer fixture is available in a checkout. Use an isolated
    // copy so the migration tests can still inspect their unchanged first revision.
    const FString Fixture = FPaths::ProjectDir() / TEXT("Tools/Profile/browser-v1.json");
    if (IFileManager::Get().FileExists(*Fixture))
    {
        FVigilProfile Imported;
        FString Json;
        if (!Test(FFileHelper::LoadFileToString(Json, *Fixture) && Imported.ImportBrowserJson(Json, TEXT("QA_RefitBrowser"))
            && Imported.ComputeStats().WeaponSet.IsNone() && Imported.Command(TEXT("refit")) && Imported.Reload()
            && Imported.Command(TEXT("load"), TEXT("1")) && Imported.ComputeStats().WeaponSet == TEXT("mattock")
            && Imported.ComputeStats().Gear == 3803 && Imported.Tesserae == 3372 && Imported.Receipts.Num() == 2
            && !Imported.CanLoad(2), TEXT("original browser build follows its refit and keeps missing copies unavailable"))) return false;
    }
    return true;
}
