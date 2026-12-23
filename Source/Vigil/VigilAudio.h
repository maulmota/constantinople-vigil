#pragma once

#include "CoreMinimal.h"
#include "Components/SynthComponent.h"
#include "VigilAudio.generated.h"

struct FVigilFrame;
struct FVigilAudioLink;
struct FVigilAudioState;

// One native mixer source for the stereo room. Only the generator sees PCM.
// The shared link outlives any pending audio callback when the owner goes away.
UCLASS(Transient)
class UVigilSoundSource final : public USynthComponent
{
    GENERATED_BODY()
public:
    explicit UVigilSoundSource(const FObjectInitializer& Initializer);
    TSharedPtr<FVigilAudioLink, ESPMode::ThreadSafe> Link;

protected:
    virtual bool Init(int32& SampleRate) override;
    virtual ISoundGeneratorPtr CreateSoundGenerator(const FSoundGeneratorInitParams& Params) override;
};

// Local presentation only. Call Update once after the simulation events and
// listener pose have been assembled, including on the hub and pause screens.
class FVigilAudio
{
public:
    void Init(AActor* Owner);
    void Update(const FVigilFrame& Frame, float DeltaSeconds);
    void UI(FName Action);
    bool WriteMix(const FString& File,FString& Stats) const;
    void Shutdown();

private:
    TSharedPtr<FVigilAudioState> State;
};
