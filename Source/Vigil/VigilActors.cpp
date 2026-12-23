#include "VigilActors.h"
#include "VigilTypes.h"
#include "VigilKeeper.h"
#include "GameFramework/Actor.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StreamableManager.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "HAL/PlatformTime.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "UObject/StrongObjectPtr.h"
#include "ReferenceSkeleton.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#if WITH_EDITOR
#include "Misc/App.h"
#endif
#include "VigilActors.Reader.inl"
#include "VigilActors.Motion.inl"
#include "VigilActors.Pose.inl"
#include "VigilActors.Equipment.inl"
#include "VigilActors.Dynamics.inl"
#include "VigilActors.Rest.inl"
#include "VigilActors.Look.inl"
#include "VigilActors.Keeper.inl"
#include "VigilActors.Body.inl"

#if WITH_EDITOR
#include "VigilActors.Check.inl"
#include "VigilActors.Import.inl"
#endif

UVigilActorsCommandlet::UVigilActorsCommandlet()
{
    IsClient = false;
    IsEditor = true;
    IsServer = false;
    LogToConsole = true;
}

int32 UVigilActorsCommandlet::Main(const FString& Params)
{
#if WITH_EDITOR
    return VigilActorArt::RunImport(Params);
#else
    return 1;
#endif
}

struct FVigilActors::FImpl
{
    TWeakObjectPtr<AActor> Owner;
    TMap<FName,TUniquePtr<VigilActorArt::FRig>> Rigs;
    TMap<int32,TUniquePtr<VigilActorArt::FPerformer>> Cast;
    TMap<FName,TSharedPtr<FStreamableHandle>> Pending;
    int32 PreparedWatch=0;
    FName PreparedPractice;
    bool PreparedBellfounder=false;
    bool PreparedSounding=false;
    bool PreparedHour=false;
    bool PreparedKeeper=false;
    const bool Full=FParse::Param(FCommandLine::Get(),TEXT("VigilActorsFull"));
    const bool Stats=FParse::Param(FCommandLine::Get(),TEXT("VigilActorStats"));
    TArray<double,TInlineAllocator<180>> CPU;
    int32 Levels[3]={};
    int64 Faces=0, SourceFaces=0;

    void Report(double Start)
    {
        CPU.Add((FPlatformTime::Seconds()-Start)*1000.);
        for (const auto& Entry:Cast)
        {
            const auto* Body=Entry.Value.Get();
            if (!Body || !Body->Component.IsValid()) continue;
            const int32 Lod=FMath::Clamp(Body->Component->GetPredictedLODLevel(),0,2);
            ++Levels[Lod];
            Faces+=Body->Rig->Faces[Lod];
            SourceFaces+=Body->Rig->Faces[0];
        }
        if (CPU.Num()<180) return;
        CPU.Sort();
        const double N=CPU.Num();
        UE_LOG(LogTemp,Display,TEXT("VIGIL_ACTOR_PERF mode=%s samples=%d actors=%.2f L0=%.2f L1=%.2f L2=%.2f triangles=%.0f full=%.0f cpuMedianMs=%.3f cpuP95Ms=%.3f"),
            Full?TEXT("full"):TEXT("adaptive"),CPU.Num(),(Levels[0]+Levels[1]+Levels[2])/N,
            Levels[0]/N,Levels[1]/N,Levels[2]/N,Faces/N,SourceFaces/N,CPU[89],CPU[170]);
        CPU.Reset();
        Levels[0]=Levels[1]=Levels[2]=0;
        Faces=SourceFaces=0;
    }

    VigilActorArt::FRig* Load(FName Id)
    {
        using namespace VigilActorArt;
        if (auto* Cached=Rigs.Find(Id)) return Cached->Get();
        TUniquePtr<FRig>& Entry=Rigs.Add(Id);
        const FString Path=FRig::AssetPath(Id);
        UVigilActorData* Data=LoadObject<UVigilActorData>(nullptr,*Path,nullptr,LOAD_NoWarn);
        Entry=MakeUnique<FRig>();
        if (!Entry->Read(Id,Data))
        {
            UE_LOG(LogTemp,Warning,TEXT("Vigil actor unavailable or invalid: %s"),*Path);
            Entry.Reset();
        }
        else
        {
            if (Stats)
            {
                if (const auto* Render=Data->Mesh->GetResourceForRendering())
                    for (int32 Level=0; Level<3 && Render->LODRenderData.IsValidIndex(Level); ++Level)
                        Entry->Faces[Level]=Render->LODRenderData[Level].GetTotalFaces();
            }
            UE_LOG(LogTemp,Display,TEXT("Vigil actor ready %s | %d bones | %d motions | %d sockets"),
                *Id.ToString(),Entry->Rest.Num(),Entry->Clips.Num(),Entry->Sockets.Num());
        }
        return Entry.Get();
    }

    // Stream the current watch's possible enemies during the countdown. Parse
    // at most one completed motion bank per frame. If joining a fight in progress
    // the first required body can still load immediately through Load().
    void Preload(const FVigilFrame& Frame)
    {
        if (!Frame.Fighting()) return;
        if (PreparedWatch!=Frame.Watch || PreparedPractice!=Frame.Practice ||
            PreparedBellfounder!=Frame.Bellfounder || PreparedSounding!=Frame.Sounding || PreparedHour!=Frame.Hour ||
            PreparedKeeper!=Frame.Keeper)
        {
            PreparedWatch=Frame.Watch;
            PreparedPractice=Frame.Practice;
            PreparedBellfounder=Frame.Bellfounder;
            PreparedSounding=Frame.Sounding;
            PreparedHour=Frame.Hour;
            PreparedKeeper=Frame.Keeper;
            const auto Request=[this](FName Kind)
            {
                if (Rigs.Contains(Kind) || Pending.Contains(Kind)) return;
                FStreamableAsyncLoadParams Params;
                Params.TargetsToStream.Emplace(VigilActorArt::FRig::AssetPath(Kind));
                auto Handle=UAssetManager::GetStreamableManager().RequestAsyncLoad(MoveTemp(Params),Kind.ToString());
                if (Handle.IsValid()) Pending.Add(Kind,MoveTemp(Handle));
            };
            if (!Frame.Practice.IsNone())
            {
                // The Echo uses the selected hero's rig. Solo practice never
                // needs the other enemies from the corresponding watch.
                if (Frame.Practice!=TEXT("echo")) Request(Frame.Practice);
            }
            else
            {
                Request(TEXT("drowned_oarsman"));
                Request(TEXT("cinder_archer"));
                Request(TEXT("gilt_hound"));
                Request(TEXT("bronze_sentinel"));
                if (Frame.Watch>=2) Request(TEXT("lamp_moth"));
                if (Frame.Watch>=4) Request(TEXT("marble_mourner"));
                if (Frame.Original && Frame.Watch%3==0) Request(TEXT("chain_warden"));
                else if (Frame.Watch==3) Request(Frame.Bellfounder?TEXT("bellfounder"):TEXT("chain_warden"));
                else if (Frame.Watch==6) Request(Frame.Sounding?TEXT("sounder"):TEXT("porphyry_empress"));
                else if (Frame.Watch==9) Request(Frame.Hour?TEXT("horologist"):TEXT("quadriga"));
                if (Frame.Watch==12 && Frame.Keeper) Request(TEXT("keeper"));
            }
        }
        for (auto It=Pending.CreateIterator(); It; ++It)
        {
            if (!It.Value()->HasLoadCompleted()) continue;
            Load(It.Key());
            It.RemoveCurrent();
            break;
        }
    }

    void Update(const FVigilFrame& Frame,float Delta)
    {
        TRACE_CPUPROFILER_EVENT_SCOPE(VigilActors_Update);
        if (!Owner.IsValid()) return;
        const double Start=Stats?FPlatformTime::Seconds():0.;
        Preload(Frame);
        const float Step=Frame.Paused && !Frame.Online ? 0.f : FMath::Clamp(Delta,0.f,.08f);
        for (const auto& B:Frame.Bodies)
        {
            const bool Echo=B.Kind==TEXT("echo");
            const FName Hero=Echo?(Vigil::Hero(B.EchoOf)?B.EchoOf:FName(TEXT("martim"))):B.Kind;
            const FName Id=VigilActorArt::SelectActor(Hero,B.Build.WeaponSet);
            const bool Double=B.Kind==TEXT("porphyry_empress") && B.Variant!=0;
            auto& Body=Cast.FindOrAdd(B.Id);
            if (Body && (Body->Rig->Bundle!=Id || Body->Double!=Double || Body->Echo!=Echo ||
                Body->SpawnTick!=B.SpawnTick || Frame.Tick<Body->LastTick || !Body->Component.IsValid()))
            {
                Body->Remove();
                Body.Reset();
            }
            if (!Body)
            {
                auto* Rig=Load(Id);
                if (!Rig) continue;
                Body=MakeUnique<VigilActorArt::FPerformer>();
                Body->Attach(Owner.Get(),Rig,B);
            }
            Body->Update(Frame,B,Step,Full);
        }
        for (auto It=Cast.CreateIterator(); It; ++It)
        {
            if (!It.Value() || !Frame.Find(It.Key()))
            {
                if (It.Value()) It.Value()->Remove();
                It.RemoveCurrent();
            }
        }
        if (Stats) Report(Start);
    }
};

FVigilActors::FVigilActors() = default;
FVigilActors::~FVigilActors() { Shutdown(); }

void FVigilActors::Init(AActor* Owner)
{
    Shutdown();
#if WITH_EDITOR
    // Cold editor launches can otherwise show the checkerboard default for the
    // first several seconds. All actor instances share just these three shaders.
    // Prepare them together before the first visible frame. Never flush unrelated
    // editor jobs, or stall gameplay when a new kind of enemy joins a watch.
    if (FApp::CanEverRender() && !IsRunningCommandlet() && IsInGameThread())
    {
        TArray<UMaterialInterface*,TInlineAllocator<3>> Masters;
        for (const TCHAR* Name : { TEXT("M_VigilActor"), TEXT("M_VigilCornea"), TEXT("M_VigilFragments") })
        {
            const FString Path=FString::Printf(TEXT("/Game/Actors/Surfaces/%s.%s"),Name,Name);
            if (auto* M=LoadObject<UMaterialInterface>(nullptr,*Path,nullptr,LOAD_NoWarn)) Masters.Add(M);
        }
        for (UMaterialInterface* M:Masters) M->EnsureIsComplete();
    }
#endif
    Impl=MakeUnique<FImpl>();
    Impl->Owner=Owner;
}

void FVigilActors::Update(const FVigilFrame& Frame,float DeltaSeconds)
{
    if (Impl) Impl->Update(Frame,DeltaSeconds);
}

bool FVigilActors::Socket(int32 Id,FName Name,FVector& Out) const
{
    if (!Impl) return false;
    const auto* Body=Impl->Cast.Find(Id);
    return Body && *Body && (*Body)->Socket(Name,Out);
}

bool FVigilActors::PreviewReady(int32 Id) const
{
    if (!Impl) return false;
    const auto* Body=Impl->Cast.Find(Id);
    return Body && *Body && (*Body)->PreviewReady();
}

void FVigilActors::Shutdown()
{
    if (!Impl) return;
    for (auto& Item:Impl->Cast) if (Item.Value) Item.Value->Remove();
    Impl.Reset();
}
