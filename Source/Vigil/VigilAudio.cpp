#include "VigilAudio.h"

#include "VigilTypes.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Sound/SoundGenerator.h"
#include "Audio.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

#include "VigilAudio.Mixer.inl"
#include "VigilAudio.Director.inl"

DEFINE_LOG_CATEGORY_STATIC(LogVigilAudio, Log, All);

struct FVigilAudioLink
{
    TArray<uint8> Storage;
    VigilSound::FMixer Mixer;
    std::atomic_flag Rendering = ATOMIC_FLAG_INIT;
    // QA captures the game generator's samples only, before device resampling.
    // The game thread only reads the published prefix. The callback does no I/O.
    TArray<float> Audition;
    std::atomic<int32> Published{0};
    std::atomic<bool> Started{false};
};

namespace VigilSound
{
    class FGenerator final : public ISoundGenerator
    {
        TSharedPtr<FVigilAudioLink, ESPMode::ThreadSafe> Link;
    public:
        explicit FGenerator(const TSharedPtr<FVigilAudioLink, ESPMode::ThreadSafe>& InLink) : Link(InLink) {}
        virtual int32 GetNumChannels() const override { return 2; }
        virtual int32 GetDesiredNumSamplesToRenderPerCallback() const override { return 1024; }

        virtual int32 OnGenerateAudio(float* OutAudio, int32 NumSamples) override
        {
            // Device changes can briefly leave two generators alive. Only one
            // may advance the transport or drain the single-reader queue.
            if (!Link || Link->Rendering.test_and_set(std::memory_order_acquire))
            {
                FMemory::Memzero(OutAudio, NumSamples * sizeof(float));
                return NumSamples;
            }
            Link->Mixer.Render(OutAudio, NumSamples/2);
            if (NumSamples & 1) OutAudio[NumSamples-1] = 0.f;
            if (Link->Started.load(std::memory_order_relaxed))
            {
                const int32 At=Link->Published.load(std::memory_order_relaxed);
                const int32 Take=FMath::Min(NumSamples,Link->Audition.Num()-At);
                if (Take>0)
                {
                    FMemory::Memcpy(Link->Audition.GetData()+At,OutAudio,Take*sizeof(float));
                    Link->Published.store(At+Take,std::memory_order_release);
                }
            }
            Link->Rendering.clear(std::memory_order_release);
            return NumSamples;
        }
    };
}

UVigilSoundSource::UVigilSoundSource(const FObjectInitializer& Initializer) : Super(Initializer)
{
    bAutoActivate = false;
    bAllowSpatialization = false; // The generator pans each source in the listener's basis.
    bIsUISound = true;            // Keep menus responsive during a solo pause.
    bAlwaysPlay = true;
    bStopWhenOwnerDestroyed = true;
    NumChannels = 2;
}

bool UVigilSoundSource::Init(int32& SampleRate)
{
    // The device mixer handles the conversion from this sound's rate to
    // the output device. The dry path and score clock are always at 48 kHz.
    SampleRate = VigilSound::Rate;
    return true;
}

ISoundGeneratorPtr UVigilSoundSource::CreateSoundGenerator(const FSoundGeneratorInitParams&)
{
    return MakeShared<VigilSound::FGenerator, ESPMode::ThreadSafe>(Link);
}

struct FVigilAudioState
{
    TSharedPtr<FVigilAudioLink, ESPMode::ThreadSafe> Link;
    TWeakObjectPtr<UVigilSoundSource> Source;
    VigilSound::FDirector Director;
    FString Night;
    int32 FirstTick=60;
    bool AwaitResult=false;
};

void FVigilAudio::Init(AActor* Owner)
{
    Shutdown();
    if (!IsValid(Owner) || !Owner->GetWorld() || Owner->GetNetMode() == NM_DedicatedServer ||
        !Owner->GetWorld()->AllowAudioPlayback()) return;
    auto Link = MakeShared<FVigilAudioLink, ESPMode::ThreadSafe>();
    const FString Path = FPaths::ProjectContentDir() / TEXT("Audio/Vigil.pcm");
    if (!FFileHelper::LoadFileToArray(Link->Storage, *Path) ||
        !Link->Mixer.Prepare(Link->Storage.GetData(), Link->Storage.Num()))
    {
        UE_LOG(LogVigilAudio, Error, TEXT("Cannot open the Vigil PCM bank at %s. Check audio UFS staging."), *Path);
        return;
    }
    Link->Mixer.Seed = FPlatformTime::Cycles() | 1u;
    if (FParse::Param(FCommandLine::Get(),TEXT("VigilAudioProof")))
        Link->Audition.SetNumUninitialized(30*2*VigilSound::Rate);
    UVigilSoundSource* Source = NewObject<UVigilSoundSource>(Owner, NAME_None, RF_Transient);
    Source->Link = Link;
    Source->SetupAttachment(Owner->GetRootComponent());
    Source->RegisterComponent();
    State = MakeShared<FVigilAudioState>();
    if (!Link->Audition.IsEmpty())
    {
        FString StartAt;
        if (FParse::Value(FCommandLine::Get(),TEXT("VigilAudioFrom="),StartAt))
        {
            float Seconds=0;
            State->AwaitResult=StartAt==TEXT("over");
            if (!State->AwaitResult && LexTryParseString(Seconds,*StartAt) && FMath::IsFinite(Seconds))
                State->FirstTick=FMath::RoundToInt(FMath::Clamp(Seconds,0.f,7200.f)*Vigil::Rate);
        }
    }
    State->Link = Link;
    State->Source = Source;
    Source->Start();
    UE_LOG(LogVigilAudio, Log, TEXT("Vigil stereo mixer started with %d cues, %d takes, %d bytes"),
        Link->Mixer.Bank.NumCues, Link->Mixer.Bank.NumTakes, Link->Storage.Num());
}

void FVigilAudio::UI(FName Action)
{
    if (State) State->Director.UI(Action);
}

void FVigilAudio::Update(const FVigilFrame& Frame, float DeltaSeconds)
{
    if (!State || !State->Source.IsValid()) return;
    // Start on a simulation clock or the actual result transition. The
    // mixer keeps running normally during the entire lead-in.
    if (!State->Link->Audition.IsEmpty() && !State->Link->Started.load(std::memory_order_relaxed) &&
        (State->AwaitResult ? Frame.Phase==TEXT("over") : Frame.Tick>=State->FirstTick))
    {
        State->Link->Started.store(true,std::memory_order_relaxed);
        UE_LOG(LogVigilAudio,Display,TEXT("VIGIL_AUDIO_START tick=%d phase=%s"),Frame.Tick,*Frame.Phase.ToString());
    }
    auto& Mixer = State->Link->Mixer;
    const bool NewNight = State->Night != Frame.NightId;
    if (NewNight) State->Night = Frame.NightId;
    State->Director.Update(Mixer.Bank, Frame, DeltaSeconds, NewNight, Mixer.Queue);
}

bool FVigilAudio::WriteMix(const FString& File,FString& Stats) const
{
    if (!State || !State->Link) { Stats=TEXT("No audio device"); return false; }
    const auto& Link=*State->Link;
    const int32 Samples=Link.Published.load(std::memory_order_acquire)&~1;
    if (Samples<2*VigilSound::Rate) { Stats=TEXT("Less than a second of audio rendered"); return false; }
    TArray<int16> PCM;
    PCM.SetNumUninitialized(Samples);
    double Power[2]{};
    float Peak=0;
    int32 Clips=0;
    for (int32 Index=0;Index<Samples;++Index)
    {
        const float Raw=Link.Audition[Index];
        if (!FMath::IsFinite(Raw)) { Stats=TEXT("Non-finite sample"); return false; }
        Peak=FMath::Max(Peak,FMath::Abs(Raw));
        Clips+=FMath::Abs(Raw)>=1.f;
        Power[Index&1]+=Raw*Raw;
        PCM[Index]=int16(FMath::RoundToInt(FMath::Clamp(Raw,-1.f,1.f)*32767.f));
    }
    TArray<uint8> Wave;
    SerializeWaveFile(Wave,reinterpret_cast<const uint8*>(PCM.GetData()),Samples*int32(sizeof(int16)),2,VigilSound::Rate);
    Stats=FString::Printf(TEXT("%.2fs peak=%.5f clipped=%d rms=%.5f,%.5f"),
        .5*Samples/VigilSound::Rate,Peak,Clips,FMath::Sqrt(2*Power[0]/Samples),FMath::Sqrt(2*Power[1]/Samples));
    return FFileHelper::SaveArrayToFile(Wave,*File) && !Clips && Power[0]>.001 && Power[1]>.001;
}

void FVigilAudio::Shutdown()
{
    if (!State) return;
    if (UVigilSoundSource* Source = State->Source.Get())
    {
        Source->Stop();
        Source->DestroyComponent();
    }
    // A callback still owned by the audio device retains only the link,
    // never the actor, adapter, frame, world or simulation.
    State.Reset();
}
