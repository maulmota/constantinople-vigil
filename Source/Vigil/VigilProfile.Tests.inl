namespace VigilProfilePrivate
{
    FObject PreAccessSettings()
    {
        const FObject Old = WriteSettings(FVigilSettings());
        for (const TCHAR* Field : {TEXT("stickSensitivity"), TEXT("deadZone"), TEXT("rumble"), TEXT("toggleCharge"), TEXT("toggleInteract"),
            TEXT("gentleTiming"), TEXT("captions"), TEXT("autoRelock"), TEXT("padKeys")}) Old->RemoveField(Field);
        Old->SetNumberField(TEXT("sensitivity"), .63);
        Object(Old->TryGetField(TEXT("keys")))->RemoveField(TEXT("heavy"));
        return Old;
    }
}

// Settings-only fixture. No player, save path, rules catalogue or device.
bool FVigilSettings::SelfTest(FString& Report)
{
    const auto Test = [&Report](bool bOK, const TCHAR* Case)
    {
        Report.Appendf(TEXT("%s  profile/settings/%s\n"), bOK ? TEXT("PASS") : TEXT("FAIL"), Case);
        return bOK;
    };
    const FVigilSettings Fresh;
    if (!Test(Fresh.IsValid() && Fresh.StickSensitivity == 1.f && Fresh.DeadZone == .16f && Fresh.Rumble == 1.f
        && !Fresh.bToggleCharge && !Fresh.bToggleInteract && !Fresh.bGentleTiming && !Fresh.bCaptions && !Fresh.bAutoRelock
        && Fresh.Keys.Num() == 15 && Fresh.Keys.FindRef(TEXT("heavy")) == TEXT("T") && Fresh.PadKeys.Num() == 10,
        TEXT("new options default to original play"))) return false;

    const FKey Buttons[] = {EKeys::Gamepad_LeftShoulder, EKeys::Gamepad_RightShoulder, EKeys::Gamepad_LeftTrigger,
        EKeys::Gamepad_RightTrigger, EKeys::Gamepad_FaceButton_Left, EKeys::Gamepad_FaceButton_Right,
        EKeys::Gamepad_FaceButton_Top, EKeys::Gamepad_DPad_Up, EKeys::Gamepad_LeftThumbstick, EKeys::Gamepad_RightThumbstick};
    int32 Assignments = 0;
    for (const FKey& From : Buttons)
    {
        const FName Logical = From.GetFName();
        for (const FKey& To : Buttons)
        {
            const FName Physical = To.GetFName();
            FVigilSettings Changed, Restored, FromBrowser;
            if (Fresh.PadKeys.FindRef(Logical) != Logical || !BindPad(Changed, Logical, Physical)
                || Changed.PadKeys.FindRef(Logical) != Physical || Changed.PadKeys.FindRef(Physical) != Logical
                || !Changed.IsValid() || !ReadSettings(WriteSettings(Changed), Restored, EProfileSource::Native)
                || !Restored.PadKeys.OrderIndependentCompareEqual(Changed.PadKeys)
                || !ReadSettings(WriteSettings(Changed), FromBrowser, EProfileSource::BrowserV1)
                || !FromBrowser.PadKeys.OrderIndependentCompareEqual(Changed.PadKeys)
                || !BindPad(Restored, Logical, Logical) || !Restored.PadKeys.OrderIndependentCompareEqual(Fresh.PadKeys))
                return Test(false, TEXT("controller button swap, reload and undo"));
            ++Assignments;
        }
    }
    if (!Test(Assignments == 100, TEXT("all 100 combat button assignments round-trip and reverse"))) return false;

    const auto RejectPad = [&](TFunctionRef<void(const FObject&)> Change)
    {
        const FObject Obj = WriteSettings(Fresh);
        Change(Object(Obj->TryGetField(TEXT("padKeys"))));
        FVigilSettings Native, Browser;
        return !ReadSettings(Obj, Native, EProfileSource::Native) && !ReadSettings(Obj, Browser, EProfileSource::BrowserV1);
    };
    const TCHAR* Shoulder = TEXT("Gamepad_LeftShoulder");
    if (!Test(RejectPad([&](const FObject& Pad) { Pad->RemoveField(Shoulder); })
        && RejectPad([&](const FObject& Pad) { Pad->SetNumberField(Shoulder, 1); })
        && RejectPad([&](const FObject& Pad) { Pad->SetStringField(Shoulder, TEXT("Gamepad_RightShoulder")); })
        && RejectPad([&](const FObject& Pad) { Pad->SetStringField(TEXT("Gamepad_DPad_Down"), Shoulder); })
        && RejectPad([&](const FObject& Pad) { Pad->RemoveField(Shoulder); Pad->SetStringField(TEXT("Gamepad_DPad_Down"), Shoulder); }),
        TEXT("reject incomplete, malformed, duplicate, extra and substituted pad entries"))) return false;
    for (const TCHAR* Bad : {TEXT("Gamepad_LeftTriggerAxis"), TEXT("Gamepad_Special_Right"), TEXT("Gamepad_FaceButton_Bottom"),
        TEXT("Gamepad_DPad_Left"), TEXT("Gamepad_LeftX"), TEXT("Q"), TEXT("None")})
    {
        FVigilSettings Unchanged;
        if (BindPad(Unchanged, Bad, Shoulder) || BindPad(Unchanged, Shoulder, Bad)
            || !Unchanged.PadKeys.OrderIndependentCompareEqual(Fresh.PadKeys)
            || !RejectPad([&](const FObject& Pad) { Pad->SetStringField(Shoulder, Bad); }))
            return Test(false, TEXT("forbidden button accepted"));
    }

    const FObject Limits = WriteSettings(Fresh);
    Limits->SetNumberField(TEXT("stickSensitivity"), 9);
    Limits->SetNumberField(TEXT("deadZone"), .01);
    Limits->SetStringField(TEXT("captions"), TEXT("true"));
    FVigilSettings Strict, Browser;
    if (!Test(!ReadSettings(Limits, Strict, EProfileSource::Native)
        && ReadSettings(Limits, Browser, EProfileSource::BrowserV1) && Browser.IsValid()
        && Browser.StickSensitivity == 3.f && Browser.DeadZone == .04f && !Browser.bCaptions,
        TEXT("native options reject bad types and browser sliders clamp without coercion"))) return false;

    // Try T on every original action, including the two mouse defaults.
    int32 Conversions = 0;
    for (const FBinding& Prior : Bindings)
    {
        if (FName(Prior.Action) == TEXT("heavy")) continue;
        for (const EProfileSource Source : {EProfileSource::Native, EProfileSource::BrowserV1})
        {
            const FObject Old = PreAccessSettings();
            const FObject OldKeys = Object(Old->TryGetField(TEXT("keys")));
            OldKeys->SetStringField(Prior.Action, Source == EProfileSource::Native ? TEXT("T") : TEXT("KeyT"));
            FVigilSettings Loaded, Again;
            bool bRepaired = false;
            if (!ReadSettings(Old, Loaded, Source, &bRepaired) || bRepaired || !Loaded.IsValid()
                || Loaded.Keys.FindRef(Prior.Action) != TEXT("T")
                || FKey(Loaded.Keys.FindRef(TEXT("heavy"))).IsMouseButton() || Loaded.StickSensitivity != .63f
                || Loaded.DeadZone != .16f || Loaded.Rumble != 1.f || Loaded.bToggleCharge || Loaded.bToggleInteract || Loaded.bGentleTiming
                || Loaded.bCaptions || Loaded.bAutoRelock || !Loaded.PadKeys.OrderIndependentCompareEqual(Fresh.PadKeys)
                || !ReadSettings(WriteSettings(Loaded), Again, EProfileSource::Native) || !Again.IsValid()
                || !Again.Keys.OrderIndependentCompareEqual(Loaded.Keys))
                return Test(false, TEXT("legacy T lost or defaults changed"));
            ++Conversions;
        }
    }
    return Test(Conversions == 28, TEXT("14 original T bindings in both formats survive migration and native reload"));
}

// Exercise the real storage API in a new private directory, including the
// literal Default slot and preference. Never read or restore a user's setting.
bool FVigilProfile::SelfTest(FString& Report)
{
    const auto Test = [&Report](bool bOK, const TCHAR* Case)
    {
        Report.Appendf(TEXT("%s  profile/%s\n"), bOK ? TEXT("PASS") : TEXT("FAIL"), Case);
        return bOK;
    };
    if (!FVigilSettings::SelfTest(Report)) return false;
    IFileManager& Files = IFileManager::Get();
    const FString Root = FPaths::ProjectSavedDir() / (TEXT("ProfileQA_") + FGuid::NewGuid().ToString(EGuidFormats::Digits));
    if (TestDirectory || Files.DirectoryExists(*Root) || !Files.MakeDirectory(*Root, true))
        return Test(false, TEXT("create isolated profile test directory"));
    TestDirectory = &Root;
    ON_SCOPE_EXIT
    {
        TestDirectory = nullptr;
        bTestBusy = false;
        // This run created Root and everything under it, including the
        // directories that stand in for a disk that refuses writes.
        Files.DeleteDirectory(*Root, false, true);
    };
    // Preserve every file, including malformed and temporary files. Use
    // timestamps as well as contents to detect rewriting identical data.
    const auto Snapshot = [&]()
    {
        FString Result;
        TArray<FString> Names;
        Files.FindFiles(Names, *(Root / TEXT("*")), true, false);
        Names.Sort();
        for (const FString& Name : Names)
        {
            const FString Path = Root / Name;
            FString Body;
            if (!FFileHelper::LoadFileToString(Body, *Path)) return FString();
            Result.Appendf(TEXT("%s %lld %lld\n"), *Name, Files.GetTimeStamp(*Path).GetTicks(), Files.FileSize(*Path));
            Result += Body;
        }
        return Result;
    };
    // The contents of every file that was set aside from Path, in order.
    const auto Quarantined = [&](const FString& Path)
    {
        TArray<FString> Names, Bodies;
        Files.FindFiles(Names, *(Path + TEXT(".damaged-*")), true, false);
        for (const FString& Name : Names) FFileHelper::LoadFileToString(Bodies.AddDefaulted_GetRef(), *(Root / Name));
        Bodies.Sort();
        FString Result;
        for (const FString& Body : Bodies) Result += (Result.IsEmpty() ? TEXT("") : TEXT("|")) + Body;
        return Result;
    };
    // A directory where a temporary file belongs makes every write of a slot
    // fail, as a full or protected disk would, on any platform.
    const auto BlockWrites = [&](const FString& Blocked, bool bBlock)
    {
        bool bOK = true;
        for (const TCHAR* Suffix : {TEXT(".tmp"), TEXT(".bak.tmp")})
        {
            const FString Path = SlotPath(Blocked) + Suffix;
            bOK &= bBlock ? Files.MakeDirectory(*Path, true) : Files.DeleteDirectory(*Path, true, false);
        }
        return bOK;
    };
    const FString Slot = TEXT("QA_123"), ImportSlot = TEXT("FromBrowser"), ExportSlot = TEXT("QA_export");
    const FString Main = SlotPath(Slot), Backup = Main + TEXT(".bak");
    FVigilProfile A, B, Import, Exported;
    if (!Test(SaveRoot() == Root && PreferredSlot() == TEXT("Default") && !Files.FileExists(*PreferencePath())
        && ListSlots() == TArray<FString>{TEXT("Default")}, TEXT("isolated fresh slot list and preference"))) return false;

    if (!Test(A.LoadForSlot(Slot) && B.LoadForSlot(Slot) && A.Items.Num() == 60 && A.Valid(A)
        && A.Current().Name == TEXT("Martim Anes") && A.Current().Bag.Num() == 2 && A.XPNeeded() == 600
        && A.Tesserae == 100 && A.Stock().Charm == TEXT("charm0") && A.Stock().Dye == TEXT("Indigo")
        && !A.bLoadFailed && !A.bSaveFailed && A.Issue == EVigilProfileIssue::None && !HasSlot(Slot),
        TEXT("fresh profile and 60 definitions"))) return false;
    if (!TestRefits(Test)) return false;
    if (!Test(!A.Command(TEXT("buy"), TEXT("bow1")) && !A.Command(TEXT("buy"), TEXT("hands3"))
        && !A.Command(TEXT("equip"), TEXT("1bad")) && !A.Command(TEXT("sell"), TEXT("1"))
        && !A.Command(TEXT("store"), TEXT("2")) && !A.Command(TEXT("tile"), TEXT("0 0"))
        && !A.Command(TEXT("dye"), TEXT("Tyrian")) && !A.Command(TEXT("active"), TEXT("-1"))
        && !A.Command(TEXT("create"), TEXT("unknown")) && A.Revision == 0,
        TEXT("invalid actions preserve the starting state"))) return false;

    // Run threshold and rank boundaries without doing dozens of extra saves.
    {
        FVigilProfile Trial = A;
        constexpr int32 XPTable[] = {600, 732, 893, 1090, 1329, 1622, 1978, 2414, 2945, 3592,
            4383, 5347, 6523, 7958, 9709, 11845, 14451, 17631, 21509};
        FVigilNightResult Level;
        Level.Outcome = TEXT("dawn");
        Level.Watch = 9;
        for (int32 Target = 2; Target <= 20; ++Target)
        {
            Level.Id = FString::FromInt(Target);
            Level.XP = XPTable[Target - 2];
            if (Trial.XPNeeded() != Level.XP || !Trial.Award(Level, 0) || Trial.Current().Level != Target
                || Trial.Points() != Target / 2 || Trial.Current().XP != 0) return Test(false, TEXT("level thresholds"));
        }
        Trial.Tesserae = 120;
        if (!Test(Trial.ChangeGear(TEXT("improve"), 1) && Trial.ChangeGear(TEXT("improve"), 1)
            && Trial.ChangeGear(TEXT("improve"), 1) && Trial.Tesserae == 0
            && Trial.Attributes(Trial.Current()).FindRef(TEXT("might")) == 5
            && Trial.ChangeGear(TEXT("remove"), 1) && !Trial.ChangeGear(TEXT("store"), 1)
            && !Trial.ChangeGear(TEXT("sell"), 1), TEXT("19 XP thresholds, three upgrades and removed bound weapon"))) return false;
        Trial.Tesserae = MAX_int32;
        Level.Id = TEXT("overflow");
        Level.Banked = 1;
        if (!Test(!Trial.ChangeGear(TEXT("improve"), 1) && !Trial.Award(Level, 0) && Trial.Valid(Trial),
            TEXT("rank and currency ceilings"))) return false;
    }

    // Both instances start at revision zero. Each subsequent edit must see the
    // other instance's spend, with two distinct UIDs for two identical gloves.
    if (!Test(A.Command(TEXT("buy"), TEXT("hands0")) && B.Command(TEXT("buy"), TEXT("hands0"))
        && A.Command(TEXT("improve"), TEXT("3")) && A.Command(TEXT("equip"), TEXT("3"))
        && A.Tesserae == 32 && A.NextId == 5 && !B.Command(TEXT("buy"), TEXT("head1"))
        && B.Tesserae == 32 && A.Attributes(A.Current()).FindRef(TEXT("might")) == 5
        && !A.Command(TEXT("sell"), TEXT("3")) && !A.bSaveFailed && !A.bBackupFailed,
        TEXT("two writers, funds, unique gear and improvement"))) return false;
    if (!Test(A.Command(TEXT("save"), TEXT("2")) && A.Command(TEXT("remove"), TEXT("3"))
        && A.Command(TEXT("store"), TEXT("3")) && !A.CanLoad(2) && !A.Command(TEXT("load"), TEXT("2"))
        && A.Command(TEXT("take"), TEXT("3")) && A.Command(TEXT("load"), TEXT("2"))
        && A.Command(TEXT("remove"), TEXT("3")) && A.Command(TEXT("store"), TEXT("3"))
        && A.Command(TEXT("create"), TEXT("toxotes Anna")) && A.Command(TEXT("take"), TEXT("3"))
        && A.Current().FindGear(3) && A.Current().FindGear(3)->Rank == 1
        && A.Command(TEXT("sell"), TEXT("3")) && A.Tesserae == 52,
        TEXT("stash, missing snapshot gear, cross-fighter transfer and sale"))) return false;

    FVigilNightResult Loss;
    Loss.Id = TEXT("one");
    Loss.Outcome = TEXT("fell");
    Loss.Lost = 50;
    Loss.XP = 600;
    Loss.Drops = {TEXT("head2"), TEXT("hands0"), TEXT("hands0")};
    Loss.Purse = TEXT("hands0");
    FVigilNightResult Bad = Loss;
    Bad.Banked = 1;
    if (!Test(!B.ApplyNight(Bad, 0) && !B.ApplyNight(Loss, 7), TEXT("reject impossible payouts"))) return false;
    Bad.Banked = 0;
    Bad.Purse = TEXT("feet0");
    if (!Test(!B.ApplyNight(Bad, 0) && B.ApplyNight(Loss, 0) && !A.ApplyNight(Loss, 0)
        && A.Active == 1 && A.Current().Level == 1 && A.Roster[0].Level == 2 && A.Roster[0].XP == 0
        && A.Roster[0].Bag.Num() == 4 && A.Roster[0].Bag.Last().Id == TEXT("hands0")
        && A.Stock().Charm == TEXT("charm1") && A.Tesserae == 52 && A.Receipts.Num() == 1,
        TEXT("one protected copy, starting fighter, duplicate fall and rotating stock"))) return false;
    if (!Test(A.Command(TEXT("active"), TEXT("0")) && !A.Command(TEXT("tile"), TEXT("0 1"))
        && A.Command(TEXT("tile"), TEXT("0 0")) && A.Fee() == 0 && A.Command(TEXT("respec"))
        && A.Points() == 1 && A.Tesserae == 52, TEXT("early respec and ordered tiles"))) return false;

    FVigilNightResult Win;
    Win.Id = TEXT("two");
    Win.Outcome = TEXT("rang_out");
    Win.Watch = 3;
    Win.Banked = 5000;
    Win.XP = MAX_int32;
    Win.Drops = {TEXT("bow1"), TEXT("head0")};
    if (!Test(A.ApplyNight(Win) && A.Last.PreviousLevel == 2 && A.Current().Level == 20
        && A.Current().XP == 0 && A.Current().Bag.Num() == 6 && A.Points() == 10 && A.Tesserae == 5052
        && !A.Command(TEXT("equip"), FString::FromInt(A.NextId - 2))
        && A.Command(TEXT("buy"), TEXT("Peacock")) && !A.Command(TEXT("buy"), TEXT("Peacock"))
        && A.Command(TEXT("dye"), TEXT("Peacock")) && A.Command(TEXT("look"), TEXT("hair Silver braid")),
        TEXT("level cap, incompatible loot, dye ownership and multiword look"))) return false;
    for (int32 I = 0; I < 10; ++I)
    {
        if (!A.Command(TEXT("tile"), FString::Printf(TEXT("%d %d"), I / 5, I % 5))) return Test(false, TEXT("earn two full paths"));
    }
    if (!Test(!A.Command(TEXT("tile"), TEXT("2 0")) && A.Fee() == 50 && A.Command(TEXT("save"), TEXT("0"))
        && A.Command(TEXT("respec")) && A.Tesserae == 4957 && A.Points() == 10 && A.Command(TEXT("load"), TEXT("0"))
        && A.Points() == 0 && A.ComputeStats().Talents.Contains(TEXT("living_gate")),
        TEXT("ten tiles, paid respec and free snapshot restoration"))) return false;

    for (const TCHAR* Id : {TEXT("weapon3"), TEXT("head2"), TEXT("body1"), TEXT("hands3"), TEXT("feet2"), TEXT("charm3")})
    {
        if (!A.Command(TEXT("buy"), Id) || !A.Command(TEXT("equip"), FString::FromInt(A.NextId - 1)))
            return Test(false, TEXT("buy and equip all six slots"));
    }
    const FVigilBuild Build = A.ComputeStats();
    const auto Near = [](float L, float R) { return FMath::IsNearlyEqual(L, R, 1.e-5f); };
    if (!Test(Build.Gear == 3803 && Build.Tier == 4 && Build.Perks.Num() == 5 && Build.Talents.Num() == 10
        && Near(Build.Damage, 1.16f) && Near(Build.Stagger, 1.16f)
        && Near(Build.Health, 1.11f) && Near(Build.Stamina, 1.11f)
        && Near(Build.SkillDamage, 1.11f) && Near(Build.FervourGain, 1.36f)
        && Near(Build.CritChance, .172f) && Near(Build.DodgeCost, .87f)
        && Near(Build.PerfectWindow, 1.16f) && Near(Build.Execution, 1.25f)
        && Near(Build.GuardCost, .76f), TEXT("all gear bits and first-build combat multipliers"))) return false;
    if (!Test(A.Command(TEXT("setting"), TEXT("motionBlur 0.17")) && A.Command(TEXT("setting"), TEXT("reducedMotion"))
        && A.Command(TEXT("setting"), TEXT("colourBlind 1")) && A.Command(TEXT("setting"), TEXT("uiScale 1.15"))
        && !A.Command(TEXT("setting"), TEXT("uiScale 2")) && !A.Command(TEXT("setting"), TEXT("music nan"))
        && !A.Command(TEXT("bind"), TEXT("dodge Escape")) && A.Command(TEXT("bind"), TEXT("dodge Q"))
        && B.LoadForSlot(Slot) && B.Settings.bColourBlind && B.Settings.bReducedMotion && B.Settings.EffectiveMotionBlur() == 0
        && FMath::IsNearlyEqual(B.Settings.MotionBlur, .17f) && B.Settings.Keys.FindRef(TEXT("q")) == TEXT("SpaceBar")
        && B.Current().Look.FindRef(TEXT("dye")) == TEXT("Peacock") && !B.ApplyNight(Win) && !B.ApplyNight(Loss)
        && !B.bRepaired && !B.bRecovered,
        TEXT("settings, key swap, appearance and receipts across reload"))) return false;

    // Exercise the older browser shape, including DOM key names and defaults
    // for fields that did not exist when v1 was introduced.
    FObject Legacy = Encode(B);
    Legacy->RemoveField(TEXT("last"));
    const FObject Options = Object(Legacy->TryGetField(TEXT("settings")));
    for (const TCHAR* Field : {TEXT("uiScale"), TEXT("colourBlind"), TEXT("motionBlur"), TEXT("reducedMotion"), TEXT("ambience")})
        Options->RemoveField(Field);
    FObject Keys = Object(Options->TryGetField(TEXT("keys")));
    Keys->SetStringField(TEXT("forward"), TEXT("KeyW"));
    Keys->SetStringField(TEXT("guard"), TEXT("Mouse2"));
    Keys->SetStringField(TEXT("sprint"), TEXT("ShiftLeft"));
    Keys->SetStringField(TEXT("q"), TEXT("Space"));
    Object((*Array(Legacy, TEXT("roster")))[0])->RemoveField(TEXT("hero"));
    FString Json;
    if (!Test(FJsonSerializer::Serialize(Legacy, TJsonWriterFactory<>::Create(&Json))
        && !Import.ImportBrowserJson(Json, TEXT("../bad")) && !Import.ImportBrowserJson(Json, Slot)
        && Import.ImportBrowserJson(Json, ImportSlot) && !Import.ImportBrowserJson(Json, ImportSlot)
        && Import.Roster.Num() == 2 && Import.Current().Hero == TEXT("martim") && Import.Roster[1].Name == TEXT("Anna")
        && Import.Settings.Keys.FindRef(TEXT("guard")) == TEXT("RightMouseButton") && Import.Settings.MotionBlur == .42f
        && Import.Last.Id.IsEmpty() && Import.ComputeStats().Gear == Build.Gear && !Import.ApplyNight(Win),
        TEXT("v1 export import, missing fields, path safety and no overwrite"))) return false;

    if (!Test(!Files.FileExists(*PreferencePath()) && !A.RememberSlot() && !Files.FileExists(*PreferencePath())
        && ListSlots() == TArray<FString>{TEXT("Default"), ImportSlot} && Import.CurrentSlot() == ImportSlot
        && Import.RememberSlot() && PreferredSlot() == ImportSlot,
        TEXT("only explicit player confirmation remembers the imported slot"))) return false;

    // An eight-fighter original roster with a sold snapshot piece, an item
    // in the stash and partial XP. Only its settings may need repair.
    const FString FullSlot = TEXT("FullRoster");
    {
        FVigilProfile Original = Import;
        if (!Original.ChangeGear(TEXT("store"), 4)) return Test(false, TEXT("prepare browser stash"));
        for (int32 I = 0; I < 6; ++I)
            if (!Original.CreateFighter(I % 2 ? TEXT("martim") : TEXT("kandelaptes"), FString::Printf(TEXT("Fighter %d"), I + 3)))
                return Test(false, TEXT("prepare eight original fighters"));
        if (!Original.Dyes.Contains(TEXT("Indigo"))) return Test(false, TEXT("browser import retains the archer's silk"));
        Original.Roster[1].XP = 347;
        Original.Roster.Last().XP = 199;
        const FObject Full = Encode(Original);
        const FObject Controls = Object(Full->TryGetField(TEXT("settings")));
        const FObject Codes = Object(Controls->TryGetField(TEXT("keys")));
        const auto AcceptsNative = [&]()
        {
            FVigilProfileData Data;
            return Decode(Full, Data) && Original.Valid(Data);
        };
        if (!AcceptsNative()) return Test(false, TEXT("valid native eight-fighter sample"));
        Controls->SetNumberField(TEXT("sensitivity"), .05);
        if (AcceptsNative()) return Test(false, TEXT("native sensitivity lower bound"));
        Controls->SetNumberField(TEXT("sensitivity"), 1);
        Codes->SetStringField(TEXT("forward"), TEXT("IntlRo"));
        if (AcceptsNative()) return Test(false, TEXT("native unsupported key"));
        Codes->SetStringField(TEXT("forward"), TEXT("W"));
        Codes->SetStringField(TEXT("attack"), TEXT("KeyZ"));
        Codes->SetStringField(TEXT("lock"), TEXT("KeyZ"));
        if (!Test(!AcceptsNative(), TEXT("native slider, unknown key and duplicate binding stay invalid"))) return false;

        const FObject Sparse = Encode(Original);
        const FObject SparseOptions = Object(Sparse->TryGetField(TEXT("settings")));
        SparseOptions->SetStringField(TEXT("quality"), TEXT("unrecognized"));
        SparseOptions->SetStringField(TEXT("music"), TEXT("0.2"));
        SparseOptions->SetNumberField(TEXT("invert"), 1);
        SparseOptions->RemoveField(TEXT("keys"));
        SparseOptions->SetNumberField(TEXT("effects"), .23);
        FVigilProfileData Strict, Defaulted;
        if (!Test(!Decode(Sparse, Strict) && Decode(Sparse, Defaulted, EProfileSource::BrowserV1) && Original.Valid(Defaulted)
            && Defaulted.Settings.Quality == TEXT("high") && Near(Defaulted.Settings.Music, .65f)
            && !Defaulted.Settings.bInvert && Near(Defaulted.Settings.Effects, .23f)
            && Defaulted.Settings.Keys.FindRef(TEXT("dodge")) == TEXT("SpaceBar"),
            TEXT("invalid browser options default individually without coercing values"))) return false;

        Controls->SetNumberField(TEXT("sensitivity"), .05);
        Controls->SetNumberField(TEXT("master"), 1.5);
        Controls->SetNumberField(TEXT("uiScale"), .5);
        Controls->SetNumberField(TEXT("music"), .39);
        Controls->SetBoolField(TEXT("toggleGuard"), true);
        Controls->SetStringField(TEXT("quality"), TEXT("medium"));
        Codes->SetStringField(TEXT("forward"), TEXT("IntlRo"));
        Codes->SetStringField(TEXT("left"), TEXT("KeyW"));
        Codes->SetStringField(TEXT("back"), TEXT("KeyA"));
        Codes->SetStringField(TEXT("right"), TEXT("KeyS"));
        Codes->SetStringField(TEXT("interact"), TEXT("Escape"));
        Codes->RemoveField(TEXT("flask"));
        Codes->SetStringField(TEXT("sprint"), TEXT("ShiftRight"));
        Codes->SetStringField(TEXT("r"), TEXT("Digit2"));
        Codes->SetStringField(TEXT("e"), TEXT("KeyX"));
        Codes->SetStringField(TEXT("obsolete"), TEXT("Mouse9"));
        FString Raw;
        FVigilProfile Migrated;
        if (!Test(FJsonSerializer::Serialize(Full, TJsonWriterFactory<>::Create(&Raw))
            && Migrated.ImportBrowserJson(Raw, FullSlot) && PreferredSlot() == ImportSlot
            && Migrated.SwitchSlot(FullSlot) && Migrated.Settings.IsValid() && Migrated.Active == 7
            && Near(Migrated.Settings.Sensitivity, .1f) && Near(Migrated.Settings.Master, 1.f)
            && Near(Migrated.Settings.UIScale, .8f) && Near(Migrated.Settings.Music, .39f)
            && Migrated.Settings.bToggleGuard && Migrated.Settings.Quality == TEXT("medium"),
            TEXT("browser-only slider clamps and preserved preferences across native reload"))) return false;
        const auto& Bound = Migrated.Settings.Keys;
        if (!Test(Bound.FindRef(TEXT("forward")) == TEXT("W") && Bound.FindRef(TEXT("left")) == TEXT("A")
            && Bound.FindRef(TEXT("back")) == TEXT("S") && Bound.FindRef(TEXT("right")) == TEXT("D")
            && Bound.FindRef(TEXT("attack")) == TEXT("LeftMouseButton") && Bound.FindRef(TEXT("lock")) == TEXT("Tab")
            && Bound.FindRef(TEXT("interact")) == TEXT("G") && Bound.FindRef(TEXT("flask")) == TEXT("F")
            && Bound.FindRef(TEXT("sprint")) == TEXT("RightShift") && Bound.FindRef(TEXT("r")) == TEXT("Two")
            && Bound.FindRef(TEXT("e")) == TEXT("X") && Bound.FindRef(TEXT("dodge")) == TEXT("Q")
            && Bound.FindRef(TEXT("q")) == TEXT("SpaceBar"),
            TEXT("unmapped, duplicate and cascading controls reset without losing valid swaps"))) return false;
        Original.Settings = Migrated.Settings;
        Original.Revision = 1;
        FString Expected, Actual;
        if (!Test(FJsonSerializer::Serialize(Encode(Original), TJsonWriterFactory<>::Create(&Expected))
            && FJsonSerializer::Serialize(Encode(Migrated), TJsonWriterFactory<>::Create(&Actual))
            && Expected.Equals(Actual, ESearchCase::CaseSensitive),
            TEXT("browser repair preserves all fighters, XP, gear, builds, dyes, currency and receipts"))) return false;
        Full->SetNumberField(TEXT("tesserae"), 1.5);
        FString InvalidJson;
        if (!Test(FJsonSerializer::Serialize(Full, TJsonWriterFactory<>::Create(&InvalidJson))
            && !Migrated.ImportBrowserJson(InvalidJson, TEXT("Rejected")) && !HasSlot(TEXT("Rejected"))
            && Migrated.CurrentSlot() == FullSlot, TEXT("browser repair never relaxes progression validation"))) return false;

        const TCHAR* Extra[] = {TEXT("varangian"), TEXT("spatharios"), TEXT("melodos"), TEXT("alchemist")};
        const TCHAR* Colours[] = {TEXT("Madder"), TEXT("Indigo"), TEXT("Tyrian"), TEXT("Pine")};
        for (int32 I = 0; I < 4; ++I)
            if (!Migrated.SelectHero(Extra[I]) || Migrated.Current().Look.FindRef(TEXT("dye")) != Colours[I]
                || Migrated.Current().Bag[0].Id != WeaponId(Extra[I], 0)) return Test(false, TEXT("new class kit and authored dye"));
        if (!Test(MaxRoster == 12 && Migrated.Roster.Num() == MaxRoster && !Migrated.bSaveFailed
            && !Migrated.Command(TEXT("create"), TEXT("toxotes Overflow")) && Migrated.LoadForSlot(FullSlot)
            && Migrated.Roster.Num() == MaxRoster && Migrated.Active == 11 && Migrated.Roster[1].XP == 347
            && Migrated.Roster[7].XP == 199 && Migrated.Stash.Num() == 1 && Migrated.Stash[0].UID == 4
            && !Migrated.Dyes.Contains(TEXT("Tyrian"))
            && Migrated.Dyes.Contains(TEXT("Indigo")) && Migrated.ComputeStats(Migrated.Roster[0]).Gear == Build.Gear,
            TEXT("eight imported fighters plus all four new classes fit, thirteenth refused"))) return false;
        FVigilProfileData Overflow = Migrated;
        Overflow.Roster.AddDefaulted();
        FVigilProfileData TooMany;
        if (!Test(!Migrated.Valid(Overflow) && !Decode(Encode(Overflow), TooMany, EProfileSource::BrowserV1),
            TEXT("reject oversized roster on disk and import"))) return false;
    }

    // The source checkout includes a fixture saved by the Threejs serializer.
    // Packaged builds have no Tools directory and use the test above.
    const FString Fixture = FPaths::ProjectDir() / TEXT("Tools/Profile/browser-v1.json");
    if (IFileManager::Get().FileExists(*Fixture))
    {
        FString Raw;
        if (!Test(FFileHelper::LoadFileToString(Raw, *Fixture) && Exported.ImportBrowserJson(Raw, ExportSlot)
            && Exported.LoadForSlot(ExportSlot) && Exported.Roster.Num() == 3 && Exported.Tesserae == 3372
            && Exported.Receipts.Num() == 2 && Exported.Stash.Num() == 1 && Exported.Stash[0].UID == 4
            && Exported.CanLoad(1) && !Exported.CanLoad(2) && Exported.ComputeStats().Gear == 3803
            && Exported.Settings.Keys.FindRef(TEXT("dodge")) == TEXT("Two") && !Exported.ApplyNight(Win),
            TEXT("original Threejs save export round-trip"))) return false;
    }

    {
        FVigilProfile Home;
        const FString Default = TEXT("Default");
        if (!Test(Home.SwitchSlot(Default) && Home.Revision == 0 && !HasSlot(Default)
            && Home.Command(TEXT("rename"), TEXT("Original")) && PreferredSlot() == ImportSlot
            && !Home.ImportBrowserJson(Json, Default), TEXT("fresh Default remains accessible and protected"))) return false;

        FVigilProfile Mirror = Home;
        FVigilProfileData Local;
        if (!Test(!Mirror.CreateFighter(TEXT("toxotes"), FString::ChrN(25, TEXT('x')))
            && Mirror.CreateFighter(TEXT("spatharios"), TEXT("Eudokia")) && Mirror.EditFighter(TEXT("dye"), TEXT("Madder"))
            && Mirror.EditFighter(TEXT("dye"), TEXT("Indigo")) && Mirror.LooksFor(TEXT("dye")).Contains(TEXT("Indigo"))
            && Mirror.CreateFighter(TEXT("varangian"), FString()) && Mirror.EditFighter(TEXT("dye"), TEXT("Pine"))
            && !Mirror.LooksFor(TEXT("dye")).Contains(TEXT("Indigo")) && !Mirror.EditFighter(TEXT("dye"), TEXT("Indigo"))
            && !Mirror.EditFighter(TEXT("look"), TEXT("dye Indigo")) && Mirror.Dyes == Home.Dyes
            && Decode(Encode(Mirror), Local) && Local.Dyes == Home.Dyes && Mirror.Valid(Local),
            TEXT("a failed creation, the name Eudokia and a Spatharios wearing Indigo grant no shared silk"))) return false;

        const TArray<FString> Shared = {TEXT("Madder"), TEXT("Ochre"), TEXT("Pine"), TEXT("Indigo")};
        if (!Test(Mirror.CreateFighter(TEXT("toxotes"), TEXT("Anna")) && Mirror.Current().Look.FindRef(TEXT("dye")) == TEXT("Indigo")
            && Mirror.Dyes == Shared && Mirror.EditFighter(TEXT("dye"), TEXT("Pine")) && Mirror.EditFighter(TEXT("active"), TEXT("0"))
            && Mirror.LooksFor(TEXT("dye")) == Shared && Mirror.EditFighter(TEXT("look"), TEXT("dye Indigo"))
            && !Mirror.Buy(TEXT("Indigo")) && Mirror.CreateFighter(TEXT("toxotes"), FString())
            && Mirror.Dyes == Shared && Mirror.Tesserae == 100 && Mirror.Valid(Mirror),
            TEXT("creating a Toxotes unlocks Indigo once for everyone, regardless of name or current look"))) return false;
        FVigilProfile Prepaid = Home;
        FVigilProfileData Purchased;
        if (!Test(Prepaid.Buy(TEXT("Indigo")) && Prepaid.Tesserae == 55 && Prepaid.EditFighter(TEXT("dye"), TEXT("Indigo"))
            && Decode(Encode(Prepaid), Purchased) && Purchased.Dyes == Shared && Prepaid.Valid(Purchased)
            && Prepaid.CreateFighter(TEXT("toxotes"), FString()) && !Prepaid.Buy(TEXT("Indigo"))
            && Prepaid.Dyes == Shared && Prepaid.Tesserae == 55 && Prepaid.Valid(Prepaid),
            TEXT("buying Indigo first costs 45 and later recruitment neither refunds nor charges again"))) return false;

        // A re-entry in one server night has a new fighter ID. A redelivered
        // result for either ID must remain a no-op after a slot round trip.
        FVigilNightResult Entry;
        Entry.Id = TEXT("78577d1019376476ac7cdef1467c3322_33");
        Entry.Outcome = TEXT("rang_out");
        Entry.Banked = 5;
        Entry.XP = 23;
        Entry.Drops = {TEXT("head0")};
        FVigilNightResult Reentry = Entry;
        Reentry.Id = TEXT("78577d1019376476ac7cdef1467c3322_34");
        const FString FullFixture = FPaths::ProjectDir() / TEXT("Tools/Profile/browser-v1-full.json");
        if (Files.FileExists(*FullFixture))
        {
            FString Raw;
            FVigilProfile Sample;
            if (!Test(FFileHelper::LoadFileToString(Raw, *FullFixture) && Sample.ImportBrowserJson(Raw, TEXT("QA_full"))
                && Sample.LoadForSlot(TEXT("QA_full")) && Sample.Roster.Num() == 8 && Sample.Active == 7
                && Sample.Current().XP == 199 && Sample.Roster[1].XP == 347 && Sample.NextId == 28
                && Sample.Receipts == TArray<FString>{Entry.Id, Reentry.Id} && Sample.Last.Id == Reentry.Id
                && !Sample.ApplyNight(Entry, 0) && !Sample.ApplyNight(Reentry, 0) && Sample.Tesserae == 3372
                && Near(Sample.Settings.Sensitivity, .1f) && Sample.Settings.Keys.FindRef(TEXT("dodge")) == TEXT("Q")
                && Sample.Settings.Keys.FindRef(TEXT("attack")) == TEXT("LeftMouseButton") && PreferredSlot() == ImportSlot,
                TEXT("full browser fixture reload and both re-entry receipts remain paid"))) return false;
        }
        if (!Test(Home.ApplyNight(Entry, 0) && !Home.ApplyNight(Entry, 0)
            && Home.Command(TEXT("create"), TEXT("melodos Irene")) && Home.Current().Look.FindRef(TEXT("dye")) == TEXT("Tyrian")
            && Home.Command(TEXT("dye"), TEXT("Ochre")) && Home.Command(TEXT("dye"), TEXT("Tyrian"))
            && Home.Command(TEXT("dye"), TEXT("Ochre")) && Home.Command(TEXT("active"), TEXT("0"))
            && !Home.Dyes.Contains(TEXT("Tyrian")) && !Home.Command(TEXT("dye"), TEXT("Tyrian"))
            && Home.Command(TEXT("buy"), TEXT("Tyrian")) && Home.Command(TEXT("dye"), TEXT("Tyrian"))
            && Home.Tesserae == 60, TEXT("class silk can be reselected, global silk still requires purchase"))) return false;
        if (!Test(Home.ApplyNight(Reentry, 0) && Home.SwitchSlot(ImportSlot) && Home.SwitchSlot(Default)
            && !Home.ApplyNight(Entry, 0) && !Home.ApplyNight(Reentry, 0) && Home.Tesserae == 65
            && Home.Current().Name == TEXT("Original") && Home.Current().XP == 46 && Home.Current().Bag.Num() == 4
            && Home.Roster.Num() == 2 && Home.Roster[1].Look.FindRef(TEXT("dye")) == TEXT("Ochre") && Home.Dyes.Contains(TEXT("Tyrian"))
            && Home.Receipts == TArray<FString>{Entry.Id, Reentry.Id} && Home.Last.Id == Reentry.Id
            && PreferredSlot() == ImportSlot, TEXT("same-night GUID_33 and GUID_34 each pay once across reload"))) return false;

        const FString BrokenSlot = TEXT("Damaged");
        for (const TCHAR* Name : {TEXT("UI_51"), TEXT("UIQA"), TEXT("Inputs_51_8"), TEXT("TestA"), TEXT("bad.name")})
            if (!FFileHelper::SaveStringToFile(TEXT("{}"), *SlotPath(Name))) return Test(false, TEXT("prepare hidden slots"));
        if (!Test(FFileHelper::SaveStringToFile(TEXT("{}"), *SlotPath(BrokenSlot))
            && FFileHelper::SaveStringToFile(TEXT("{"), *(SlotPath(BrokenSlot) + TEXT(".bak")))
            && FFileHelper::SaveStringToFile(TEXT("{"), *(SlotPath(TEXT("Orphan")) + TEXT(".tmp")))
            && Files.Delete(*SlotPath(ImportSlot), true, false, true)
            && ListSlots() == TArray<FString>{Default, BrokenSlot, ImportSlot, FullSlot}
            && PreferredSlot() == ImportSlot, TEXT("list player slots once, include backup-only, omit QA and temporary files"))) return false;
        const FString Before = Snapshot();
        const int32 HomeRevision = Home.Revision;
        if (!Test(!Before.IsEmpty() && !Home.SwitchSlot(TEXT("../bad")) && !Home.SwitchSlot(Slot)
            && !Home.SwitchSlot(TEXT("Missing")) && !Home.SwitchSlot(BrokenSlot) && !Home.ImportBrowserJson(Json, ImportSlot)
            && Home.CurrentSlot() == Default && Home.Revision == HomeRevision && Home.Current().Name == TEXT("Original")
            && !Home.bSaveFailed && !Home.bLoadFailed && !Home.bRecovered && PreferredSlot() == ImportSlot
            && Before.Equals(Snapshot(), ESearchCase::CaseSensitive),
            TEXT("failed switches preserve active profile, all files and preference"))) return false;

        // Nothing about a slot that cannot be opened is editable, so nothing
        // made at the title can disappear later. Every way out is offered.
        FVigilProfile Temporary;
        TArray<FString> Others = ListSlots();
        Others.Remove(BrokenSlot);
        if (!Test(!Temporary.LoadForSlot(BrokenSlot) && Temporary.bLoadFailed && Temporary.IsUnavailable() && !Temporary.bSaveFailed
            && Temporary.Issue == EVigilProfileIssue::Damaged && FString(Temporary.IssueText()) == TEXT("damaged")
            && !Temporary.Message.IsEmpty() && Temporary.CurrentSlot() == BrokenSlot && Temporary.Roster.Num() == 1
            && !Temporary.Command(TEXT("rename"), TEXT("Unsaved")) && !Temporary.Command(TEXT("setting"), TEXT("master 0.2"))
            && !Temporary.ApplyNight(Entry, 0) && Temporary.Receipts.IsEmpty() && !Temporary.Save() && !Temporary.Retry()
            && !Temporary.Reload() && !Temporary.Reload(true) && !Temporary.RememberSlot() && !Temporary.SaveAs(TEXT("Copy"))
            && Temporary.Current().Name == TEXT("Martim Anes") && Temporary.bLoadFailed && !Temporary.Message.IsEmpty()
            && Temporary.FallbackSlots() == Others && Others.Num() == 3 && Others[0] == Default
            && !Temporary.SwitchSlot(TEXT("Missing")) && !Temporary.SwitchSlot(Slot) && !Temporary.CreateSlot(BrokenSlot)
            && !Temporary.CreateSlot(TEXT("QA_new")) && !Temporary.CreateSlot(Default) && !Temporary.CreateSlot(TEXT("../bad"))
            && Temporary.bLoadFailed && Temporary.CurrentSlot() == BrokenSlot && Temporary.Issue == EVigilProfileIssue::Damaged
            && Before.Equals(Snapshot(), ESearchCase::CaseSensitive),
            TEXT("an unavailable slot refuses every edit and is never written"))) return false;
        if (!Test(Temporary.SwitchSlot(Default) && !Temporary.bLoadFailed && Temporary.Issue == EVigilProfileIssue::None
            && Temporary.CurrentSlot() == Default && Temporary.Current().Name == TEXT("Original")
            && Temporary.Revision == HomeRevision && Before.Equals(Snapshot(), ESearchCase::CaseSensitive),
            TEXT("an unavailable slot falls back to another saved profile"))) return false;

        if (!Test(Home.SwitchSlot(ImportSlot) && Home.bRecovered && Home.ComputeStats().Gear == Build.Gear
            && Before.Equals(Snapshot(), ESearchCase::CaseSensitive) && Home.Save() && !Home.bBackupFailed
            && Home.SwitchSlot(ImportSlot) && !Home.bRecovered && Home.SwitchSlot(Default)
            && Home.Current().Name == TEXT("Original") && PreferredSlot() == ImportSlot
            && Home.RememberSlot() && PreferredSlot() == Default, TEXT("read-only switch recovery, repair on save, remember Default"))) return false;
        for (const TCHAR* InvalidName : {TEXT("../bad"), TEXT("Missing"), TEXT("QA_123"), TEXT("TestA"),
            TEXT("1234567890123456789012345678901234567890123456789")})
        {
            if (!FFileHelper::SaveStringToFile(InvalidName, *PreferencePath()) || PreferredSlot() != Default)
                return Test(false, TEXT("invalid preference fallback"));
        }
        if (!Test(Import.RememberSlot() && PreferredSlot() == ImportSlot && Home.LoadForSlot(Default)
            && PreferredSlot() == ImportSlot, TEXT("invalid preferences fall back, ordinary loads never change preference"))) return false;

        // The title's last resort. The damaged files are still exactly what
        // the player had, beside a new profile that works.
        const FString Fresh = UnusedSlotName();
        FString Body;
        if (!Test(Fresh == TEXT("Vigil") && UnusedSlotName(Default) == TEXT("Default_2") && UnusedSlotName(TEXT("QA_x")) == Fresh
            && UnusedSlotName(TEXT("../bad")) == Fresh && !Temporary.LoadForSlot(BrokenSlot) && Temporary.CreateSlot(Fresh)
            && !Temporary.bLoadFailed && !Temporary.bSaveFailed && Temporary.CurrentSlot() == Fresh && Temporary.Revision == 1
            && Temporary.Roster.Num() == 1 && Temporary.Tesserae == 100 && HasSlot(Fresh) && UnusedSlotName() == TEXT("Vigil_2")
            && !Temporary.bBackupFailed && Temporary.RememberSlot() && PreferredSlot() == Fresh
            && Temporary.Command(TEXT("rename"), TEXT("Newcomer")) && Home.SwitchSlot(Fresh)
            && Home.Current().Name == TEXT("Newcomer") && Home.Revision == 2
            && FFileHelper::LoadFileToString(Body, *SlotPath(BrokenSlot)) && Body == TEXT("{}")
            && FFileHelper::LoadFileToString(Body, *(SlotPath(BrokenSlot) + TEXT(".bak"))) && Body == TEXT("{")
            && Quarantined(SlotPath(BrokenSlot)).IsEmpty() && Quarantined(SlotPath(BrokenSlot) + TEXT(".bak")).IsEmpty()
            && ListSlots() == TArray<FString>{Default, BrokenSlot, ImportSlot, FullSlot, Fresh},
            TEXT("a new profile starts in an unused slot beside the damaged one"))) return false;
    }

    const TCHAR* Heroes[] = {TEXT("martim"), TEXT("toxotes"), TEXT("kandelaptes"), TEXT("varangian"),
        TEXT("spatharios"), TEXT("melodos"), TEXT("alchemist")};
    const TCHAR* First[] = {TEXT("frugal_guard"), TEXT("farsight"), TEXT("slow_burn"), TEXT("oak_haft"),
        TEXT("quick_parry"), TEXT("ring_outward"), TEXT("deep_well")};
    for (int32 I = 0; I < 7; ++I)
    {
        if (!A.SelectHero(Heroes[I]) || A.Current().Bag[0].Id != WeaponId(Heroes[I], 0)
            || A.PathsFor(Heroes[I]).Num() != 3 || A.PathsFor(Heroes[I])[0].Tiles[0].Id != First[I])
            return Test(false, TEXT("hero-specific equipment and talents"));
    }
    const FString Healthy = Snapshot();
    if (!Test(A.Command(TEXT("create"), TEXT("martim Isaac")) && A.Roster.Num() == 8
        && A.Command(TEXT("active"), TEXT("0"))
        && !A.CanLoad(2) && A.Save() && !A.bBackupFailed,
        TEXT("seven kits, 105 talents, eight fighters and a sold snapshot piece"))) return false;
    const FString Settled = Snapshot();
    const int32 SettledRevision = A.Revision;
    if (!Test(!Healthy.Equals(Settled, ESearchCase::CaseSensitive) && A.Save() && A.Retry() && A.Reload()
        && A.Revision == SettledRevision && !A.bSaveFailed && Settled.Equals(Snapshot(), ESearchCase::CaseSensitive),
        TEXT("saving, retrying or reloading a session that is already on disk writes nothing"))) return false;
    FVigilProfileData Broken = A;
    Broken.Roster[0].Bag[0].UID = Broken.Roster[1].Bag[0].UID;
    if (!Test(!A.Valid(Broken), TEXT("reject duplicate gear IDs"))) return false;
    Broken = A;
    Broken.Roster[0].Builds[0].Tiles[0] = 6;
    if (!Test(!A.Valid(Broken), TEXT("reject invalid saved tiles"))) return false;
    Broken = A;
    Broken.Roster[0].Builds[0].Equipped.Add(TEXT("body"), Broken.Roster[1].Bag[1].UID);
    if (!Test(!A.Valid(Broken), TEXT("reject another fighter's bound gear in a snapshot"))) return false;
    const FObject Invalid = Encode(A);
    Invalid->SetNumberField(TEXT("tesserae"), 10.5);
    FVigilProfileData Rejected;
    if (!Test(!Decode(Invalid, Rejected), TEXT("reject fractional currency"))) return false;
    FString Prior;
    if (!Test(FFileHelper::LoadFileToString(Prior, *Main) && A.Command(TEXT("setting"), TEXT("master 0.37"))
        && FFileHelper::SaveStringToFile(Prior, *Main) && B.LoadForSlot(Slot) && B.bRecovered
        && B.Revision == A.Revision && Near(B.Settings.Master, .37f) && B.Save(),
        TEXT("newer backup wins after an interrupted write"))) return false;
    if (!Test(FFileHelper::SaveStringToFile(TEXT("{"), *Main) && B.LoadForSlot(Slot) && B.bRecovered
        && B.Roster.Num() == 8 && !B.ApplyNight(Win) && Quarantined(Main).IsEmpty() && B.Save() && !B.bBackupFailed
        && Quarantined(Main) == TEXT("{") && Quarantined(Backup).IsEmpty() && A.LoadForSlot(Slot) && !A.bRecovered,
        TEXT("corrupt primary recovery, idempotency and mirror repair that sets the bad copy aside"))) return false;
    FString Preserved;
    if (!Test(FFileHelper::SaveStringToFile(TEXT("{}"), *Main) && FFileHelper::SaveStringToFile(TEXT("{}"), *Backup)
        && !B.LoadForSlot(Slot) && B.bLoadFailed && !B.bSaveFailed && B.Issue == EVigilProfileIssue::Damaged
        && !B.Save() && !B.Command(TEXT("rename"), TEXT("Lost")) && !B.Retry() && B.Current().Name == TEXT("Martim Anes")
        && FFileHelper::LoadFileToString(Preserved, *Main) && Preserved == TEXT("{}")
        && FFileHelper::LoadFileToString(Preserved, *Backup) && Preserved == TEXT("{}"),
        TEXT("two invalid files are preserved for recovery"))) return false;
    // The same files went bad underneath a session that was already open. Its
    // state is saved beside them: both are set aside, neither is overwritten.
    if (!Test(A.Command(TEXT("rename"), TEXT("Survivor")) && !A.bSaveFailed && !A.bBackupFailed
        && Quarantined(Main) == TEXT("{|{}") && Quarantined(Backup) == TEXT("{}")
        && B.Retry() && !B.bLoadFailed && B.Issue == EVigilProfileIssue::None && B.Current().Name == TEXT("Survivor")
        && B.Revision == A.Revision && B.Roster.Num() == 8 && !B.bRecovered,
        TEXT("an open session is saved beside files that went bad, and a retry then opens it"))) return false;

    if (!Test(IsReservedSlot(TEXT("QA_1")) && IsReservedSlot(TEXT("ui_menu")) && IsReservedSlot(TEXT("Inputs_51_8"))
        && !IsReservedSlot(TEXT("UIQA")) && !IsReservedSlot(TEXT("TestA")) && !IsReservedSlot(TEXT("Default"))
        && !IsReservedSlot(TEXT("QA_../x")) && !IsReservedSlot(FString()) && IsPlayerSlot(TEXT("Default"))
        && IsPlayerSlot(TEXT("Second-save_2")) && !IsPlayerSlot(TEXT("QA_1")) && !IsPlayerSlot(TEXT("UIQA"))
        && !IsPlayerSlot(TEXT("TestA")) && !IsPlayerSlot(TEXT("bad.name")) && IsValidSlotName(TEXT("UIQA"))
        && !IsValidSlotName(FString()) && !IsValidSlotName(TEXT("a b"))
        && SaveRootPath() == FPaths::ConvertRelativePathToFull(Root) && !FPaths::IsRelative(SaveRootPath()),
        TEXT("reserved and player slot names and the absolute save root"))) return false;

    // Native saves written before an action or option existed, or after one
    // was retired. Only what has a safe default is restored, in memory.
    const auto Options0 = [](const FObject& Obj) { return Object(Obj->TryGetField(TEXT("settings"))); };
    const auto Keys0 = [&](const FObject& Obj) { return Object(Options0(Obj)->TryGetField(TEXT("keys"))); };
    const auto Fighter0 = [](const FObject& Obj, int32 Index) { return Object((*Array(Obj, TEXT("roster")))[Index]); };
    const auto Look0 = [&](const FObject& Obj, int32 Index) { return Object(Fighter0(Obj, Index)->TryGetField(TEXT("look"))); };
    const auto Store = [&](const FObject& Obj, const FString& Target, FString& Text)
    {
        return FJsonSerializer::Serialize(Obj.ToSharedRef(), TJsonWriterFactory<>::Create(&Text))
            && FFileHelper::SaveStringToFile(Text, *SlotPath(Target), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    };
    {
        // Exercise the public commands under the same isolated root as the
        // recovery tests. No real slot, preferred selection or pad required.
        const FString AccessSlot = TEXT("QA_") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
        const FString WebSlot = AccessSlot + TEXT("_web");
        const FObject V1 = Encode(FVigilProfile());
        V1->SetObjectField(TEXT("settings"), PreAccessSettings());
        Keys0(V1)->SetStringField(TEXT("attack"), TEXT("T"));
        FString Raw, DiskText;
        FVigilProfile Player, Restored;
        if (!Test(Store(V1, AccessSlot, Raw) && Player.LoadForSlot(AccessSlot) && !Player.bRepaired
            && Player.Settings.Keys.FindRef(TEXT("attack")) == TEXT("T") && Near(Player.Settings.StickSensitivity, .63f)
            && FFileHelper::LoadFileToString(DiskText, *SlotPath(AccessSlot)) && Raw.Equals(DiskText, ESearchCase::CaseSensitive)
            && !Files.FileExists(*(SlotPath(AccessSlot) + TEXT(".bak"))),
            TEXT("original native controls migrate without writing"))) return false;

        const FString Unchanged = Snapshot();
        const int32 PriorRevision = Player.Revision;
        if (!Test(!Player.Command(TEXT("padbind"), TEXT("Gamepad_LeftShoulder Gamepad_LeftTriggerAxis"))
            && !Player.Command(TEXT("padbind"), TEXT("Gamepad_Special_Right Gamepad_RightTrigger"))
            && !Player.Command(TEXT("padbind"), TEXT("Gamepad_RightTrigger Gamepad_FaceButton_Bottom"))
            && !Player.Command(TEXT("padbind"), TEXT("Gamepad_LeftShoulder"))
            && !Player.Command(TEXT("padbind"), TEXT("Gamepad_LeftShoulder Gamepad_RightTrigger extra"))
            && !Player.Command(TEXT("padreset"), TEXT("extra")) && !Player.Command(TEXT("bind"), TEXT("heavy Gamepad_LeftTrigger"))
            && !Player.Command(TEXT("setting"), TEXT("rumble -0.01")) && !Player.Command(TEXT("setting"), TEXT("rumble 1.01"))
            && !Player.Command(TEXT("setting"), TEXT("deadZone 0.039")) && !Player.Command(TEXT("setting"), TEXT("deadZone 0.351"))
            && !Player.Command(TEXT("setting"), TEXT("stickSensitivity 0.09")) && !Player.Command(TEXT("setting"), TEXT("stickSensitivity 3.1"))
            && !Player.Command(TEXT("setting"), TEXT("gentleTiming maybe")) && Player.Revision == PriorRevision
            && !Unchanged.IsEmpty() && Unchanged.Equals(Snapshot(), ESearchCase::CaseSensitive),
            TEXT("invalid controls leave every file and revision unchanged"))) return false;
        if (!Test(Player.Command(TEXT("setting"), TEXT("sensitivity 1.75")) && Near(Player.Settings.StickSensitivity, .63f)
            && Player.Command(TEXT("setting"), TEXT("stickSensitivity 3")) && Player.Command(TEXT("setting"), TEXT("deadZone 0.04"))
            && Player.Command(TEXT("setting"), TEXT("rumble 0.7"))
            && Player.Command(TEXT("setting"), TEXT("toggleCharge")) && Player.Command(TEXT("setting"), TEXT("toggleInteract 1"))
            && Player.Command(TEXT("setting"), TEXT("gentleTiming true")) && Player.Command(TEXT("setting"), TEXT("captions 1"))
            && Player.Command(TEXT("setting"), TEXT("autoRelock 1")) && Player.Command(TEXT("bind"), TEXT("heavy Y"))
            && Player.Command(TEXT("padbind"), TEXT("Gamepad_LeftShoulder Gamepad_FaceButton_Top"))
            && Player.Command(TEXT("padbind"), TEXT("Gamepad_RightTrigger Gamepad_FaceButton_Top"))
            && !Player.bSaveFailed && Restored.LoadForSlot(AccessSlot) && !Restored.bRepaired && !Restored.bRecovered,
            TEXT("independent mouse and stick, charge and pad settings save and reopen"))) return false;
        const FVigilSettings Saved = Restored.Settings, Defaults;
        if (!Test(Saved.bToggleCharge && Saved.bToggleInteract && Saved.bGentleTiming && Saved.bCaptions && Saved.bAutoRelock
            && Near(Saved.Sensitivity, 1.75f) && Near(Saved.StickSensitivity, 3.f) && Near(Saved.DeadZone, .04f) && Near(Saved.Rumble, .7f)
            && Saved.Keys.FindRef(TEXT("heavy")) == TEXT("Y") && Saved.Keys.FindRef(TEXT("attack")) == TEXT("T")
            && Saved.PadKeys.FindRef(TEXT("Gamepad_RightTrigger")) == TEXT("Gamepad_FaceButton_Top")
            && Saved.PadKeys.FindRef(TEXT("Gamepad_LeftShoulder")) == TEXT("Gamepad_RightTrigger")
            && Saved.PadKeys.FindRef(TEXT("Gamepad_FaceButton_Top")) == TEXT("Gamepad_LeftShoulder")
            && Restored.Command(TEXT("resetkeys")) && Restored.Settings.Keys.OrderIndependentCompareEqual(Defaults.Keys)
            && Restored.Settings.PadKeys.OrderIndependentCompareEqual(Saved.PadKeys) && Restored.Settings.bToggleCharge
            && Restored.Command(TEXT("bind"), TEXT("heavy H")) && Restored.Command(TEXT("padreset"))
            && Restored.Settings.PadKeys.OrderIndependentCompareEqual(Defaults.PadKeys)
            && Restored.Settings.Keys.FindRef(TEXT("heavy")) == TEXT("H") && Restored.Settings.bGentleTiming,
            TEXT("chained physical swaps persist and keyboard and pad resets stay separate"))) return false;
        FString DefaultText, ResetText;
        if (!Test(Restored.Command(TEXT("padbind"), TEXT("Gamepad_LeftTrigger Gamepad_RightTrigger"))
            && Restored.Command(TEXT("setting"), TEXT("stickSensitivity 0.1")) && Restored.Command(TEXT("setting"), TEXT("deadZone 0.35"))
            && Restored.Command(TEXT("resetsettings")) && !Restored.bSaveFailed && Player.LoadForSlot(AccessSlot)
            && FJsonSerializer::Serialize(WriteSettings(Defaults).ToSharedRef(), TJsonWriterFactory<>::Create(&DefaultText))
            && FJsonSerializer::Serialize(WriteSettings(Player.Settings).ToSharedRef(), TJsonWriterFactory<>::Create(&ResetText))
            && DefaultText.Equals(ResetText, ESearchCase::CaseSensitive), TEXT("restore defaults persists all controls"))) return false;

        Raw.Reset();
        Options0(V1)->SetNumberField(TEXT("sensitivity"), .05);
        Keys0(V1)->SetStringField(TEXT("attack"), TEXT("KeyT"));
        Keys0(V1)->SetStringField(TEXT("lock"), TEXT("KeyZ"));
        Keys0(V1)->SetStringField(TEXT("r"), TEXT("KeyZ"));
        Keys0(V1)->SetStringField(TEXT("sprint"), TEXT("ShiftRight"));
        if (!Test(FJsonSerializer::Serialize(V1.ToSharedRef(), TJsonWriterFactory<>::Create(&Raw))
            && Player.ImportBrowserJson(Raw, WebSlot) && Restored.LoadForSlot(WebSlot) && !Restored.bRepaired
            && Near(Restored.Settings.Sensitivity, .1f) && Near(Restored.Settings.StickSensitivity, .1f)
            && Restored.Settings.Keys.FindRef(TEXT("attack")) == TEXT("T") && Restored.Settings.Keys.FindRef(TEXT("heavy")) != TEXT("T")
            && Restored.Settings.Keys.FindRef(TEXT("sprint")) == TEXT("RightShift")
            && Restored.Settings.Keys.FindRef(TEXT("lock")) == TEXT("Tab") && Restored.Settings.Keys.FindRef(TEXT("r")) == TEXT("R")
            && Restored.Settings.PadKeys.OrderIndependentCompareEqual(Defaults.PadKeys),
            TEXT("browser conflict repair preserves KeyT and inherits the clamped sensitivity"))) return false;
        Raw.Reset();
        V1->SetNumberField(TEXT("tesserae"), .5);
        const FString RejectedSlot = AccessSlot + TEXT("_bad");
        if (!Test(FJsonSerializer::Serialize(V1.ToSharedRef(), TJsonWriterFactory<>::Create(&Raw))
            && !Player.ImportBrowserJson(Raw, RejectedSlot) && !SlotOccupied(RejectedSlot) && Player.CurrentSlot() == WebSlot,
            TEXT("legacy controls never bypass browser progression validation"))) return false;
    }
    {
        const FString OldSlot = TEXT("QA_old");
        const FObject Old = Encode(A);
        Options0(Old)->RemoveField(TEXT("master"));
        Options0(Old)->RemoveField(TEXT("invert"));
        Options0(Old)->RemoveField(TEXT("quality"));
        Keys0(Old)->RemoveField(TEXT("flask"));
        Keys0(Old)->RemoveField(TEXT("interact"));
        Keys0(Old)->SetStringField(TEXT("lock"), TEXT("G"));
        Keys0(Old)->SetStringField(TEXT("retired"), TEXT("Mouse9"));
        FString Text, OnDisk;
        FVigilProfile Loaded, Again;
        if (!Test(Store(Old, OldSlot, Text) && Loaded.LoadForSlot(OldSlot) && !Loaded.bLoadFailed && Loaded.bRepaired
            && !Loaded.bRecovered && !Loaded.bSaveFailed && !Loaded.Message.IsEmpty() && Loaded.Settings.IsValid()
            && Loaded.Settings.Keys.Num() == 15 && Loaded.Settings.Keys.FindRef(TEXT("heavy")) == TEXT("T")
            && Loaded.Settings.Keys.FindRef(TEXT("flask")) == TEXT("F")
            && Loaded.Settings.Keys.FindRef(TEXT("interact")) == TEXT("Tab") && Loaded.Settings.Keys.FindRef(TEXT("lock")) == TEXT("G")
            && Loaded.Settings.Keys.FindRef(TEXT("dodge")) == TEXT("Q") && Loaded.Settings.Keys.FindRef(TEXT("q")) == TEXT("SpaceBar")
            && Near(Loaded.Settings.Master, .85f) && !Loaded.Settings.bInvert && Loaded.Settings.Quality == TEXT("high")
            && Near(Loaded.Settings.UIScale, 1.15f) && Loaded.Settings.bColourBlind && Loaded.Roster.Num() == 8
            && Loaded.Revision == A.Revision && Loaded.Tesserae == A.Tesserae && Loaded.Receipts == A.Receipts
            && FFileHelper::LoadFileToString(OnDisk, *SlotPath(OldSlot)) && OnDisk.Equals(Text, ESearchCase::CaseSensitive)
            && !Files.FileExists(*(SlotPath(OldSlot) + TEXT(".bak"))),
            TEXT("a save without a newer binding or setting loads with free defaults and is not rewritten"))) return false;
        if (!Test(Loaded.Command(TEXT("setting"), TEXT("music 0.5")) && !Loaded.bRepaired && !Loaded.bSaveFailed
            && Again.LoadForSlot(OldSlot) && !Again.bRepaired && !Again.bRecovered && Again.Revision == A.Revision + 1
            && Again.Settings.Keys.FindRef(TEXT("interact")) == TEXT("Tab") && Again.Settings.Keys.FindRef(TEXT("lock")) == TEXT("G")
            && Near(Again.Settings.Music, .5f) && FFileHelper::LoadFileToString(OnDisk, *SlotPath(OldSlot))
            && !OnDisk.Contains(TEXT("retired")) && OnDisk.Contains(TEXT("interact")),
            TEXT("the next ordinary save writes the completed bindings and drops the retired one"))) return false;

        const FString WornSlot = TEXT("QA_worn");
        const FObject Worn = Encode(A);
        Look0(Worn, 0)->SetStringField(TEXT("hair"), TEXT("Mohawk"));
        Look0(Worn, 0)->RemoveField(TEXT("voice"));
        Look0(Worn, 0)->SetStringField(TEXT("scar"), TEXT("Left cheek"));
        Look0(Worn, 1)->SetStringField(TEXT("dye"), TEXT("Saffron"));
        Look0(Worn, 2)->SetStringField(TEXT("dye"), TEXT("Tyrian"));
        TArray<FString> Silks = A.Dyes;
        Silks.Add(TEXT("Saffron"));
        Worn->SetArrayField(TEXT("dyes"), WriteStrings(Silks));
        FVigilProfile Dressed;
        if (!Test(A.Roster[0].Look.FindRef(TEXT("hair")) == TEXT("Silver braid") && A.Roster[1].Hero == TEXT("toxotes")
            && A.Roster[2].Hero == TEXT("kandelaptes") && A.Dyes.Contains(TEXT("Peacock")) && !A.Dyes.Contains(TEXT("Tyrian"))
            && Store(Worn, WornSlot, Text) && Dressed.LoadForSlot(WornSlot) && Dressed.bRepaired && !Dressed.bLoadFailed
            && Dressed.Roster[0].Look.Num() == 6 && Dressed.Roster[0].Look.FindRef(TEXT("hair")) == TEXT("Iron grey")
            && Dressed.Roster[0].Look.FindRef(TEXT("voice")) == TEXT("Gravel") && !Dressed.Roster[0].Look.Contains(TEXT("scar"))
            && Dressed.Roster[0].Look.FindRef(TEXT("dye")) == TEXT("Peacock") && Dressed.Roster[0].Look.FindRef(TEXT("skin")) == TEXT("Olive")
            && Dressed.Roster[1].Look.FindRef(TEXT("dye")) == TEXT("Indigo") && Dressed.Roster[2].Look.FindRef(TEXT("dye")) == TEXT("Ochre")
            && Dressed.Roster[3].Look.Num() == 6 && Dressed.Dyes == A.Dyes && Dressed.Valid(Dressed)
            && Dressed.Roster[0].Bag.Num() == A.Roster[0].Bag.Num() && Dressed.ComputeStats(Dressed.Roster[0]).Gear == Build.Gear
            && Dressed.Tesserae == A.Tesserae && Dressed.Settings.Keys.FindRef(TEXT("dodge")) == TEXT("Q")
            && FFileHelper::LoadFileToString(OnDisk, *SlotPath(WornSlot)) && OnDisk.Equals(Text, ESearchCase::CaseSensitive),
            TEXT("retired looks, unowned silks and removed dyes fall back to the class without losing progress"))) return false;

        // The same latitude never reaches a browser import.
        FString Strange, Short;
        const FObject Odd = Encode(A), Thin = Encode(A);
        Look0(Odd, 0)->SetStringField(TEXT("hair"), TEXT("Mohawk"));
        Look0(Thin, 0)->RemoveField(TEXT("voice"));
        FVigilProfile Importer;
        if (!Test(FJsonSerializer::Serialize(Odd.ToSharedRef(), TJsonWriterFactory<>::Create(&Strange))
            && FJsonSerializer::Serialize(Thin.ToSharedRef(), TJsonWriterFactory<>::Create(&Short))
            && !Importer.ImportBrowserJson(Strange, TEXT("Strict")) && !Importer.ImportBrowserJson(Short, TEXT("Strict"))
            && !Importer.ImportBrowserJson(Text, TEXT("Strict")) && !SlotOccupied(TEXT("Strict")),
            TEXT("a browser import still rejects unknown looks, missing fields and unknown silks"))) return false;

        // Whatever is present must still be exactly right.
        const auto Accepts = [&](TFunctionRef<void(const FObject&)> Change)
        {
            const FObject Sample = Encode(A);
            Change(Sample);
            FVigilProfileData Data;
            return Decode(Sample, Data) && (A.Valid(Data) || (A.Repair(Data) && A.Valid(Data)));
        };
        const FString Long = FString::ChrN(MaxOptionText + 1, TEXT('x'));
        if (!Test(Accepts([](const FObject&) {})
            && !Accepts([&](const FObject& Obj) { Look0(Obj, 0)->SetNumberField(TEXT("hair"), 3); })
            && !Accepts([&](const FObject& Obj) { Look0(Obj, 0)->SetStringField(TEXT("hair"), Long); })
            && !Accepts([&](const FObject& Obj) { for (int32 I = 0; I < MaxLookFields; ++I) Look0(Obj, 0)->SetStringField(FString::Printf(TEXT("old%d"), I), TEXT("x")); })
            && !Accepts([&](const FObject& Obj) { Fighter0(Obj, 0)->RemoveField(TEXT("look")); })
            && !Accepts([&](const FObject& Obj) { Fighter0(Obj, 1)->SetStringField(TEXT("hero"), TEXT("janissary")); })
            && !Accepts([&](const FObject& Obj) { Object((*Array(Fighter0(Obj, 0), TEXT("bag")))[2])->SetStringField(TEXT("id"), TEXT("halberd9")); }),
            TEXT("malformed looks, unknown classes and unknown gear are still rejected"))) return false;
        if (!Test(!Accepts([&](const FObject& Obj) { Keys0(Obj)->SetNumberField(TEXT("retired"), 7); })
            && !Accepts([&](const FObject& Obj) { Keys0(Obj)->SetStringField(TEXT("retired"), Long); })
            && !Accepts([&](const FObject& Obj) { Keys0(Obj)->SetStringField(TEXT("attack"), TEXT("Z")); Keys0(Obj)->SetStringField(TEXT("lock"), TEXT("Z")); })
            && !Accepts([&](const FObject& Obj) { Keys0(Obj)->SetStringField(TEXT("forward"), TEXT("Escape")); })
            && !Accepts([&](const FObject& Obj) { Keys0(Obj)->SetNumberField(TEXT("forward"), 87); })
            && !Accepts([&](const FObject& Obj) { for (int32 I = 0; I < MaxSavedKeys; ++I) Keys0(Obj)->SetStringField(FString::Printf(TEXT("old%d"), I), TEXT("Z")); })
            && !Accepts([&](const FObject& Obj) { Options0(Obj)->RemoveField(TEXT("keys")); })
            && !Accepts([&](const FObject& Obj) { Options0(Obj)->SetNumberField(TEXT("uiScale"), 2); })
            && !Accepts([&](const FObject& Obj) { Options0(Obj)->SetStringField(TEXT("music"), TEXT("0.2")); })
            && !Accepts([&](const FObject& Obj) { Options0(Obj)->SetNumberField(TEXT("invert"), 1); })
            && !Accepts([&](const FObject& Obj) { Options0(Obj)->SetStringField(TEXT("quality"), TEXT("extreme")); })
            && !Accepts([&](const FObject& Obj) { Obj->RemoveField(TEXT("settings")); }),
            TEXT("malformed bindings and out-of-range settings are still rejected"))) return false;
        const auto Dyed = [&](TArray<FString> Colours)
        {
            return Accepts([&](const FObject& Obj) { Obj->SetArrayField(TEXT("dyes"), WriteStrings(Colours)); });
        };
        if (!Test(Dyed({TEXT("Madder"), TEXT("Ochre"), TEXT("Pine"), TEXT("Peacock"), TEXT("Saffron")})
            && !Dyed({TEXT("Madder"), TEXT("Ochre"), TEXT("Pine"), TEXT("Peacock"), TEXT("Madder")})
            && !Dyed({TEXT("Madder"), TEXT("Ochre"), TEXT("Peacock")})
            && !Dyed({TEXT("Madder"), TEXT("Ochre"), TEXT("Pine"), TEXT("Peacock"), Long})
            && !Dyed({TEXT("Madder"), TEXT("Ochre"), TEXT("Pine"), TEXT("Peacock"), FString()})
            && !Accepts([&](const FObject& Obj) { FArray Mixed = WriteStrings(A.Dyes); Mixed.Add(MakeShared<FJsonValueNumber>(5)); Obj->SetArrayField(TEXT("dyes"), MoveTemp(Mixed)); }),
            TEXT("a removed silk is dropped, duplicate, missing and malformed silks are still rejected"))) return false;
    }

    // A disk that refuses writes. The session keeps every valid change, and
    // nothing on disk moves until the same revision can be written.
    const FString DiskSlot = TEXT("QA_disk");
    const FString DiskMain = SlotPath(DiskSlot), DiskBackup = DiskMain + TEXT(".bak");
    FVigilProfile W, V;
    FVigilNightResult Kept;
    Kept.Id = TEXT("kept_1");
    Kept.Outcome = TEXT("rang_out");
    Kept.Banked = 7;
    Kept.XP = 10;
    if (!Test(W.LoadForSlot(DiskSlot) && W.Command(TEXT("rename"), TEXT("First")) && W.Revision == 1 && BlockWrites(DiskSlot, true),
        TEXT("prepare a slot whose disk refuses writes"))) return false;
    FString Frozen = Snapshot();
    if (!Test(!Frozen.IsEmpty() && W.Command(TEXT("rename"), TEXT("Second")) && W.bSaveFailed && W.HasPendingEdits() && !W.bLoadFailed
        && W.Issue == EVigilProfileIssue::Write && FString(W.IssueText()) == TEXT("write") && !W.Message.IsEmpty() && W.Revision == 1
        && W.Current().Name == TEXT("Second") && W.ApplyNight(Kept, 0) && W.Tesserae == 107 && W.Receipts.Contains(Kept.Id)
        && !W.ApplyNight(Kept, 0) && !W.Save() && W.bSaveFailed && !W.Retry() && W.Issue == EVigilProfileIssue::Write
        && V.LoadForSlot(DiskSlot) && V.Current().Name == TEXT("First") && V.Revision == 1 && V.Receipts.IsEmpty()
        && Frozen.Equals(Snapshot(), ESearchCase::CaseSensitive),
        TEXT("a failed write keeps edits and a night's reward in memory and leaves the save untouched"))) return false;
    if (!Test(!W.SwitchSlot(TEXT("Default")) && !W.ImportBrowserJson(Json, TEXT("NewSlot")) && !W.CreateSlot(TEXT("NewSlot"))
        && !W.Reload() && W.CurrentSlot() == DiskSlot && W.Current().Name == TEXT("Second") && W.bSaveFailed
        && W.Receipts.Contains(Kept.Id) && !SlotOccupied(TEXT("NewSlot")) && Frozen.Equals(Snapshot(), ESearchCase::CaseSensitive),
        TEXT("switch and import protect pending session changes"))) return false;
    if (!Test(BlockWrites(DiskSlot, false) && W.Retry() && !W.bSaveFailed && W.Issue == EVigilProfileIssue::None && W.Revision == 2
        && !W.bBackupFailed && V.LoadForSlot(DiskSlot) && !V.bRecovered && V.Revision == 2 && V.Current().Name == TEXT("Second")
        && V.Tesserae == 107 && V.Receipts == TArray<FString>{Kept.Id} && !V.ApplyNight(Kept, 0) && !W.ApplyNight(Kept, 0),
        TEXT("a retry writes the pending session once at its own revision and the receipt pays once"))) return false;

    if (!Test(BlockWrites(DiskSlot, true) && W.Command(TEXT("rename"), TEXT("Mine")) && W.bSaveFailed
        && BlockWrites(DiskSlot, false) && V.Command(TEXT("rename"), TEXT("Theirs")) && V.Revision == 3,
        TEXT("prepare a second writer that saved while edits were pending"))) return false;
    Frozen = Snapshot();
    if (!Test(!W.Save() && W.Issue == EVigilProfileIssue::Conflict && W.bSaveFailed && W.Current().Name == TEXT("Mine") && W.Revision == 2
        && W.Command(TEXT("setting"), TEXT("master 0.5")) && W.Issue == EVigilProfileIssue::Conflict && !W.Retry()
        && Frozen.Equals(Snapshot(), ESearchCase::CaseSensitive) && !W.Reload() && W.Current().Name == TEXT("Mine")
        && W.Reload(true) && !W.bSaveFailed && W.Issue == EVigilProfileIssue::None && W.Current().Name == TEXT("Theirs")
        && W.Revision == 3 && Frozen.Equals(Snapshot(), ESearchCase::CaseSensitive),
        TEXT("pending edits are never written over another writer's revision"))) return false;
    if (!Test(BlockWrites(DiskSlot, true) && W.Command(TEXT("rename"), TEXT("Rescued")) && BlockWrites(DiskSlot, false)
        && V.Command(TEXT("rename"), TEXT("Other")) && !W.Save() && W.Issue == EVigilProfileIssue::Conflict
        && !W.SaveAs(TEXT("QA_rescue")) && !W.SaveAs(TEXT("Default")) && W.bSaveFailed && W.CurrentSlot() == DiskSlot
        && W.SaveAs(TEXT("Rescue")) && W.CurrentSlot() == TEXT("Rescue") && !W.bSaveFailed && W.Issue == EVigilProfileIssue::None
        && W.Revision == 1 && W.Current().Name == TEXT("Rescued") && W.Receipts == TArray<FString>{Kept.Id}
        && V.LoadForSlot(DiskSlot) && V.Current().Name == TEXT("Other") && V.Revision == 4
        && W.LoadForSlot(TEXT("Rescue")) && W.Current().Name == TEXT("Rescued"),
        TEXT("a session that cannot be saved in place is kept under a new name"))) return false;

#if PLATFORM_WINDOWS
    {
        // Another program holds the files open. Nothing is rewritten, and the
        // same session carries on once they can be read again.
        FString MainText, BackupText, Now;
        FVigilProfile Locked, Half;
        bool bHeld = FFileHelper::LoadFileToString(MainText, *DiskMain) && FFileHelper::LoadFileToString(BackupText, *DiskBackup);
        {
            TUniquePtr<FArchive> HoldMain(Files.CreateFileWriter(*DiskMain, FILEWRITE_Append));
            bHeld = bHeld && HoldMain && Half.LoadForSlot(DiskSlot) && Half.bRecovered && !Half.bLoadFailed
                && Half.Current().Name == TEXT("Other") && Half.Revision == 4;
            TUniquePtr<FArchive> HoldBackup(Files.CreateFileWriter(*DiskBackup, FILEWRITE_Append));
            bHeld = bHeld && HoldBackup && !Locked.LoadForSlot(DiskSlot) && Locked.bLoadFailed
                && Locked.Issue == EVigilProfileIssue::Unreadable && !Locked.Command(TEXT("rename"), TEXT("Lost")) && !Locked.Save()
                && !Locked.Retry() && Locked.Issue == EVigilProfileIssue::Unreadable && Locked.CurrentSlot() == DiskSlot
                && V.Command(TEXT("rename"), TEXT("Waiting")) && V.bSaveFailed && V.Issue == EVigilProfileIssue::Unreadable
                && !V.Save() && V.Revision == 4;
        }
        if (!Test(bHeld && FFileHelper::LoadFileToString(Now, *DiskMain) && Now.Equals(MainText, ESearchCase::CaseSensitive)
            && FFileHelper::LoadFileToString(Now, *DiskBackup) && Now.Equals(BackupText, ESearchCase::CaseSensitive)
            && Locked.Retry() && !Locked.bLoadFailed && Locked.Issue == EVigilProfileIssue::None && !Locked.bRecovered
            && Locked.Current().Name == TEXT("Other") && Locked.Revision == 4 && V.Retry() && !V.bSaveFailed && V.Revision == 5
            && Locked.Reload() && Locked.Current().Name == TEXT("Waiting") && Locked.Revision == 5,
            TEXT("a save held by another program is retried and recovered without being rewritten"))) return false;
    }
#endif

    {
        // Another Vigil process holds the slot lock.
        FVigilProfile Waiting;
        FVigilNightResult Late = Kept;
        Late.Id = TEXT("kept_2");
        const FString Name = V.Current().Name;
        const int32 Purse = V.Tesserae, Base = V.Revision;
        bTestBusy = true;
        const bool bBusy = !Waiting.LoadForSlot(DiskSlot) && Waiting.bLoadFailed && Waiting.Issue == EVigilProfileIssue::Busy
            && !V.Command(TEXT("rename"), TEXT("Elsewhere")) && !V.bSaveFailed && V.Current().Name == Name
            && V.ApplyNight(Late, 0) && V.bSaveFailed && V.Issue == EVigilProfileIssue::Busy && V.Tesserae == Purse + 7
            && !V.Save() && V.bSaveFailed && V.Revision == Base && !Waiting.Retry() && !V.RememberSlot();
        bTestBusy = false;
        if (!Test(bBusy && Waiting.Retry() && !Waiting.bLoadFailed && Waiting.Revision == Base && !Waiting.Receipts.Contains(Late.Id)
            && V.Save() && !V.bSaveFailed && V.Revision == Base + 1 && Waiting.Reload() && Waiting.Receipts.Contains(Late.Id)
            && Waiting.Tesserae == Purse + 7 && !V.ApplyNight(Late, 0),
            TEXT("a slot held by another Vigil process refuses menu edits, keeps a night's reward and saves it afterwards"))) return false;
    }

    {
        const FString NewerSlot = TEXT("QA_newer");
        const FString NewerMain = SlotPath(NewerSlot), NewerBackup = NewerMain + TEXT(".bak");
        const FObject Future = Encode(A);
        Future->SetNumberField(TEXT("version"), 2);
        FString Text, Now;
        FVigilProfile Present, Next;
        if (!Test(Present.LoadForSlot(NewerSlot) && Present.Command(TEXT("rename"), TEXT("Present")) && Store(Future, NewerSlot, Text)
            && FFileHelper::SaveStringToFile(Text, *NewerBackup, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)
            && Present.Command(TEXT("rename"), TEXT("Changed")) && Present.bSaveFailed && Present.Issue == EVigilProfileIssue::Newer
            && !Present.Save() && !Next.LoadForSlot(NewerSlot) && Next.bLoadFailed && Next.Issue == EVigilProfileIssue::Newer
            && !Next.Command(TEXT("rename"), TEXT("Old")) && !Next.Save() && !Next.Retry()
            && FFileHelper::LoadFileToString(Now, *NewerMain) && Now.Equals(Text, ESearchCase::CaseSensitive)
            && FFileHelper::LoadFileToString(Now, *NewerBackup) && Now.Equals(Text, ESearchCase::CaseSensitive),
            TEXT("a save in a newer format is never opened or replaced"))) return false;

        // Files removed while the game runs are simply written again.
        const FString GoneSlot = TEXT("QA_gone");
        const FString GoneMain = SlotPath(GoneSlot), GoneBackup = GoneMain + TEXT(".bak");
        FVigilProfile Gone, Back;
        if (!Test(Gone.LoadForSlot(GoneSlot) && Gone.Command(TEXT("rename"), TEXT("Stays")) && Gone.Revision == 1
            && Files.Delete(*GoneMain, true, false, true) && Files.Delete(*GoneBackup, true, false, true)
            && !Gone.Reload() && Gone.Current().Name == TEXT("Stays") && !HasSlot(GoneSlot)
            && Gone.Save() && Gone.Revision == 2 && !Gone.bBackupFailed && Files.FileExists(*GoneMain) && Files.FileExists(*GoneBackup)
            && Files.Delete(*GoneMain, true, false, true) && Gone.Command(TEXT("rename"), TEXT("Again")) && Gone.Revision == 3
            && Back.LoadForSlot(GoneSlot) && !Back.bRecovered && Back.Current().Name == TEXT("Again") && Back.Revision == 3,
            TEXT("a session outlives its deleted files and a reload never trades it for an older copy"))) return false;
    }

    {
        // A save put in place from outside can carry the revision this
        // session already has. Only its text shows that it is another save.
        const FString SwapSlot = TEXT("QA_swap");
        const FString SwapBackup = SlotPath(SwapSlot) + TEXT(".bak");
        FVigilProfile Mine, Reader;
        FString Text;
        const auto Plant = [&](const TCHAR* Fighter)
        {
            FVigilProfileData Other = Mine;
            Other.Roster[0].Name = Fighter;
            Text.Reset();
            return Store(Encode(Other), SwapSlot, Text)
                && FFileHelper::SaveStringToFile(Text, *SwapBackup, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
        };
        if (!Test(Mine.LoadForSlot(SwapSlot) && Mine.Command(TEXT("rename"), TEXT("Mine")) && Mine.Revision == 1
            && Plant(TEXT("Theirs")) && Mine.Command(TEXT("setting"), TEXT("master 0.5")) && !Mine.bSaveFailed
            && Mine.Revision == 2 && Mine.Current().Name == TEXT("Theirs") && Near(Mine.Settings.Master, .5f)
            && Reader.LoadForSlot(SwapSlot) && Reader.Revision == 2 && Reader.Current().Name == TEXT("Theirs"),
            TEXT("a save swapped in at the same revision is read before the next edit"))) return false;
        if (!Test(BlockWrites(SwapSlot, true) && Mine.Command(TEXT("rename"), TEXT("Unsaved")) && Mine.bSaveFailed
            && BlockWrites(SwapSlot, false) && Plant(TEXT("Swapped")), TEXT("prepare a swap underneath unsaved edits"))) return false;
        const FString Planted = Snapshot();
        if (!Test(!Planted.IsEmpty() && !Mine.Save() && Mine.Issue == EVigilProfileIssue::Conflict && Mine.bSaveFailed
            && Mine.Current().Name == TEXT("Unsaved") && Mine.Revision == 2 && !Mine.Retry()
            && Planted.Equals(Snapshot(), ESearchCase::CaseSensitive) && Mine.Reload(true) && !Mine.bSaveFailed
            && Mine.Current().Name == TEXT("Swapped") && Mine.Revision == 2
            && Mine.Command(TEXT("rename"), TEXT("After")) && Mine.Revision == 3 && !Mine.bSaveFailed,
            TEXT("unsaved edits are never written over a save swapped in at the same revision"))) return false;
    }

    {
        // The archer wore Pine in this v1 export. Validate what was worn
        // before granting Indigo, then make the new slot usable immediately.
        FVigilProfileData Web = Import;
        Web.Dyes.RemoveSingle(TEXT("Indigo"));
        Web.Roster[1].Look.Add(TEXT("dye"), TEXT("Pine"));
        const FObject Export = Encode(Web);
        FVigilProfile Visitor;
        FString Raw, Forged;
        if (!Test(FJsonSerializer::Serialize(Export.ToSharedRef(), TJsonWriterFactory<>::Create(&Raw))
            && Visitor.ImportBrowserJson(Raw, TEXT("QA_dye_web")) && Visitor.Dyes.Contains(TEXT("Indigo"))
            && Visitor.Tesserae == Web.Tesserae && Visitor.Roster[1].Look.FindRef(TEXT("dye")) == TEXT("Pine")
            && Visitor.Reload() && Visitor.Dyes.Contains(TEXT("Indigo")) && Visitor.Dyes.Num() == Web.Dyes.Num() + 1,
            TEXT("a customized browser archer shares Indigo without changing the imported look or purse"))) return false;
        Look0(Export, 0)->SetStringField(TEXT("dye"), TEXT("Indigo"));
        if (!Test(FJsonSerializer::Serialize(Export.ToSharedRef(), TJsonWriterFactory<>::Create(&Forged))
            && !Visitor.ImportBrowserJson(Forged, TEXT("QA_dye_bad")) && !SlotOccupied(TEXT("QA_dye_bad")),
            TEXT("an archer does not excuse an unowned dye on Martim in the browser export"))) return false;
    }

    for (const int32 Version : {1, 2})
    {
        // Use the old native wardrobe with a renamed, inactive archer.
        FVigilProfileData Archive = A;
        Archive.Dyes.RemoveSingle(TEXT("Indigo"));
        Archive.Roster[1].Look.Add(TEXT("dye"), TEXT("Pine"));
        const FObject Old = Encode(Archive);
        TArray<FString> Victors;
        if (Version == 2)
        {
            Victors.SetNum(8);
            Victors[0] = TEXT("First Hero");
            Old->SetNumberField(TEXT("version"), 2);
            Old->SetArrayField(TEXT("firstVictors"), WriteStrings(Victors));
            Object(Old->TryGetField(TEXT("last")))->SetNumberField(TEXT("clearedBosses"), 1);
        }
        const FString DyeSlot = FString::Printf(TEXT("QA_dye_v%d"), Version);
        const FString DyePath = SlotPath(DyeSlot);
        FString Body;
        if (!Store(Old, DyeSlot, Body)
            || !FFileHelper::SaveStringToFile(Body, *(DyePath + TEXT(".bak")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
            return Test(false, TEXT("prepare a legacy native wardrobe"));
        const FString Before = Snapshot();
        FVigilProfile Upgraded;
        const bool bOpened = Upgraded.LoadForSlot(DyeSlot);
        if (Version == 2 && !bOpened && Upgraded.Issue == EVigilProfileIssue::Newer)
        {
            // A v1-only reader must still leave the future format alone.
            if (!Test(!Before.IsEmpty() && !Upgraded.Save() && Before.Equals(Snapshot(), ESearchCase::CaseSensitive),
                TEXT("a v1 reader does not migrate or overwrite a v2 wardrobe"))) return false;
            continue;
        }
        TArray<FString> Expected = Archive.Dyes;
        Expected.Add(TEXT("Indigo"));
        if (!Test(bOpened && !Upgraded.bRecovered && !Upgraded.bRepaired && Upgraded.Revision == Archive.Revision
            && Upgraded.Dyes == Expected && Upgraded.Roster[1].Look.FindRef(TEXT("dye")) == TEXT("Pine")
            && Upgraded.Current().Look.FindRef(TEXT("dye")) == TEXT("Peacock") && Upgraded.Tesserae == Archive.Tesserae
            && !Before.IsEmpty() && Upgraded.Save() && Before.Equals(Snapshot(), ESearchCase::CaseSensitive),
            TEXT("legacy Indigo becomes shared in memory without rewriting either healthy copy"))) return false;
        FObject Saved;
        TArray<FString> SavedDyes, SavedVictors;
        int32 SavedVersion = 0, Mask = 0;
        if (!Test(Upgraded.Command(TEXT("dye"), TEXT("Indigo")) && !Upgraded.bSaveFailed && !Upgraded.bBackupFailed
            && Read(DyePath, Saved) && Whole(Saved, TEXT("version"), SavedVersion) && SavedVersion == Version
            && ReadStrings(Array(Saved, TEXT("dyes")), SavedDyes) && SavedDyes == Expected
            && (Version == 1 || (ReadStrings(Array(Saved, TEXT("firstVictors")), SavedVictors) && SavedVictors == Victors
                && Whole(Object(Saved->TryGetField(TEXT("last"))), TEXT("clearedBosses"), Mask) && Mask == 1))
            && Upgraded.Reload() && Upgraded.Revision == Archive.Revision + 1 && Upgraded.Dyes == Expected
            && Upgraded.Current().Look.FindRef(TEXT("dye")) == TEXT("Indigo") && Upgraded.Tesserae == Archive.Tesserae
            && Upgraded.Receipts == Archive.Receipts && Upgraded.ComputeStats().Gear == Build.Gear,
            TEXT("the next mirror edit persists Indigo once, keeping format, victories, receipts, gear and funds"))) return false;
    }
    return true;
}
