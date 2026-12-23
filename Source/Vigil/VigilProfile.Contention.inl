// QA only: one side of the two-process profile test that
// Tools/TestProfileContention.ps1 runs. A holder and a rival open the same
// reserved slot in a directory made for the run and take turns through small
// signal files, so every step meets a lock, a stale revision or a conflict
// that another process really caused. SelfTest cannot show that: one thread's
// profile objects never wait on the named lock.
//
// Refuses before its first write unless the run is isolated: -VigilQA, a
// QA_Contention_ slot, and an absolute -UserDir that the save folder resolves
// into, outside the per-user data folders and carrying the tool's marker.
namespace VigilProfilePrivate
{
    // Nights and settings changes each side issues while the other does too.
    constexpr int32 ContentionRounds = 16;
    // Seconds allowed for the other process to start, then for one step.
    constexpr double ContentionStart = 120., ContentionStep = 60.;
}

bool FVigilProfile::ContentionTest(FString& Report)
{
    IFileManager& Files = IFileManager::Get();
    const TCHAR* Args = FCommandLine::Get();
    const TCHAR* Prefix = TEXT("QA_Contention_");
    const auto Refuse = [&Report](const TCHAR* Why)
    {
        Report.Appendf(TEXT("VIGIL_CONTENTION_REFUSED %s\n"), Why);
        return false;
    };
    const auto Full = [](const FString& Path)
    {
        FString Result = FPaths::ConvertRelativePathToFull(Path);
        FPaths::NormalizeDirectoryName(Result);
        return Result;
    };

    FString Role, Slot, Given, Owner;
    if (TestDirectory) return Refuse(TEXT("SelfTest is running."));
    if (!FParse::Param(Args, TEXT("VigilQA"))) return Refuse(TEXT("-VigilQA is required."));
    if (!FParse::Value(Args, TEXT("VigilContention="), Role)
        || (!Role.Equals(TEXT("holder"), ESearchCase::CaseSensitive) && !Role.Equals(TEXT("rival"), ESearchCase::CaseSensitive)))
        return Refuse(TEXT("-VigilContention= takes holder or rival."));
    if (!FParse::Value(Args, TEXT("VigilProfile="), Slot, false) || !ValidSlot(Slot) || !ReservedSlot(Slot)
        || !Slot.StartsWith(Prefix, ESearchCase::CaseSensitive) || Slot.Len() < 22 || Slot.Len() > 42)
        return Refuse(TEXT("-VigilProfile= must name a QA_Contention_ slot."));
    // The engine reads the same argument. Both must agree on where it leads.
    if (!FParse::Value(Args, TEXT("UserDir="), Given) || Given.IsEmpty() || FPaths::IsRelative(Given))
        return Refuse(TEXT("An absolute -UserDir= is required."));
    const FString Home = Full(Given), Root = SaveRootPath();
    if (!Full(FPaths::ProjectUserDir()).Equals(Home, ESearchCase::IgnoreCase)
        || !Full(Root).Equals(Home / TEXT("Saved/SaveGames"), ESearchCase::IgnoreCase))
        return Refuse(TEXT("The save folder is not inside -UserDir."));
    for (const FString& Personal : {FString(FPlatformProcess::UserSettingsDir()),
        FPlatformMisc::GetEnvironmentVariable(TEXT("LOCALAPPDATA")), FPlatformMisc::GetEnvironmentVariable(TEXT("APPDATA"))})
    {
        if (!Personal.IsEmpty() && (FPaths::IsUnderDirectory(Root, Personal) || FPaths::IsUnderDirectory(Home, Personal)))
            return Refuse(TEXT("The run directory is inside a per-user data folder."));
    }
    // The tool names this run's slot in the directory it made, and names the
    // directory after the slot. Anything else is somebody else's folder.
    const FString Marker = Home / TEXT("VigilContentionOwner.txt");
    const int64 MarkerBytes = Files.FileSize(*Marker);
    if (MarkerBytes < 1 || MarkerBytes > 128 || !FFileHelper::LoadFileToString(Owner, *Marker)
        || !Owner.TrimStartAndEnd().Equals(Slot, ESearchCase::CaseSensitive)
        || !FPaths::GetCleanFilename(Home).Equals(Slot.RightChop(FCString::Strlen(Prefix)), ESearchCase::CaseSensitive))
        return Refuse(TEXT("The run directory does not carry this run's marker."));

    const bool bHolder = Role.Equals(TEXT("holder"), ESearchCase::CaseSensitive);
    const FString Peer = bHolder ? TEXT("rival") : TEXT("holder");
    const FString CopySlot = Slot + TEXT("_copy");
    const FString Desk = Home / TEXT("Saved/Contention");
    const FString ReportPath = Desk / Role + TEXT(".report.txt");
    TArray<FString> Found, Mine;
    Files.FindFiles(Found, *(Root / TEXT("*")), true, true);
    Files.FindFiles(Mine, *(Desk / Role + TEXT(".*")), true, true);
    if (!Mine.IsEmpty() || (bHolder && !Found.IsEmpty())) return Refuse(TEXT("This run directory has been used before."));
    if (!Files.MakeDirectory(*Desk, true)) return Refuse(TEXT("The run directory cannot be written."));
    Report.Appendf(TEXT("VIGIL_CONTENTION_ROOT %s\n"), *Root);

    constexpr int32 Rounds = ContentionRounds;
    // The two sides bank different amounts, so the final purse counts each
    // side's nights separately.
    const int32 Stake = bHolder ? 1 : 1000;
    FVigilProfile P;
    int32 Base = 0;
    double Slowest = 0.;

    const auto Test = [&](bool bOK, const TCHAR* Case)
    {
        Report.Appendf(TEXT("%s  contention/%s/%s\n"), bOK ? TEXT("PASS") : TEXT("FAIL"), *Role, Case);
        return bOK;
    };
    const auto Signal = [&](const TCHAR* Step)
    {
        const FString Text(Step);
        if (FFileHelper::SaveStringToFile(Text, *FString::Printf(TEXT("%s/%s.%s.txt"), *Desk, *Role, Step))) return true;
        Report.Appendf(TEXT("FAIL  contention/%s/signal %s\n"), *Role, Step);
        return false;
    };
    // True once the other side reached Step. It may have failed instead, or
    // never have started.
    const auto Wait = [&](const TCHAR* Step, double Seconds)
    {
        const FString Reached = FString::Printf(TEXT("%s/%s.%s.txt"), *Desk, *Peer, Step);
        const FString Failed = FString::Printf(TEXT("%s/%s.failed.txt"), *Desk, *Peer);
        const double End = FPlatformTime::Seconds() + Seconds;
        int32 Came = 0;
        while (!Came)
        {
            if (Files.FileExists(*Failed)) Came = -1;
            else if (Files.FileExists(*Reached)) Came = 1;
            else if (FPlatformTime::Seconds() >= End) break;
            else FPlatformProcess::Sleep(.02f);
        }
        Report.Appendf(TEXT("%s  contention/%s/wait for %s %s%s\n"), Came > 0 ? TEXT("PASS") : TEXT("FAIL"), *Role, *Peer, Step,
            Came > 0 ? TEXT("") : Came < 0 ? TEXT(" (it failed)") : TEXT(" (timed out)"));
        return Came > 0;
    };
    // The exact text of a slot's two copies, empty if either cannot be read.
    // A reader that holds a file open makes a writer's delete fail, so this
    // only reads while the slot is quiet: under its lock, or without one when
    // the other process is known to be waiting.
    const auto Texts = [&](const FString& Name, bool bLocked)
    {
        FString Main, Mirror;
        TUniquePtr<FSystemWideCriticalSection> Quiet;
        if (bLocked)
        {
            Quiet = MakeUnique<FSystemWideCriticalSection>(LockName(Name), FTimespan::FromSeconds(LongWait));
            if (!Quiet->IsValid()) return FString();
        }
        const FString Path = SlotPath(Name);
        if (!FFileHelper::LoadFileToString(Main, *Path) || !FFileHelper::LoadFileToString(Mirror, *(Path + TEXT(".bak")))) return FString();
        return Main + TEXT("\n") + Mirror;
    };
    const auto Twins = [&](const FString& Name)
    {
        FString Main, Mirror;
        const FString Path = SlotPath(Name);
        FSystemWideCriticalSection Quiet(LockName(Name), FTimespan::FromSeconds(LongWait));
        return Quiet.IsValid() && FFileHelper::LoadFileToString(Main, *Path) && FFileHelper::LoadFileToString(Mirror, *(Path + TEXT(".bak")))
            && !Main.IsEmpty() && Main.Equals(Mirror, ESearchCase::CaseSensitive);
    };
    // Every name in the save folder that a clean run does not leave: an
    // interrupted write, a copy that was set aside, a third slot.
    const auto Strays = [&]()
    {
        TArray<FString> Names;
        Files.FindFiles(Names, *(Root / TEXT("*")), true, true);
        for (const FString& Name : {Slot, CopySlot})
        {
            const FString File = FPaths::GetCleanFilename(SlotPath(Name));
            Names.Remove(File);
            Names.Remove(File + TEXT(".bak"));
        }
        return FString::Join(Names, TEXT(" "));
    };
    const auto Night = [](const FString& Id, int32 Banked)
    {
        FVigilNightResult Result;
        Result.Id = Id;
        Result.Outcome = TEXT("rang_out");
        Result.Banked = Banked;
        return Result;
    };
    const auto Near = [](float L, float R) { return FMath::IsNearlyEqual(L, R, 1.e-4f); };

    // The same work from each side at once. A night that has to stay in
    // memory, or a menu edit that is refused, means one process waited longer
    // for the other than the profile allows.
    const auto Burst = [&]()
    {
        const TCHAR* Slider = bHolder ? TEXT("master") : TEXT("music");
        for (int32 I = 0; I < Rounds; ++I)
        {
            double Began = FPlatformTime::Seconds();
            const bool bPaid = P.ApplyNight(Night(FString::Printf(TEXT("%s_burst_%d"), *Role, I), Stake), 0) && !P.bSaveFailed;
            Slowest = FMath::Max(Slowest, FPlatformTime::Seconds() - Began);
            Began = FPlatformTime::Seconds();
            const bool bSet = bPaid && P.Command(TEXT("setting"), FString::Printf(TEXT("%s %.2f"), Slider, .3f + .01f * I)) && !P.bSaveFailed;
            Slowest = FMath::Max(Slowest, FPlatformTime::Seconds() - Began);
            if (bSet) continue;
            Report.Appendf(TEXT("INFO  contention/%s/stopped in round %d: %s\n"), *Role, I, *P.Message);
            return false;
        }
        return true;
    };
    // Both sides read the same result: nothing lost, nothing counted twice,
    // one revision for each save, and no copy ever seen half written.
    const auto Settled = [&]()
    {
        const float Final = .3f + .01f * (Rounds - 1);
        bool bOK = !P.bRecovered && !P.bBackupFailed && !P.bRepaired && P.Reload() && !P.bRecovered
            && P.Revision == 4 + 4 * Rounds && P.Receipts.Num() == 2 + 2 * Rounds && P.Tesserae == Base + 2000 + 1001 * Rounds
            && Near(P.Settings.Master, Final) && Near(P.Settings.Music, Final) && P.Current().Name == TEXT("Holder")
            && Twins(Slot) && Strays().IsEmpty();
        for (int32 I = 0; bOK && I < Rounds; ++I)
        {
            bOK = P.Receipts.Contains(FString::Printf(TEXT("holder_burst_%d"), I))
                && P.Receipts.Contains(FString::Printf(TEXT("rival_burst_%d"), I));
        }
        return bOK;
    };

    const auto Holder = [&]()
    {
        TUniquePtr<FSystemWideCriticalSection> Hold;
        const auto Take = [&]()
        {
            Hold = MakeUnique<FSystemWideCriticalSection>(LockName(Slot), FTimespan::FromSeconds(LongWait));
            return Hold->IsValid();
        };
        if (!Test(P.LoadForSlot(Slot) && !P.bLoadFailed && P.Revision == 0 && !HasSlot(Slot), TEXT("open an empty slot"))) return false;
        Base = P.Tesserae;
        if (!Test(P.Command(TEXT("rename"), TEXT("Holder")) && P.Revision == 1 && !P.bSaveFailed && !P.bBackupFailed
            && Twins(Slot) && Strays().IsEmpty() && Signal(TEXT("seeded")), TEXT("save revision 1"))) return false;
        if (!Wait(TEXT("loaded"), ContentionStart)) return false;

        // Busy lock. While this process owns the slot it touches no file, so
        // whatever the rival is refused is refused by the lock alone.
        const FString Seed = Texts(Slot, true);
        if (!Test(!Seed.IsEmpty() && Take() && Signal(TEXT("holding")), TEXT("hold the slot lock"))) return false;
        if (!Wait(TEXT("blocked"), ContentionStep)) return false;
        const bool bUntouched = Seed.Equals(Texts(Slot, false), ESearchCase::CaseSensitive) && Strays().IsEmpty();
        Hold.Reset();
        if (!Test(bUntouched && Signal(TEXT("released")), TEXT("nothing was written while the lock was held"))) return false;
        if (!Wait(TEXT("flushed"), ContentionStep)) return false;

        // Stale writer. This session still holds revision 1 and the disk 2.
        if (!Test(P.Revision == 1 && P.Command(TEXT("setting"), TEXT("master 0.25")) && P.Revision == 3 && !P.bSaveFailed
            && P.Receipts == TArray<FString>{TEXT("rival_busy")} && P.Tesserae == Base + 1000 && Near(P.Settings.Master, .25f)
            && P.Current().Name == TEXT("Holder") && Signal(TEXT("rebased")),
            TEXT("a stale session's edit is made on top of the other process's save"))) return false;
        if (!Wait(TEXT("nighted"), ContentionStep)) return false;
        if (!Test(P.Revision == 3 && !P.ApplyNight(Night(TEXT("rival_stale"), Stake), 0) && P.Revision == 4 && !P.bSaveFailed
            && P.Receipts.Num() == 2 && P.Tesserae == Base + 2000 && Signal(TEXT("ready")),
            TEXT("a night the other process banked is not paid again"))) return false;
        if (!Wait(TEXT("ready"), ContentionStep)) return false;

        if (!Test(Burst() && Signal(TEXT("burst")), TEXT("nights and settings while the other process saves too"))) return false;
        if (!Wait(TEXT("burst"), ContentionStep)) return false;
        if (!Test(Settled() && Signal(TEXT("settled")), TEXT("every change from both processes is on disk exactly once"))) return false;
        if (!Wait(TEXT("settled"), ContentionStep)) return false;

        // Conflict. The rival ends a night against the held lock, then this
        // side saves first.
        if (!Test(Take() && Signal(TEXT("holding2")), TEXT("hold the slot lock again"))) return false;
        if (!Wait(TEXT("pending"), ContentionStep)) return false;
        Hold.Reset();
        if (!Test(P.Command(TEXT("rename"), TEXT("Holder II")) && P.Revision == 5 + 4 * Rounds && !P.bSaveFailed
            && Signal(TEXT("moved")), TEXT("save while the other process has an unsaved night"))) return false;
        if (!Wait(TEXT("rescued"), ContentionStep)) return false;
        FVigilProfile Copy, Late = P;
        const FVigilProfileData Session = P;
        if (!Test(P.Reload() && P.Revision == 5 + 4 * Rounds && P.Current().Name == TEXT("Holder II")
            && P.Receipts.Num() == 2 + 2 * Rounds && P.Tesserae == Base + 2000 + 1001 * Rounds
            && Copy.LoadForSlot(CopySlot) && Copy.Revision == 1 && !Copy.bRecovered && Copy.Current().Name == TEXT("Holder")
            && Copy.Receipts.Num() == 4 + 2 * Rounds && Copy.Receipts.Contains(TEXT("rival_conflict"))
            && Copy.Receipts.Contains(TEXT("rival_conflict_2")) && Copy.Tesserae == Base + 4000 + 1001 * Rounds,
            TEXT("the original keeps this side's save and the copy keeps the other side's nights"))) return false;
        if (!Test(!Late.Publish(Session, CopySlot, TEXT("Invalid profile."), TEXT("The copy could not be saved."))
            && Late.CurrentSlot() == Slot && Twins(Slot) && Twins(CopySlot) && Strays().IsEmpty() && Signal(TEXT("verified")),
            TEXT("a name another process took is never replaced"))) return false;
        return Wait(TEXT("done"), ContentionStep);
    };

    const auto Rival = [&]()
    {
        FVigilProfile Fresh;
        if (!Wait(TEXT("seeded"), ContentionStart)) return false;
        if (!Test(P.LoadForSlot(Slot) && P.Revision == 1 && !P.bRecovered && !P.bRepaired && P.Current().Name == TEXT("Holder")
            && P.Receipts.IsEmpty(), TEXT("open the other process's save"))) return false;
        Base = P.Tesserae;
        if (!Signal(TEXT("loaded")) || !Wait(TEXT("holding"), ContentionStep)) return false;

        // Busy lock. The holder owns the slot for as long as this takes.
        const FString Before = Texts(Slot, false);
        double Began = FPlatformTime::Seconds();
        if (!Test(!Fresh.LoadForSlot(Slot) && Fresh.bLoadFailed && Fresh.Issue == EVigilProfileIssue::Busy
            && FPlatformTime::Seconds() - Began >= ShortWait * .5 && Fresh.CurrentSlot() == Slot
            && !Fresh.Command(TEXT("rename"), TEXT("Nobody")) && !Fresh.Save() && Fresh.bLoadFailed,
            TEXT("a slot held by another process does not open"))) return false;
        Began = FPlatformTime::Seconds();
        if (!Test(!P.Command(TEXT("rename"), TEXT("Rival")) && FPlatformTime::Seconds() - Began >= ShortWait * .5
            && !P.bSaveFailed && P.Current().Name == TEXT("Holder") && P.Revision == 1,
            TEXT("a menu edit is refused while the slot is held"))) return false;
        if (!Test(P.ApplyNight(Night(TEXT("rival_busy"), Stake), 0) && P.bSaveFailed && P.Issue == EVigilProfileIssue::Busy
            && P.Tesserae == Base + 1000 && P.Receipts.Contains(TEXT("rival_busy")) && P.Revision == 1
            && !P.Save() && P.bSaveFailed && P.Issue == EVigilProfileIssue::Busy
            && !Before.IsEmpty() && Before.Equals(Texts(Slot, false), ESearchCase::CaseSensitive) && Strays().IsEmpty()
            && Signal(TEXT("blocked")), TEXT("a night is kept in memory while the slot is held and nothing is written"))) return false;
        if (!Wait(TEXT("released"), ContentionStep)) return false;
        if (!Test(P.Retry() && !P.bSaveFailed && P.Issue == EVigilProfileIssue::None && P.Revision == 2 && !P.bBackupFailed
            && Fresh.Retry() && !Fresh.bLoadFailed && Fresh.Revision == 2 && Fresh.Tesserae == Base + 1000
            && Fresh.Receipts.Contains(TEXT("rival_busy")) && Signal(TEXT("flushed")),
            TEXT("the kept night is saved once and the slot opens when the lock is free"))) return false;
        if (!Wait(TEXT("rebased"), ContentionStep)) return false;

        // Stale writer. This session still holds revision 2 and the disk 3.
        if (!Test(P.Revision == 2 && P.ApplyNight(Night(TEXT("rival_stale"), Stake), 0) && P.Revision == 4 && !P.bSaveFailed
            && Near(P.Settings.Master, .25f) && P.Tesserae == Base + 2000 && P.Receipts.Num() == 2 && Signal(TEXT("nighted")),
            TEXT("a stale session's night is paid on top of the other process's save"))) return false;
        if (!Wait(TEXT("ready"), ContentionStep) || !Signal(TEXT("ready"))) return false;

        if (!Test(Burst() && Signal(TEXT("burst")), TEXT("nights and settings while the other process saves too"))) return false;
        if (!Wait(TEXT("burst"), ContentionStep)) return false;
        if (!Test(Settled() && Signal(TEXT("settled")), TEXT("every change from both processes is on disk exactly once"))) return false;
        if (!Wait(TEXT("holding2"), ContentionStep)) return false;

        // Conflict. A night ends against the held lock and the holder saves
        // before it can be written.
        if (!Test(P.ApplyNight(Night(TEXT("rival_conflict"), Stake), 0) && P.bSaveFailed && P.Issue == EVigilProfileIssue::Busy
            && Signal(TEXT("pending")), TEXT("a second night is kept while the slot is held"))) return false;
        if (!Wait(TEXT("moved"), ContentionStep)) return false;
        const int32 Purse = Base + 2000 + 1001 * Rounds;
        const FString Theirs = Texts(Slot, true);
        if (!Test(!Theirs.IsEmpty() && !P.Save() && P.Issue == EVigilProfileIssue::Conflict && P.bSaveFailed && !P.Retry()
            && !P.Reload() && P.Revision == 4 + 4 * Rounds && P.Current().Name == TEXT("Holder")
            && P.ApplyNight(Night(TEXT("rival_conflict_2"), Stake), 0) && P.Issue == EVigilProfileIssue::Conflict && P.bSaveFailed
            && P.Tesserae == Purse + 2000 && Theirs.Equals(Texts(Slot, true), ESearchCase::CaseSensitive),
            TEXT("unsaved nights are never written over the other process's save"))) return false;
        // Save As takes player names only. Its reserved-name refusal is
        // checked, then the same publishing step runs under a QA name.
        const FVigilProfileData Session = P;
        if (!Test(!P.SaveAs(CopySlot) && P.CurrentSlot() == Slot && P.bSaveFailed
            && P.Publish(Session, CopySlot, TEXT("Invalid profile. No changes were saved."), TEXT("The copy could not be saved."))
            && P.CurrentSlot() == CopySlot && !P.bSaveFailed && !P.bLoadFailed && P.Issue == EVigilProfileIssue::None
            && P.Revision == 1 && !P.bBackupFailed && P.Tesserae == Purse + 2000 && P.Receipts.Num() == 4 + 2 * Rounds
            && P.Current().Name == TEXT("Holder") && Theirs.Equals(Texts(Slot, true), ESearchCase::CaseSensitive),
            TEXT("the session is saved under a new name and the original is left alone"))) return false;
        const FString Rescued = Texts(CopySlot, true);
        if (!Test(!Rescued.IsEmpty() && Fresh.Reload() && Fresh.Revision == 5 + 4 * Rounds && Fresh.Current().Name == TEXT("Holder II")
            && !Fresh.Publish(FVigilProfileData(Fresh), CopySlot, TEXT("Invalid profile."), TEXT("The copy could not be saved."))
            && Fresh.CurrentSlot() == Slot && Rescued.Equals(Texts(CopySlot, true), ESearchCase::CaseSensitive)
            && Signal(TEXT("rescued")), TEXT("a name that is taken is never replaced"))) return false;
        if (!Wait(TEXT("verified"), ContentionStep)) return false;
        return Test(Twins(Slot) && Twins(CopySlot) && Strays().IsEmpty() && Signal(TEXT("done")),
            TEXT("both slots end as two identical copies with no stray files"));
    };

    const bool bPassed = bHolder ? Holder() : Rival();
    if (!bPassed)
    {
        // Lets the other side stop at once instead of waiting out its step.
        Signal(TEXT("failed"));
        Report.Appendf(TEXT("INFO  contention/%s/session slot=%s revision=%d unsaved=%d unavailable=%d issue=%s tesserae=%d receipts=%d strays=[%s] message=%s\n"),
            *Role, *P.CurrentSlot(), P.Revision, int32(P.bSaveFailed), int32(P.bLoadFailed), P.IssueText(), P.Tesserae,
            P.Receipts.Num(), *Strays(), *P.Message);
    }
    Report.Appendf(TEXT("VIGIL_CONTENTION_%s role=%s slot=%s base=%d rounds=%d revision=%d receipts=%d tesserae=%d slowest_ms=%d\n"),
        bPassed ? TEXT("PASS") : TEXT("FAIL"), *Role, *P.CurrentSlot(), Base, Rounds, P.Revision, P.Receipts.Num(), P.Tesserae,
        int32(Slowest * 1000.) + 1);
    if (FFileHelper::SaveStringToFile(Report, *ReportPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)) return bPassed;
    Report += TEXT("VIGIL_CONTENTION_FAIL the report could not be written\n");
    return false;
}
