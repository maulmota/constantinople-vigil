#include "VigilMode.h"
#include "VigilPractice.h"
#include "VigilController.h"
#include "VigilHUD.h"
#include "VigilWire.h"
#include "VigilCompany.h"
#include "VigilCrowd.h"
#include "Components/SceneComponent.h"
#include "Engine/Engine.h"
#include "Engine/NetDriver.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "SocketSubsystem.h"
#include "IPAddress.h"

DEFINE_LOG_CATEGORY_STATIC(LogVigilNight,Log,All);

void UVigilGameInstance::Init()
{
    Super::Init();
    if (GEngine) GEngine->OnNetworkFailure().AddUObject(this,&UVigilGameInstance::Failure);
}
void UVigilGameInstance::Shutdown()
{
    if (GEngine) GEngine->OnNetworkFailure().RemoveAll(this);
    Super::Shutdown();
}
void UVigilGameInstance::Failure(UWorld* World,UNetDriver* Driver,ENetworkFailure::Type Type,const FString& Message)
{
    if (World && World!=GetWorld()) return;
    if (World && World->GetNetMode()==NM_ListenServer && Type==ENetworkFailure::ConnectionLost) return;
    // Engine diagnostics include driver names, elapsed times and addresses.
    // Leave those in the log. Use the completed receipt for the player.
    Alert=TEXT("Could not reach that night. Check the address and try again.");
    if (auto* C=Cast<AVigilController>(GetFirstLocalPlayerController()))
    {
        // A failed join has no earnings. An interrupted guest with a live
        // snapshot settles before travel can destroy the player controller.
        if (World && World->GetNetMode()==NM_Client)
        {
            const FString Night=C->Frame().NightId;
            C->RoomEnded();
            if (!Night.IsEmpty())
            {
                const auto& Receipt=C->Profile.Last;
                if (C->Profile.bSaveFailed)
                    Alert=TEXT("Connection lost. Your progress is in memory. Retry saving in the narthex.");
                else if (Receipt.Id.StartsWith(Night+TEXT("_")))
                    Alert=FString::Printf(TEXT("Connection lost. Saved %d XP and %d tesserae."),Receipt.XP,Receipt.Banked);
                else Alert=TEXT("The connection to the host was lost.");
            }
        }
        C->Warn(Alert);
    }
}

AVigilAnchor::AVigilAnchor()
{
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Seat")));
    bReplicates=true; SetReplicateMovement(false);
    PrimaryActorTick.bCanEverTick=false;
    SetActorEnableCollision(false);
}

AVigilMode::AVigilMode()
{
    PlayerControllerClass=AVigilController::StaticClass();
    HUDClass=AVigilHUD::StaticClass();
    DefaultPawnClass=AVigilAnchor::StaticClass();
    SpectatorClass=nullptr;
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.bStartWithTickEnabled=true;
    PrimaryActorTick.TickGroup=TG_PostPhysics;
}

void AVigilMode::InitGame(const FString& MapName,const FString& Options,FString& ErrorMessage)
{
    Super::InitGame(MapName,Options,ErrorMessage);
    Sim.Reset(1,TEXT("gilded"),TEXT("lamplight"));
    Sim.Phase=TEXT("hub");
}

AActor* AVigilMode::ChoosePlayerStart_Implementation(AController* Player) { return this; }
void AVigilMode::RestartPlayer(AController* NewPlayer)
{
    if (NewPlayer && !NewPlayer->GetPawn()) RestartPlayerAtTransform(NewPlayer,FTransform::Identity);
}

bool AVigilMode::CanEnter() const
{
    if (!Sim.Online || Sim.Phase==TEXT("over")) return false;
    if (Sim.Phase==TEXT("waiting") || Sim.Phase==TEXT("choice") || Sim.Phase==TEXT("boon")) return true;
    return Sim.Watch==1 && Sim.Fighting() && Sim.Tick-Started<=1200;
}

void AVigilMode::PreLogin(const FString& Options,const FString& Address,const FUniqueNetIdRepl& UniqueId,FString& ErrorMessage)
{
    Super::PreLogin(Options,Address,UniqueId,ErrorMessage);
    if (!ErrorMessage.IsEmpty()) return;
    if (!CanEnter()) ErrorMessage=TEXT("Join between Watches when the lamps are lit.");
    if (GetNumPlayers()>=4) ErrorMessage=TEXT("All four places are taken.");
}

void AVigilMode::Logout(AController* Exiting)
{
    if (const auto* C=Cast<AVigilController>(Exiting); C && C->FighterId && !C->IsLocalController())
    {
        Sim.RemoveHero(C->FighterId);
        UE_LOG(LogVigilNight,Display,TEXT("VIGIL_LEAVE id=%d party=%d"),C->FighterId,Sim.Party());
    }
    Super::Logout(Exiting);
}

bool AVigilMode::BankCompany(int32 LeavingHost)
{
    if (!Sim.Online || LeavingHost!=Sim.Host || Sim.Phase==TEXT("hub") || Sim.Phase==TEXT("waiting") || Sim.Phase==TEXT("over")) return false;
    bool Active=false;
    for (auto& P:Sim.Bodies) if (P.IsHero() && P.Id!=LeavingHost && !P.RungOut && !P.Out)
    {
        // Closing the room must not penalize the players who elected to stay.
        // Bank only the loot already earned. No award for an unfinished Watch.
        P.RungOut=true;
        P.RungWatch=Sim.Watch;
        P.RungDawn=false;
        P.Vote=TEXT("ring");
        P.Banked=P.Tesserae;
        Sim.Emit(TEXT("ringOut"),P.Id).Amount=float(P.Banked);
        Active=true;
    }
    if (Active)
    {
        Sim.Phase=TEXT("over"); Sim.Result=TEXT("rang_out"); Sim.Until=0;
        Broadcast(true);
    }
    return Active;
}

void AVigilMode::ReturnToHub()
{
    Room.Reset(); Crowd=false;
    Sim.Reset(1,TEXT("gilded"),TEXT("lamplight"));
    Sim.Phase=TEXT("hub"); Pending.Reset(); RoomHistory.Reset(); PreviousPhase=NAME_None; Sent=-100; Accumulator=IdleTime=0;
}

void AVigilMode::Open(AVigilController& Host,const FVigilBuild& Build,const FString& Name,FName State,FName Difficulty,bool IsOnline,int32 Seed,bool bFoundry,bool bSounder,bool bHour,bool bKeeper,bool bOriginal)
{
    Sim.Reset(Seed,State,Difficulty,IsOnline);
    Sim.Original=bOriginal;
    Sim.Bellfounder=!bOriginal && bFoundry;
    Sim.Sounding=!bOriginal && bSounder;
    Sim.Hour=!bOriginal && bHour;
    Sim.Keeper=!bOriginal && bKeeper;
    Pending.Reset(); RoomHistory.Reset(); PreviousPhase=NAME_None; Sent=-100; Accumulator=IdleTime=0;
    Host.FighterId=Sim.AddHero(Build,Name).Id;
    Sim.Freeze=IsOnline ? 1.f : Host.Profile.Settings.Freeze;
    if (IsOnline) Sim.Find(Host.FighterId)->Ready=true;
    if (IsOnline && !Room)
    {
        int32 Port=GetWorld()->URL.Port;
        if (auto* Driver=GetWorld()->GetNetDriver())
            if (const auto IP=Driver->GetLocalAddr()) Port=IP->GetPort();
        FString Address=TEXT("127.0.0.1");
        if (ISocketSubsystem* Sockets=ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM))
        {
            TArray<TSharedPtr<FInternetAddr>> Adapters;
            Sockets->GetLocalAdapterAddresses(Adapters);
            for (const auto& IP:Adapters)
            {
                if (!IP.IsValid()) continue;
                FString Candidate=IP->ToString(false);
                if (Candidate.Contains(TEXT(":")) || Candidate.StartsWith(TEXT("127.")) || Candidate.StartsWith(TEXT("169.254."))) continue;
                Address=Candidate;
                if (Address.StartsWith(TEXT("192.168.")) || Address.StartsWith(TEXT("10."))) break;
            }
        }
        Sim.Address=FString::Printf(TEXT("%s:%d"),*Address,Port);
    }
    Host.ReceiveLocal(Sim);
    UE_LOG(LogVigilNight,Display,TEXT("VIGIL_OPEN online=%d state=%s difficulty=%s hero=%s port=%d watch3=%s watch6=%s watch9=%s watch12=%s format=%s"),
           int32(IsOnline),*Sim.State.ToString(),*Sim.Difficulty.ToString(),*Build.Hero.ToString(),GetWorld()->URL.Port,bFoundry ? TEXT("bellfounder") : TEXT("chain_warden"),
           bOriginal ? TEXT("chain_warden") : bSounder ? TEXT("sounder") : TEXT("porphyry_empress"),
           bOriginal ? TEXT("chain_warden") : bHour ? TEXT("horologist") : TEXT("quadriga"),
           bOriginal ? TEXT("none") : bKeeper ? TEXT("keeper") : TEXT("echo"),bOriginal ? TEXT("original") : TEXT("expanded"));
}

void AVigilMode::Enter(AVigilController& Guest,const FVigilBuild& Build,const FString& Name)
{
    if (Guest.FighterId || !CanEnter() || (Sim.Original && !Vigil::FirstHero(Build.Hero))) return;
    int32 Occupied=0;
    for (const auto& B:Sim.Bodies) Occupied+=B.IsHero();
    if (Occupied>=4) return;
    Guest.FighterId=Sim.AddHero(Build,Name).Id;
    UE_LOG(LogVigilNight,Display,TEXT("VIGIL_JOIN id=%d hero=%s party=%d"),Guest.FighterId,*Build.Hero.ToString(),Sim.Party());
    Broadcast(true);
}

void AVigilMode::BeginNight(int32 Watch,bool BossOnly)
{
    Started=Sim.Tick;
    Sim.Start(Watch,BossOnly);
    Broadcast(true);
}

void AVigilMode::Broadcast(bool Force,bool Resumed)
{
    const bool Transition=PreviousPhase!=Sim.Phase;
    const bool Critical=Force || Transition;
    if (Transition)
    {
        UE_LOG(LogVigilNight,Display,TEXT("VIGIL_PHASE %s watch=%d wave=%d party=%d tick=%d"),
               *Sim.Phase.ToString(),Sim.Watch,Sim.Wave,Sim.Party(),Sim.Tick);
        PreviousPhase=Sim.Phase;
    }
    if (Sim.Online)
    {
        Sim.EventSequence+=Sim.Events.Num();
        Pending.Append(Sim.Events);
    }
    const bool Send=Sim.Online && (Critical || Sim.Tick-Sent>=2);
    TArray<uint8> Bytes;
    if (Send)
    {
        if (Room)
        {
            // Ordered sockets need no overlap during normal play. Keep a short
            // suffix on the host for a seat that briefly loses its connection.
            RoomHistory.Append(Pending);
            VigilWire::TrimHistory(RoomHistory,Sim.Tick,true);
        }
        const auto EncodeWith=[&](TArray<FVigilEvent>& History)
        {
            Swap(Sim.Events,History);
            const bool Ok=VigilWire::Encode(Sim,Bytes);
            Swap(Sim.Events,History);
            return Ok;
        };
        const bool Recovered=Room && Resumed && RoomHistory.Num()>=Pending.Num() && EncodeWith(RoomHistory);
        if (!Recovered && !EncodeWith(Pending))
        {
            // Drop cosmetics before dropping a critical state transition.
            Pending.Reset();
            if (!EncodeWith(Pending)) UE_LOG(LogVigilNight,Error,TEXT("Vigil snapshot overflow at %d"),Sim.Tick);
        }
        // Local presentation still gets only this step's events.
        if (Room) Pending.Reset();
        else VigilWire::TrimHistory(Pending,Sim.Tick);
        Sent=Sim.Tick;
    }
    if (Room && Send) Room->Broadcast(Bytes);
    for (auto It=GetWorld()->GetPlayerControllerIterator();It;++It)
    {
        auto* PC=Cast<AVigilController>(It->Get());
        if (!PC || !PC->FighterId) continue;
        if (PC->IsLocalController()) PC->ReceiveLocal(Sim);
        else if (Send && !Bytes.IsEmpty()) PC->SendView(Bytes,Critical);
    }
    Sim.Events.Reset();
}

void AVigilMode::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (const auto Connection=Room)
        if (auto* Local=Cast<AVigilController>(GetWorld()->GetFirstPlayerController())) Connection->Tick(*this,*Local);
    if (Sim.Phase==TEXT("hub") || Sim.Paused) return;
    if (Sim.Phase==TEXT("over")) return;
    Accumulator=FMath::Min(Accumulator+DeltaSeconds,0.20);
    while (Accumulator+1.e-8>=1.0/60.0)
    {
        Accumulator-=1.0/60.0;
        if (Crowd) VigilCrowd::Step(Sim);
        else
        {
            if (Room) Room->Step(Sim);
            for (auto It=GetWorld()->GetPlayerControllerIterator();It;++It)
                if (auto* PC=Cast<AVigilController>(It->Get()); PC && PC->FighterId)
                    PC->ControlStep(Sim);
            if (!Sim.Practice.IsNone()) VigilPractice::Step(Sim);
            else Sim.Step();
        }
        if (Sim.Online && Sim.Tick-Sent>=2) Broadcast();
        if (Sim.Phase==TEXT("over") || Sim.Paused) break;
    }
    if (!Sim.Online || Sim.Tick!=Sent || !Sim.Events.IsEmpty() || PreviousPhase!=Sim.Phase)
        Broadcast();
}
