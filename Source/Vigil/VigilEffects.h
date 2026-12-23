#pragma once

#include "CoreMinimal.h"
#include "Components/MeshComponent.h"
#include "VigilEffects.generated.h"

struct FVigilFrame;
struct FVigilEffectMailbox;
class FVigilActors;

// Eye depth is measured along the camera's forward axis in centimetres.
// The HUD uses these bounds to keep floating damage clear of the 3D Mark.
namespace VigilEffectPlacement
{
    inline constexpr float EyeHalfWidth = 34.f;
    inline constexpr float EyeHalfHeight = 20.4f;
    inline constexpr float EyeBob = 3.f;
    inline float EyeScale(float Depth) { return FMath::Clamp(.78f + .00043f * Depth, .90f, 1.92f); }
    inline float EyeGap(float Depth) { return FMath::Max(44.f, .058f * Depth + EyeScale(Depth) * 17.f); }
}

/** Single moving mesh for all solid chips, glass, ribbons and warnings in the nave. */
UCLASS(Transient, NotBlueprintable)
class VIGIL_API UVigilEffectSurface final : public UMeshComponent
{
    GENERATED_BODY()
public:
    explicit UVigilEffectSurface(const FObjectInitializer& Init);
    virtual FPrimitiveSceneProxy* CreateSceneProxy() override;
    virtual FBoxSphereBounds CalcBounds(const FTransform& LocalToWorld) const override;
    virtual int32 GetNumMaterials() const override { return 3; }

    TSharedPtr<FVigilEffectMailbox, ESPMode::ThreadSafe> Mailbox;
};

/** Client presentation only. The simulation remains authoritative about all hit shapes. */
class VIGIL_API FVigilEffects final
{
public:
    FVigilEffects();
    ~FVigilEffects();
    FVigilEffects(const FVigilEffects&) = delete;
    FVigilEffects& operator=(const FVigilEffects&) = delete;

    void Init(AActor* Owner);
    void Update(const FVigilFrame& Frame, float DeltaSeconds, const FVigilActors& Actors, float RenderedSurfaceCm = -1.f);
    void Shutdown();
    static bool Check(FString& Error);

private:
    struct FImpl;
    TUniquePtr<FImpl> Impl;
};
