#pragma once

#include "CoreMinimal.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/HUD.h"
#include "VigilHUD.generated.h"

class UTexture2D;
class UFont;
class FVigilMenus;

/** The viewport is the only native entry point for text input, including non-US layouts. */
UCLASS(Transient)
class VIGIL_API UVigilViewportClient : public UGameViewportClient
{
    GENERATED_BODY()
public:
    virtual bool InputChar(FViewport* Viewport, int32 ControllerId, TCHAR Character) override;
    virtual void LostFocus(FViewport* InViewport) override;
};

/**
 * Screen space only. The authoritative night and persistent profiles live on
 * AVigilController. A HUD never advances the simulation while drawing it.
 */
UCLASS()
class VIGIL_API AVigilHUD : public AHUD
{
    GENERATED_BODY()
public:
    virtual void BeginPlay() override;
    virtual void DrawHUD() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    bool HandleKey(FKey Key, EInputEvent Event);
    bool HandleChar(TCHAR Character);
    void CancelMenuInput();
    bool InMenu() const;
    FName PreviewHero() const;
    float PreviewYaw() const;
    bool InspectFace() const;
    bool CreatingFighter() const;
    FName Page = TEXT("title");

private:
    friend class FVigilMenus;
    TSharedPtr<FVigilMenus> UI;

    // Canvas textures are transient. Keep them strong across garbage collections
    // and release them with this world on travel.
    UPROPERTY(Transient)
    TMap<FString,TObjectPtr<UTexture2D>> Pages;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UFont>> Fonts;
};

