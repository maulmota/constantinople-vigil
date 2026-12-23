#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "VigilProfile.h"
#include "VigilController.generated.h"

class AVigilMode;
class AVigilHUD;
struct FVigilSim;
struct FVigilClient;

UCLASS()
class VIGIL_API AVigilController : public APlayerController
{
    GENERATED_BODY()
public:
    AVigilController();
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void PlayerTick(float DeltaSeconds) override;
    virtual bool InputKey(const FInputKeyEventArgs& Params) override;
    virtual void UpdateCameraManager(float DeltaSeconds) override;
    virtual void CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult) override;

    void SuspendControls();
    bool HasRoomService() const;
    TArray<FString> SavedProfiles() const;
    FString CurrentProfile() const;
    FVigilProfile Profile;
    const FVigilFrame& Frame() const { return Visible; }
    bool Menu(FName Command,FString Argument=FString());
    int32 FighterId=0;
    void ControlStep(FVigilSim& Sim);
    void SendView(const TArray<uint8>& Bytes,bool Critical);
    void Warn(const FString& Message);
    void RoomEnded();
    bool ActorSocket(int32 Id,FName Socket,FVector& Out) const;
    bool ActorPreviewReady(int32 Id) const;
    void ReceiveLocal(const FVigilFrame& State);

private:
    friend struct FVigilCompany;
    void SendDecision(FName Command,FName Value);
    void CloseNight(bool Quit);
    UFUNCTION(Server,Reliable) void ServerJoin(const TArray<uint8>& Data);
    UFUNCTION(Server,Unreliable) void ServerIntent(int32 Seq,float X,float Z,float Aim,int32 Buttons,int32 LockId);
    UFUNCTION(Server,Reliable) void ServerPress(int32 Seq,float X,float Z,float Aim,int32 Buttons,int32 LockId,int32 SourceTick);
    UFUNCTION(Server,Reliable) void ServerDecide(FName Command,FName Value);
    UFUNCTION(Client,Unreliable) void ClientView(const TArray<uint8>& Data,int32 Id);
    UFUNCTION(Client,Reliable) void ClientStory(const TArray<uint8>& Data,int32 Id);
    UFUNCTION(Client,Reliable) void ClientReason(const FString& Message);

    TSharedPtr<FVigilClient> Client;
    FVigilFrame Visible;
    FVigilInput Remote;
    int32 LastPress=0;
    float Silence=0;
    void AcceptView(const TArray<uint8>& Data,int32 Id);
    void Preview(float Dt);
    void SaveResult(const FVigilFrame& State,bool Abandon=false,bool Interrupted=false);
    bool FlushProfile();
    void SetupLocal();
    bool LaunchNight(FName State,FName Difficulty,bool Host,FName Practice=NAME_None,bool bFoundry=false,bool bSounder=false,bool bHour=false,bool bKeeper=false,bool bOriginal=false);
    bool EnterAddress(FString Address);
    void ResetControl(bool InMenu);
    void LocalInput(float Dt);
    FVigilInput Sample(const FVigilFrame& State);
    void Presentation(float Dt);
    void ApplySettings();
    void RunChecks();
    void Proof(float Dt);
};
