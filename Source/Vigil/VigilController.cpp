#include "VigilController.h"
#include "VigilClient.h"
#include "VigilDawn.h"
#include "VigilHUD.h"
#include "VigilMode.h"
#include "VigilWire.h"
#include "VigilCompany.h"
#include "VigilCrowd.h"
#include "VigilPractice.h"
#include "TimerManager.h"
#include "VigilCombat.h"
#include "Engine/World.h"
#include "Engine/GameViewportClient.h"
#include "Camera/PlayerCameraManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/MessageDialog.h"
#include "Misc/FileHelper.h"
#include "Kismet/KismetSystemLibrary.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"

DEFINE_LOG_CATEGORY_STATIC(LogVigil,Log,All);

namespace
{
    FString RoomURL();
    FName Option(const TCHAR* Text,const TCHAR* Fallback)
    {
        FString Value=Fallback;
        FParse::Value(FCommandLine::Get(),Text,Value);
        return FName(*Value);
    }
    bool Flag(const TCHAR* Text) { return FParse::Param(FCommandLine::Get(),Text); }

    AActor* MakeScene(UWorld* World)
    {
        FActorSpawnParameters Params;
        Params.ObjectFlags|=RF_Transient;
        AActor* Scene=World->SpawnActor<AActor>(AActor::StaticClass(),FTransform::Identity,Params);
        if (Scene)
        {
            USceneComponent* Root=NewObject<USceneComponent>(Scene,TEXT("NaveOrigin"));
            Root->SetMobility(EComponentMobility::Movable);
            Scene->SetRootComponent(Root); Root->RegisterComponent();
        }
        return Scene;
    }
    void CV(const TCHAR* Key,float Value)
    {
        if (auto* Variable=IConsoleManager::Get().FindConsoleVariable(Key))
            Variable->Set(Value,ECVF_SetByGameOverride);
    }
}

AVigilController::AVigilController()
{
    bAutoManageActiveCameraTarget=false;
    bForceFeedbackEnabled=true;
    bEnableMouseOverEvents=false;
    bEnableClickEvents=false;
}

void AVigilController::BeginPlay()
{
    Super::BeginPlay();
    if (!IsLocalController()) return;
    Client=MakeShared<FVigilClient>();
    Client->DeviceHandle=IPlatformInputDeviceMapper::Get().GetOnInputDeviceConnectionChange().AddWeakLambda(this,
        [this](EInputDeviceConnectionState State,FPlatformUserId,FInputDeviceId Device)
        {
            if (Client && State==EInputDeviceConnectionState::Disconnected && Client->ActivePad==Device)
            {
                Client->ActivePad=INPUTDEVICEID_NONE;
                if (Client->bPadActive) SuspendControls();
                else Client->ResetAccess();
                Client->bPadActive=false;
            }
        });
    SetupLocal();
}

bool AVigilController::ActorPreviewReady(int32 Id) const
{
    return Client && Client->Actors.PreviewReady(Id);
}
bool AVigilController::ActorSocket(int32 Id,FName Socket,FVector& Out) const
{
    return Client && Client->Actors.Socket(Id,Socket,Out);
}

void AVigilController::SetupLocal()
{
    auto& C=*Client;
    if (Flag(TEXT("VigilSaveRoot")))
    {
        UE_LOG(LogVigil,Display,TEXT("VIGIL_SAVE_ROOT %s"),*FVigilProfile::SaveRootPath());
        FPlatformMisc::RequestExitWithStatus(false,0);
        return;
    }
    FString Contention;
    if (FParse::Value(FCommandLine::Get(),TEXT("VigilContention="),Contention))
    {
        // One side of Tools/TestProfileContention.ps1. It opens no player
        // profile, and leaves before the game starts.
        FString Report;
        const bool Passed=FVigilProfile::ContentionTest(Report);
        TArray<FString> Lines;
        Report.ParseIntoArrayLines(Lines);
        for (const auto& Line:Lines) UE_LOG(LogVigil,Display,TEXT("%s"),*Line);
        FPlatformMisc::RequestExitWithStatus(false,Passed?0:1);
        return;
    }
    auto* Instance=GetGameInstance<UVigilGameInstance>();
    const bool First=!Instance || !Instance->Launched;
    if (Instance) Instance->Launched=true;
    C.bRemote=GetNetMode()==NM_Client;
    C.Auto=Flag(TEXT("VigilAuto"));
    C.BossOnly=Flag(TEXT("VigilBoss"));
    C.Checking=Flag(TEXT("VigilTests"));
    C.Seed=int32(FPlatformTime::Cycles() & MAX_int32);
    FParse::Value(FCommandLine::Get(),TEXT("VigilSeed="),C.Seed);
    FParse::Value(FCommandLine::Get(),TEXT("VigilWatch="),C.FirstWatch);
    FParse::Value(FCommandLine::Get(),TEXT("VigilSeconds="),C.AutoExit);
    FParse::Value(FCommandLine::Get(),TEXT("VigilStartAfter="),C.AutoStart);
    FParse::Value(FCommandLine::Get(),TEXT("VigilParty="),C.PartySize);
    FParse::Value(FCommandLine::Get(),TEXT("VigilRing="),C.AutoRing);
    FParse::Value(FCommandLine::Get(),TEXT("VigilDemo="),C.Demo);
    FParse::Value(FCommandLine::Get(),TEXT("VigilLabel="),C.Label);
    C.Label=FPaths::MakeValidFileName(C.Label).Left(56).Replace(TEXT("."),TEXT("_"));
    if (C.Label.IsEmpty()) C.Label=TEXT("Play");
    C.FirstWatch=FMath::Clamp(C.FirstWatch,1,12); C.PartySize=FMath::Clamp(C.PartySize,1,4);
    if (C.BossOnly && C.FirstWatch%3!=0) C.FirstWatch=3;
    C.OverrideHero=Option(TEXT("VigilHero="),TEXT(""));
    C.TestState=Option(TEXT("VigilState="),TEXT("gilded"));
    C.TestDifficulty=Option(TEXT("VigilDifficulty="),TEXT("lamplight"));
    C.TestCamera=Option(TEXT("VigilView="),TEXT(""));
    C.Crowd=Flag(TEXT("VigilCrowd"));
    C.Drill=Option(TEXT("VigilDrill="),TEXT(""));
    if (C.Crowd) { C.PartySize=4; C.Auto=false; C.BossOnly=false; }
    if (!C.Drill.IsNone()) { C.PartySize=1; C.Crowd=C.Auto=C.BossOnly=false; }
    FString ReviewName;
    C.IsTest=FParse::Value(FCommandLine::Get(),TEXT("VigilUIReview="),ReviewName) || C.Crowd || !C.Drill.IsNone() || C.Auto || C.BossOnly || C.FirstWatch>1 || C.PartySize>1 || C.Checking || C.AutoExit>0 ||
        !C.TestCamera.IsNone() || !C.Demo.IsEmpty() || Flag(TEXT("VigilQA"));
    FString ShotList;
    if (FParse::Value(FCommandLine::Get(),TEXT("VigilShots="),ShotList,false))
    {
        TArray<FString> Entries; ShotList.ParseIntoArray(Entries,TEXT(","),true);
        for (const auto& V:Entries) C.ShotTimes.Add(FMath::Max(.02f,FCString::Atof(*V)));
        C.ShotTimes.Sort();
    }
    const FName TestWeapon=Option(TEXT("VigilWeapon="),TEXT(""));
    const bool TestRefit=Flag(TEXT("VigilUIRefit"));
    C.IsTest|=!TestWeapon.IsNone() || TestRefit;
    FString Slot,UserDir,JoinAddress;
    const bool Isolated=FParse::Value(FCommandLine::Get(),TEXT("UserDir="),UserDir,false) && !UserDir.IsEmpty();
    const bool NamedSlot=FParse::Value(FCommandLine::Get(),TEXT("VigilProfile="),Slot,false);
    C.IsTest|=Flag(TEXT("VigilHands")) || Flag(TEXT("VigilPlay")) || Flag(TEXT("VigilHost")) || Flag(TEXT("VigilOriginal")) ||
        !C.OverrideHero.IsNone() || FParse::Value(FCommandLine::Get(),TEXT("VigilJoin="),JoinAddress) ||
        !Option(TEXT("VigilPractice="),TEXT("")).IsNone() || (!Isolated && !ShotList.IsEmpty());
    if (C.IsTest)
    {
        if (NamedSlot && !FVigilProfile::IsReservedSlot(Slot))
        {
            UE_LOG(LogVigil,Error,TEXT("VIGIL_QA_REFUSED Use a separate QA_, Inputs_ or UI_ slot."));
            FPlatformMisc::RequestExitWithStatus(false,3);
            return;
        }
        if (!NamedSlot)
        {
            // PID reuse and cross-map travel must never pick another run's progress.
            Slot=Instance ? Instance->TestSlot : FString();
            if (Slot.IsEmpty())
            {
                Slot=FString(Flag(TEXT("VigilHands"))?TEXT("Inputs_"):TEXT("QA_"))+FGuid::NewGuid().ToString(EGuidFormats::Digits).Left(18);
                if (Instance) Instance->TestSlot=Slot;
            }
        }
        FParse::Value(FCommandLine::Get(),TEXT("VigilLeaveWatch="),C.LeaveWatch);
        Profile.LoadForSlot(Slot);
    }
    else if (Instance && Instance->PendingProfile)
    {
        Profile=MoveTemp(*Instance->PendingProfile);
        Instance->PendingProfile.Reset();
        FlushProfile();
    }
    else Profile.Load();
    if (C.IsTest && Profile.bLoadFailed)
    {
        UE_LOG(LogVigil,Error,TEXT("VIGIL_QA_LOAD_FAILED %s"),*Profile.Message);
        FPlatformMisc::RequestExitWithStatus(false,3);
        return;
    }
    if (!Profile.bLoadFailed && Profile.Roster.IsEmpty())
    {
        UE_LOG(LogVigil,Error,TEXT("No usable roster. Inspect Content/Rules and profile. %s"),*Profile.Message);
        if (!FApp::IsUnattended()) FMessageDialog::Open(EAppMsgType::Ok,FText::FromString(Profile.Message));
        FPlatformMisc::RequestExitWithStatus(false,2);
        return;
    }
    FString ImportPath,ImportSlot;
    if (First && !C.IsTest && FParse::Value(FCommandLine::Get(),TEXT("VigilImport="),ImportPath,false) &&
        FParse::Value(FCommandLine::Get(),TEXT("VigilImportSlot="),ImportSlot))
    {
        FString Json;
        const int64 Size=IFileManager::Get().FileSize(*ImportPath);
        const bool OK=Size>0 && Size<=8*1024*1024 && FFileHelper::LoadFileToString(Json,*ImportPath) &&
            Profile.ImportBrowserJson(Json,ImportSlot);
        if (OK && !C.IsTest && !Profile.RememberSlot())
            Warn(TEXT("Fighters imported. Select the new profile in Settings on your next visit."));
        else Warn(OK ? TEXT("Fighters imported into a new save.") :
            (!Profile.Message.IsEmpty()?Profile.Message:FString(TEXT("No import. Select a valid export and an unused save name."))));
    }
    if (First && TestRefit)
    {
        // Even a hand-typed review command must not add fighters to real saves.
        const bool EmptyFixture=C.IsTest && NamedSlot && Flag(TEXT("VigilQA")) && Flag(TEXT("VigilUIExit")) &&
            !ReviewName.IsEmpty() && Profile.CurrentSlot()==Slot && Slot.StartsWith(TEXT("UI_Refit_")) &&
            Slot.Len()==41 && Profile.Revision==0 && Profile.Roster.Num()==1 && Profile.Active==0 &&
            C.OverrideHero.IsNone() && TestWeapon.IsNone() && Profile.Current().Hero==TEXT("martim");
        if (!EmptyFixture || !Profile.SelectHero(TEXT("toxotes")) || !Profile.SelectHero(TEXT("kandelaptes")) ||
            !Profile.Command(TEXT("active"),TEXT("0")) || Profile.Roster.Num()!=3)
        {
            UE_LOG(LogVigil,Error,TEXT("VIGIL_QA_REFUSED Refit review requires a fresh UI_Refit_ test profile."));
            FPlatformMisc::RequestExitWithStatus(false,3);
            return;
        }
    }
    if (!Profile.bLoadFailed && Vigil::Hero(C.OverrideHero) && C.OverrideHero!=Profile.Current().Hero) Profile.SelectHero(C.OverrideHero);
    if (!TestWeapon.IsNone())
    {
        const bool Valid=C.IsTest && Flag(TEXT("VigilQA")) && !Profile.bLoadFailed &&
            FVigilProfile::IsReservedSlot(Profile.CurrentSlot()) && Profile.Current().Hero==C.OverrideHero &&
            !FVigilProfile::WeaponId(C.OverrideHero,0,TestWeapon).IsNone();
        // The host and each guest travel after the initial menu. A second
        // toggle there would silently restore their starter weapon.
        if (!Valid || (Profile.ComputeStats().WeaponSet!=TestWeapon && (!First || !Profile.Command(TEXT("refit")))) ||
            Profile.ComputeStats().WeaponSet!=TestWeapon)
        {
            UE_LOG(LogVigil,Error,TEXT("VIGIL_QA_REFUSED Invalid weapon for this fighter or test slot."));
            FPlatformMisc::RequestExitWithStatus(false,3);
            return;
        }
        UE_LOG(LogVigil,Display,TEXT("VIGIL_REFIT hero=%s set=%s"),*C.OverrideHero.ToString(),*TestWeapon.ToString());
    }
    SetViewTarget(this);
    if (PlayerCameraManager) PlayerCameraManager->bUseClientSideCameraUpdates=false;
    if (C.Checking) { RunChecks(); return; }
    if (C.IsTest && Flag(TEXT("VigilReduced"))) Profile.Settings.bReducedMotion=true;
    ApplySettings();
    if (!Flag(TEXT("nullrhi")) && FApp::CanEverRender())
    {
        C.Scene=MakeScene(GetWorld());
        if (C.Scene.IsValid())
        {
            C.Nave.Init(C.Scene.Get());
            C.Actors.Init(C.Scene.Get());
            C.FX.Init(C.Scene.Get());
            if (!Flag(TEXT("nosound")) && !Flag(TEXT("VigilMute"))) C.Audio.Init(C.Scene.Get());
        }
    }
    C.Loaded=true;
    C.RosterIndex=Profile.Active;
    if (Profile.bLoadFailed)
    {
        Visible=FVigilFrame();
        Visible.Phase=TEXT("hub");
        UE_LOG(LogVigil,Warning,TEXT("VIGIL_PROFILE_UNAVAILABLE %s %s"),Profile.IssueText(),*Profile.Message);
        Warn(Profile.Message);
        return;
    }
    if (Profile.bRecovered || Profile.bRepaired) Warn(Profile.Message);
    FString Join;
    if (C.bRemote)
    {
        TArray<uint8> Packet;
        if (VigilWire::PackBuild(Profile.ComputeStats(),Profile.Current().Name,Packet))
        {
            ServerJoin(Packet); C.Active=true;
            UE_LOG(LogVigil,Display,TEXT("VIGIL_ENTER sent %d bytes"),Packet.Num());
        }
        else Warn(TEXT("Could not prepare this fighter for co-op."));
    }
    else if (GetNetMode()==NM_ListenServer)
    {
        const auto& URL=GetWorld()->URL;
        LaunchNight(URL.GetOption(TEXT("VState="),*C.TestState.ToString()),
                    URL.GetOption(TEXT("VDifficulty="),*C.TestDifficulty.ToString()),true,NAME_None,
                    FCString::Atoi(URL.GetOption(TEXT("VFoundry="),TEXT("0")))==1,
                    FCString::Atoi(URL.GetOption(TEXT("VSounder="),TEXT("0")))==1,
                    FCString::Atoi(URL.GetOption(TEXT("VHour="),TEXT("0")))==1,
                    FCString::Atoi(URL.GetOption(TEXT("VKeeper="),TEXT("0")))==1,
                    FCString::Atoi(URL.GetOption(TEXT("VOriginal="),TEXT("0")))==1 || Flag(TEXT("VigilOriginal")));
    }
    else if (First && FParse::Value(FCommandLine::Get(),TEXT("VigilJoin="),Join))
        EnterAddress(Join);
    else if (First && C.IsTest && !Option(TEXT("VigilPractice="),TEXT("")).IsNone())
        LaunchNight(C.TestState,C.TestDifficulty,false,Option(TEXT("VigilPractice="),TEXT("")));
    else if (First && (Flag(TEXT("VigilHost")) || Flag(TEXT("VigilPlay")) || Flag(TEXT("VigilOriginal")) || C.BossOnly || C.Auto || C.FirstWatch>1 || C.Crowd || !C.Drill.IsNone()))
        LaunchNight(C.TestState,C.TestDifficulty,Flag(TEXT("VigilHost")),NAME_None,Flag(TEXT("VigilBellfounder")),Flag(TEXT("VigilSounder")),Flag(TEXT("VigilHorologist")),Flag(TEXT("VigilKeeper")),Flag(TEXT("VigilOriginal")));
    else Preview(0);
    if (Instance && !Instance->Alert.IsEmpty()) { Warn(Instance->Alert); Instance->Alert.Empty(); }
    UE_LOG(LogVigil,Display,TEXT("VIGIL_READY hero=%s loaded=%d remote=%d"),*Profile.Current().Hero.ToString(),int32(C.Scene.IsValid()),int32(C.bRemote));
}

void AVigilController::EndPlay(const EEndPlayReason::Type Reason)
{
    if (Client)
    {
        IPlatformInputDeviceMapper::Get().GetOnInputDeviceConnectionChange().Remove(Client->DeviceHandle);
        if (Client->Active && !Client->Paid && !Client->Checking)
        {
            if (Client->bRemote && !Client->Closing && Reason!=EEndPlayReason::Quit && !IsEngineExitRequested())
                RoomEnded();
            else SaveResult(Client->bRemote && Client->SnapshotCount ? Client->B : Visible,true);
        }
        if (!FlushProfile() && !Client->IsTest)
            if (auto* Instance=GetGameInstance<UVigilGameInstance>())
                Instance->PendingProfile=MakeShared<FVigilProfile>(Profile);
        if (Client->Scene.IsValid())
        {
            Client->Audio.Shutdown(); Client->FX.Shutdown(); Client->Actors.Shutdown(); Client->Nave.Shutdown();
            Client->Scene->Destroy();
        }
        Client.Reset();
    }
    Super::EndPlay(Reason);
}

void AVigilController::Warn(const FString& Message)
{
    if (Client) { Client->Notice=Message; Client->LastNotice=FPlatformTime::Seconds(); }
    UE_LOG(LogVigil,Display,TEXT("VIGIL_NOTICE %s"),*Message);
}

bool AVigilController::LaunchNight(FName State,FName Difficulty,bool Host,FName Practice,bool bFoundry,bool bSounder,bool bHour,bool bKeeper,bool bOriginal)
{
    auto* M=GetWorld()->GetAuthGameMode<AVigilMode>();
    if (!Client || !M || Profile.bLoadFailed || !Profile.Roster.IsValidIndex(Profile.Active) || M->Sim.Phase!=TEXT("hub")) return false;
    if (!Practice.IsNone() && (Host || GetNetMode()!=NM_Standalone || M->Room || Client->PartySize!=1
        || !Client->Drill.IsNone() || Client->Crowd || (Practice!=TEXT("practice_post") && Practice!=TEXT("guard_post") && !Vigil::Boss(Practice)))) return false;
    if (bOriginal)
    {
        if (!Practice.IsNone() || Client->Crowd || !Client->Drill.IsNone()) return false;
        if (!Vigil::FirstHero(Profile.Current().Hero))
        {
            Warn(TEXT("Choose Martim, Eudokia or Thekla to play the original night."));
            return false;
        }
        bFoundry=bSounder=bHour=bKeeper=false;
    }
    if (Host && GetNetMode()==NM_Standalone && HasRoomService())
    {
        M->Room=MakeShared<FVigilCompany>();
        if (!M->Room->Link.Open(RoomURL()))
        {
            M->Room.Reset(); Warn(TEXT("Room service unavailable. Check your connection.")); return false;
        }
    }
    else if (Host && GetNetMode()!=NM_ListenServer)
    {
        const FString Options=FString::Printf(TEXT("listen?LAN?VState=%s?VDifficulty=%s?VFoundry=%d?VSounder=%d?VHour=%d?VKeeper=%d?VOriginal=%d"),
            *State.ToString(),*Difficulty.ToString(),int32(bFoundry),int32(bSounder),int32(bHour),int32(bKeeper),int32(bOriginal));
        UGameplayStatics::OpenLevel(this,TEXT("/Engine/Maps/Entry"),true,Options);
        return true;
    }
    auto& C=*Client;
    C.DawnSeconds=-1.f;
    C.DawnCaptured=false;
    C.Victory=FVigilVictory();
    C.Paid=C.Closing=false; C.RosterIndex=Profile.Active; C.Active=true; C.Camera=FVigilCamera();
    if (!FParse::Value(FCommandLine::Get(),TEXT("VigilSeed="),C.Seed))
        C.Seed=int32(FGuid::NewGuid().A & MAX_int32);
    C.Pending.Reset(); C.ResetAccess(); C.Access.Cancel=false; C.Seq=C.CancelSequence=0;
    C.bAutostarted=false; C.InputClock=C.IntentAge=0; C.ControlAt=-1;
    C.B=FVigilFrame(); C.Guest.Reset();
    M->Open(*this,Profile.ComputeStats(),Profile.Current().Name,State,Difficulty,Host,C.Seed,
        Practice.IsNone() ? bFoundry : Practice==TEXT("bellfounder"),
        Practice.IsNone() ? bSounder : Practice==TEXT("sounder"),
        Practice.IsNone() ? bHour : Practice==TEXT("horologist"),
        Practice.IsNone() ? bKeeper : Practice==TEXT("keeper"),bOriginal);
    M->Sim.GentleTiming=!Host && !M->Sim.Online && Profile.Settings.bGentleTiming;
    if (!Practice.IsNone())
    {
        if (!VigilPractice::Begin(M->Sim,Practice))
        {
            M->ReturnToHub(); FighterId=0; C.Active=false;
            Visible=FVigilFrame(); Preview(0);
            Warn(TEXT("Could not start this rehearsal."));
            return false;
        }
        M->Broadcast(true);
        UE_LOG(LogVigil,Display,TEXT("VIGIL_PRACTICE target=%s state=%s hero=%s"),
            *Practice.ToString(),*M->Sim.State.ToString(),*Profile.Current().Hero.ToString());
        return true;
    }
    if (!Host)
    {
        static const FName Roster[]={TEXT("toxotes"),TEXT("kandelaptes"),TEXT("varangian"),TEXT("martim"),
            TEXT("spatharios"),TEXT("melodos"),TEXT("alchemist")};
        int32 I=1;
        for (FName Hero:Roster)
        {
            if (I>=C.PartySize) break;
            if (Hero==Profile.Current().Hero || (bOriginal && !Vigil::FirstHero(Hero))) continue;
            FVigilBuild B; B.Hero=Hero;
            M->Sim.AddHero(B,FString::Printf(TEXT("Witness %d"),I++));
        }
        if (bOriginal && I<C.PartySize)
        {
            // The fourth test seat may share a class, as a network guest can.
            FVigilBuild B; B.Hero=Profile.Current().Hero;
            M->Sim.AddHero(B,FString::Printf(TEXT("Witness %d"),I));
        }
        M->BeginNight(C.FirstWatch,C.BossOnly);
        if (C.Crowd)
        {
            M->Crowd=true;
            VigilCrowd::Begin(M->Sim,FighterId);
            M->Broadcast(true);
        }
    }
    return true;
}

namespace
{
    FString RoomURL()
    {
        FString URL;
        if (!FParse::Value(FCommandLine::Get(),TEXT("VigilRelay="),URL))
            GConfig->GetString(TEXT("Vigil.Cooperation"),TEXT("Relay"),URL,GGameIni);
        URL.TrimStartAndEndInline();
        if (URL.StartsWith(TEXT("wss://")) || URL.StartsWith(TEXT("ws://127.0.0.1:")) ||
            URL.StartsWith(TEXT("ws://localhost:"))) return URL;
        return {};
    }
}

bool AVigilController::HasRoomService() const
{
    return !RoomURL().IsEmpty();
}

bool AVigilController::EnterAddress(FString Address)
{
    Address.TrimStartAndEndInline();
    if (Address.Len()>80 || Address.IsEmpty()) return false;
    if (Address.Len()==5 && HasRoomService() && !Address.Contains(TEXT(".")) && !Address.Contains(TEXT(":")))
    {
        auto* M=GetWorld()->GetAuthGameMode<AVigilMode>();
        if (!Client || !M || Client->Active || M->Room) return false;
        M->Room=MakeShared<FVigilCompany>();
        M->Room->bJoining=true;
        if (!M->Room->Link.Open(RoomURL(),Address.ToUpper()))
        {
            M->Room.Reset(); return false;
        }
        if (Client->IsTest) FParse::Value(FCommandLine::Get(),TEXT("VigilDropAt="),M->Room->TestDropAt);
        Client->bRemote=Client->Active=true;
        Client->RosterIndex=Profile.Active;
        Client->Paid=false; Client->Seq=Client->SnapshotCount=0;
        Client->B=FVigilFrame(); Client->Guest.Reset(); Client->ResetAccess(); Client->CancelSequence=0; Client->Access.Cancel=false;
        return true;
    }
    FString Name,Port;
    if (!Address.Split(TEXT(":"),&Name,&Port)) { Name=Address; Port=TEXT("7777"); }
    const int32 P=FCString::Atoi(*Port);
    if (Name.IsEmpty() || !Port.IsNumeric() || P<1 || P>65535) return false;
    for (TCHAR Ch:Name)
        if (!(FChar::IsAlnum(Ch) || Ch==TEXT('.') || Ch==TEXT('-'))) return false;
    if (Name.Equals(TEXT("localhost"),ESearchCase::IgnoreCase)) Name=TEXT("127.0.0.1");
    ClientTravel(FString::Printf(TEXT("%s:%d"),*Name,P),TRAVEL_Absolute);
    return true;
}

bool AVigilController::Menu(FName Command,FString Argument)
{
    if (!Client || Client->Checking) return false;
    auto& C=*Client;
    if (Command==TEXT("sound"))
    {
        if (C.Scene.IsValid()) C.Audio.UI(FName(*Argument));
        return true;
    }
    if (C.Closing) return false;
    if (Command==TEXT("skipdawn"))
    {
        if (!C.Active || !VigilDawn::CanSkip(Visible,C.DawnSeconds)) return false;
        C.DawnSeconds=Visible.DawnSeconds=5.f;
        return true;
    }
    if (Command==TEXT("quit") || Command==TEXT("hub"))
    {
        CloseNight(Command==TEXT("quit"));
        return true;
    }
    if (!C.Active && (Command==TEXT("retryload") || Command==TEXT("retrysave") || Command==TEXT("newprofile") || Command==TEXT("savecopy")))
    {
        if (C.IsTest) return false;
        const bool Create=Command==TEXT("newprofile");
        const bool Copy=Command==TEXT("savecopy");
        if (Create && !Profile.bLoadFailed) return false;
        if (Copy && (Profile.bLoadFailed || !Profile.bSaveFailed)) return false;
        const bool OK=Create ? Profile.CreateSlot(FVigilProfile::UnusedSlotName()) :
            Copy ? Profile.SaveAs(FVigilProfile::UnusedSlotName()) : Profile.Retry();
        if (!OK) { Warn(Profile.Message); return false; }
        if ((Create || Copy) && !Profile.RememberSlot())
            Warn(FString::Printf(TEXT("Profile %s opened. Select it again next time."),*Profile.CurrentSlot()));
        else if (Copy) Warn(FString::Printf(TEXT("Playing on the saved copy, %s."),*Profile.CurrentSlot()));
        else Warn(Command==TEXT("retrysave") ? TEXT("Changes saved.") : TEXT("Profile ready."));
        C.RosterIndex=Profile.Active;
        C.LastPage=NAME_None;
        ApplySettings(); Preview(0);
        return true;
    }
    if (Profile.bLoadFailed && Command!=TEXT("profile")) return false;
    auto* M=GetWorld()->GetAuthGameMode<AVigilMode>();
    if (Command==TEXT("practice") && !C.Active)
    {
        TArray<FString> Parts;
        Argument.ParseIntoArrayWS(Parts);
        if (Parts.Num()!=3 || Parts[0].Equals(TEXT("none"),ESearchCase::IgnoreCase)) return false;
        return LaunchNight(FName(*Parts[1]),FName(*Parts[2]),false,FName(*Parts[0]));
    }
    if (Command==TEXT("retry"))
    {
        if (!C.Active || !M || M->Sim.Online || M->Sim.Practice.IsNone() || GetNetMode()!=NM_Standalone) return false;
        const FName Target=M->Sim.Defence ? FName(TEXT("guard_post")) : M->Sim.Practice;
        const FName State=M->Sim.State, Difficulty=M->Sim.Difficulty;
        CloseNight(false);
        return LaunchNight(State,Difficulty,false,Target);
    }
    if (Command==TEXT("solo") || Command==TEXT("host"))
    {
        TArray<FString> Parts;
        Argument.ParseIntoArrayWS(Parts);
        if (Parts.Num()==0) return LaunchNight(TEXT("gilded"),TEXT("lamplight"),Command==TEXT("host"));
        if (Parts.Num()<2 || Parts.Num()>6) return false;
        if (Parts.Num()==3 && Parts[2]==TEXT("original"))
            return LaunchNight(FName(*Parts[0]),FName(*Parts[1]),Command==TEXT("host"),NAME_None,false,false,false,false,true);
        bool Foundry=false, Sounder=false, Hour=false, Keeper=false;
        for (int32 I=2; I<Parts.Num(); ++I)
        {
            if (!Foundry && Parts[I]==TEXT("bellfounder")) Foundry=true;
            else if (!Sounder && Parts[I]==TEXT("sounder")) Sounder=true;
            else if (!Hour && Parts[I]==TEXT("horologist")) Hour=true;
            else if (!Keeper && Parts[I]==TEXT("keeper")) Keeper=true;
            else return false;
        }
        return LaunchNight(FName(*Parts[0]),FName(*Parts[1]),Command==TEXT("host"),NAME_None,Foundry,Sounder,Hour,Keeper);
    }
    if (Command==TEXT("join") && !C.Active)
    {
        const bool OK=EnterAddress(Argument);
        if (!OK) Warn(TEXT("Enter an IP address and optional port, for example 192.168.1.8:7777."));
        return OK;
    }
    if (Command==TEXT("profile") && !C.Active)
    {
        if (C.IsTest || !SavedProfiles().Contains(Argument) || !Profile.SwitchSlot(Argument)) return false;
        if (!C.IsTest && !Profile.RememberSlot()) Warn(TEXT("The saved fighters opened. Select this profile again on your next visit."));
        C.RosterIndex=Profile.Active; C.LastPage=NAME_None;
        ApplySettings(); Preview(0);
        return true;
    }
    if (Command==TEXT("pause") || Command==TEXT("resume"))
    {
        Visible.Paused=Command==TEXT("pause");
        if (M && !M->Sim.Online) M->Sim.Paused=Visible.Paused;
        ResetControl(Visible.Paused);
        return true;
    }
    if (Command==TEXT("settings")) { ApplySettings(); return true; }
    if (Command==TEXT("ready") || Command==TEXT("start") || Command==TEXT("boon") || Command==TEXT("oath") ||
        Command==TEXT("ring") || Command==TEXT("purse"))
    {
        if (!FighterId || !C.Active) return false;
        if (M && M->Room && M->Room->bJoining) return M->Room->Decide(C.B,Command,FName(*Argument));
        if (M)
        {
            if (Command==TEXT("start") && M->Sim.Phase==TEXT("waiting") && M->Sim.Host==FighterId)
            {
                if (M->Room && !M->Room->Link.IsReady()) return false;
                for (const auto& B:M->Sim.Bodies) if (B.IsHero() && !B.Ready) return false;
                M->BeginNight(C.FirstWatch,C.BossOnly); return true;
            }
            const bool OK=M->Sim.Choose(FighterId,Command,FName(*Argument));
            if (OK) M->Broadcast(true);
            return OK;
        }
        ServerDecide(Command,FName(*Argument)); return true;
    }
    const bool Settings=Command==TEXT("setting") || Command==TEXT("bind") || Command==TEXT("resetsettings") || Command==TEXT("resetkeys") ||
        Command==TEXT("padbind") || Command==TEXT("padreset");
    if (C.Active && !Settings) return false;
    const bool OK=Profile.Command(Command,Argument);
    if (OK && Settings) ApplySettings();
    return OK;
}

TArray<FString> AVigilController::SavedProfiles() const
{
    if (Client && Client->IsTest) return {Profile.CurrentSlot()};
    return Profile.bLoadFailed ? Profile.FallbackSlots() : FVigilProfile::ListSlots();
}

FString AVigilController::CurrentProfile() const
{
    return Profile.CurrentSlot();
}

void AVigilController::CloseNight(bool Quit)
{
    if (!Client || Client->Closing) return;
    auto& C=*Client;
    SaveResult(C.bRemote && C.SnapshotCount ? C.B : Visible,true);
    FlushProfile();
    auto* M=GetWorld()->GetAuthGameMode<AVigilMode>();
    C.Closing=true;
    auto Leave=[this,Quit]()
    {
        if (!Client) return;
        auto& State=*Client;
        State.Active=false; State.DawnSeconds=-1.f;
        auto* Mode=GetWorld()->GetAuthGameMode<AVigilMode>();
        if (Mode && Mode->Room) Mode->Room->Link.Close();
        if (Quit) { UKismetSystemLibrary::QuitGame(this,this,EQuitPreference::Quit,false); return; }
        if (!Mode || GetNetMode()!=NM_Standalone)
        {
            UGameplayStatics::OpenLevel(this,TEXT("/Engine/Maps/Entry"),true);
            return;
        }
        Mode->ReturnToHub(); FighterId=0;
        State.Paid=State.bRemote=State.Closing=false;
        State.SnapshotCount=0; State.Camera=FVigilCamera(); State.Pending.Reset();
        State.ResetAccess(); State.CancelSequence=0; State.Access.Cancel=false;
        Visible=FVigilFrame(); Preview(0);
    };
    if (M && M->BankCompany(FighterId))
    {
        // Allow the final reliable snapshot to reach active guests before travel.
        FTimerHandle Delay;
        GetWorldTimerManager().SetTimer(Delay,FTimerDelegate::CreateWeakLambda(this,Leave),.75f,false);
    }
    else Leave();
}

void AVigilController::ApplySettings()
{
    const auto& S=Profile.Settings;
    int32 Q=S.Quality==TEXT("low") ? 0 : S.Quality==TEXT("medium") ? 1 : S.Quality==TEXT("ultra") ? 3:2;
    const FName Override=Option(TEXT("VigilQuality="),TEXT(""));
    if (!Override.IsNone()) Q=Override==TEXT("low")?0:Override==TEXT("medium")?1:Override==TEXT("ultra")?3:2;
    Visible.Quality=Q;
    if (Client) Client->Quality=Q;
    if (auto* M=GetWorld()->GetAuthGameMode<AVigilMode>(); M && !M->Sim.Online)
    {
        M->Sim.Freeze=S.Freeze;
        M->Sim.GentleTiming=S.bGentleTiming;
        Visible.GentleTiming=S.bGentleTiming;
    }
    CV(TEXT("r.ScreenPercentage"),Q==0?72.f:Q==1?85.f:100.f);
    CV(TEXT("r.MotionBlurQuality"),S.EffectiveMotionBlur()>.005f && Q>=2 ? 3.f:0.f);
    CV(TEXT("r.ShadowQuality"),Q==0 ? 2.f : Q==1 ? 3.f : 5.f);
    CV(TEXT("r.AmbientOcclusionLevels"),Q==0?0.f:-1.f);
    CV(TEXT("r.BloomQuality"),Q==0?2.f:4.f);
    CV(TEXT("r.TemporalAA.Quality"),Q==0?1.f:2.f);
}

bool AVigilController::FlushProfile()
{
    if (!Profile.bSaveFailed) return true;
    if (Profile.Save()) return true;
    Warn(Profile.Message.IsEmpty()?TEXT("Changes are still in memory. Retry in the narthex."):Profile.Message);
    return false;
}

void AVigilController::RoomEnded()
{
    if (!Client || !Client->Active || Client->Paid || Client->Checking || Client->Closing) return;
    // The latest authority snapshot carries earned loot. Interpolation may
    // still be showing the previous reward, and clients never predict XP.
    const auto& Last=Client->bRemote && Client->SnapshotCount ? Client->B : Visible;
    if (!Last.Online || Last.NightId.IsEmpty()) return;
    SaveResult(Last,true,true);
}

void AVigilController::SaveResult(const FVigilFrame& F,bool Abandon,bool Interrupted)
{
    if (!Client || Client->Paid || !Client->Active || !F.Practice.IsNone() || F.NightId.IsEmpty() ||
        F.Phase==TEXT("hub") || F.Phase==TEXT("waiting")) return;
    const auto* P=F.Find(FighterId);
    if (!P || (!Abandon && F.Phase!=TEXT("over") && !P->RungOut && !P->Out)) return;
    FVigilNightResult N;
    N.Id=FString::Printf(TEXT("%s_%d"),*F.NightId,FighterId); N.Watch=P->SettlementWatch(F.Watch); N.Killer=P->Killer; N.XP=P->Experience;
    const bool CutOff=Interrupted && F.Online && !P->Out && !P->RungOut && F.Phase!=TEXT("over");
    N.Outcome=P->SettlementOutcome(F.Result,CutOff);
    N.Banked=CutOff ? P->Tesserae : N.Outcome==TEXT("fell") ? 0:P->Banked;
    N.Lost=N.Outcome==TEXT("fell") ? P->Tesserae:0;
    N.Drops=P->Drops; N.Purse=P->Purse;
    Client->Paid=Profile.ApplyNight(N,Client->RosterIndex) || Profile.Receipts.Contains(N.Id);
    UE_LOG(LogVigil,Display,TEXT("VIGIL_RESULT %s watch=%d xp=%d bank=%d lost=%d saved=%d disk=%d interrupted=%d"),
        *N.Outcome.ToString(),N.Watch,N.XP,N.Banked,N.Lost,int32(Client->Paid),int32(Client->Paid && !Profile.bSaveFailed),int32(CutOff));
    if (!Client->Paid || Profile.bSaveFailed) Warn(TEXT("Your reward could not be saved to disk."));
}
