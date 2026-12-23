#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/Pawn.h"
#include "Engine/GameInstance.h"
#include "VigilSim.h"
#include "VigilMode.generated.h"

class AVigilController;

UCLASS()
class VIGIL_API UVigilGameInstance : public UGameInstance
{
    GENERATED_BODY()
public:
    virtual void Init() override;
    virtual void Shutdown() override;
    void Failure(UWorld* World,UNetDriver* Driver,ENetworkFailure::Type Type,const FString& Message);
    FString Alert;
    // A map change must not discard a failed write or grant a second receipt.
    TSharedPtr<struct FVigilProfile> PendingProfile;
    FString TestSlot;
    bool Launched=false;
};

UCLASS()
class VIGIL_API AVigilAnchor : public APawn
{
    GENERATED_BODY()
public:
    AVigilAnchor();
};

UCLASS()
class VIGIL_API AVigilMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    AVigilMode();
    virtual void InitGame(const FString& MapName,const FString& Options,FString& ErrorMessage) override;
    virtual void PreLogin(const FString& Options,const FString& Address,const FUniqueNetIdRepl& UniqueId,FString& ErrorMessage) override;
    virtual void Logout(AController* Exiting) override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void RestartPlayer(AController* NewPlayer) override;
    virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;

    FVigilSim Sim;
    TSharedPtr<struct FVigilCompany> Room;
    bool Crowd=false;
    bool BankCompany(int32 LeavingHost);
    bool CanEnter() const;
    void Open(AVigilController& Host,const FVigilBuild& Build,const FString& Name,FName State,FName Difficulty,bool IsOnline,int32 Seed,bool bFoundry,bool bSounder,bool bHour,bool bKeeper,bool bOriginal);
    void Enter(AVigilController& Guest,const FVigilBuild& Build,const FString& Name);
    void ReturnToHub();
    void BeginNight(int32 Watch=1,bool BossOnly=false);
    void Broadcast(bool Force=false,bool Resumed=false);
    double Accumulator=0;

private:
    FName PreviousPhase;
    int32 Started=0, Sent=-100;
    float IdleTime=0;
    TArray<FVigilEvent> Pending, RoomHistory;
};
