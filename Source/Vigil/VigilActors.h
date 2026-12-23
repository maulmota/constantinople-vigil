#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "Engine/DataAsset.h"
#include "VigilActors.generated.h"

class AActor;
class USkeletalMesh;
struct FVigilFrame;

/** The complete cooked actor, including the native mesh, animation tracks and marker table. */
UCLASS()
class VIGIL_API UVigilActorData final : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(VisibleAnywhere, Category="Vigil")
    TObjectPtr<USkeletalMesh> Mesh;

    UPROPERTY()
    TArray<uint8> Motion;
};

/** Offline build step. No editor, glTF decoder or external source files are needed in the game. */
UCLASS()
class VIGIL_API UVigilActorsCommandlet final : public UCommandlet
{
    GENERATED_BODY()
public:
    UVigilActorsCommandlet();
    virtual int32 Main(const FString& Params) override;
};

class VIGIL_API FVigilActors final
{
public:
    FVigilActors();
    ~FVigilActors();
    FVigilActors(const FVigilActors&) = delete;
    FVigilActors& operator=(const FVigilActors&) = delete;

    void Init(AActor* Owner);
    void Update(const FVigilFrame& Frame, float DeltaSeconds);
    bool Socket(int32 Id, FName Name, FVector& Out) const;
    /** Nonblocking. The selected fighter's high-detail mesh and face maps are resident. */
    bool PreviewReady(int32 Id) const;
    void Shutdown();

private:
    struct FImpl;
    TUniquePtr<FImpl> Impl;
};
