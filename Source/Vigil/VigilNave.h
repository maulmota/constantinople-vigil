#pragma once

#include "CoreMinimal.h"

class AActor;
struct FVigilFrame;
struct FVigilNaveScene;

/** Local rendering of the authoritative nave. No physics or gameplay decisions. */
class FVigilNave
{
public:
    FVigilNave();
    ~FVigilNave();
    FVigilNave(const FVigilNave&) = delete;
    FVigilNave& operator=(const FVigilNave&) = delete;

    void Init(AActor* Owner);
    /** Negative outside the optional finale. Five holds the settled, skippable image. */
    void Update(const FVigilFrame& Frame, float DeltaSeconds, float DawnSeconds=-1.f);
    void Shutdown();
    /** Live plane shared by effects, including the 1.2 s transition between tides. */
    float RenderedSurfaceCm() const;
    /** Authoritative target, also usable when there is no renderer. */
    static float SurfaceCm(const FVigilFrame& Frame);
    /** Verify the staged room and water simulation without an RHI. */
    static bool Check(FString& Error);

private:
    TUniquePtr<FVigilNaveScene> Scene;
};
