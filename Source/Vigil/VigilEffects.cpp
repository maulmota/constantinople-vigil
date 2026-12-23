#include "VigilEffects.h"

#include "VigilActors.h"
#include "VigilArena.h"
#include "VigilNave.h"
#include "VigilTypes.h"
#include "Components/PointLightComponent.h"
#include "DynamicMeshBuilder.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialRenderProxy.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/ScopeLock.h"
#include "PrimitiveSceneProxy.h"
#include "PrimitiveViewRelevance.h"
#include "SceneInterface.h"
#include "SceneView.h"

DEFINE_LOG_CATEGORY_STATIC(LogVigilEffects, Log, All);

namespace VigilFX
{
    // One immutable packet is shared by the player view and the floor reflection.
    // Keep index ranges valid on platforms where DynamicMeshBuilder uses 16 bits.
    struct FBatch
    {
        TArray<FDynamicMeshVertex> Vertices;
        TArray<uint32> Indices;
        int32 VertexLimit = 65532;
        int32 Dropped = 0;
        int32 ReflectFrom = 0;
        int32 ReflectTo = -1;

        void Reset()
        {
            Vertices.Reset();
            Indices.Reset();
            VertexLimit = 65532;
            Dropped = 0;
            ReflectFrom = 0;
            ReflectTo = -1;
        }
    };

    struct FPacket
    {
        FBatch Batches[3];
        void Reset() { for (FBatch& Batch : Batches) Batch.Reset(); }
    };

    using FPacketPtr = TSharedPtr<FPacket, ESPMode::ThreadSafe>;
}

// Protect only the pointer handoff. Building geometry and uploading to GPU
// both happen with the lock released. No actor or component data cross threads.
struct FVigilEffectMailbox
{
    FCriticalSection Mutex;
    VigilFX::FPacketPtr Front;

    VigilFX::FPacketPtr Read()
    {
        FScopeLock Guard(&Mutex);
        return Front;
    }
    void Publish(const VigilFX::FPacketPtr& Next)
    {
        FScopeLock Guard(&Mutex);
        Front = Next;
    }
};

namespace VigilFX
{
    class FSurfaceProxy final : public FPrimitiveSceneProxy
    {
        TSharedPtr<FVigilEffectMailbox, ESPMode::ThreadSafe> Mailbox;
        FMaterialRelevance Relevance;
        const FMaterialRenderProxy* Materials[3] = {};

    public:
        explicit FSurfaceProxy(UVigilEffectSurface* Source)
            : FPrimitiveSceneProxy(Source), Mailbox(Source->Mailbox)
            , Relevance(Source->GetMaterialRelevance(GetScene().GetShaderPlatform()))
        {
            for (int32 Index = 0; Index != 3; ++Index)
            {
                if (UMaterialInterface* Material = Source->GetMaterial(Index))
                    Materials[Index] = Material->GetRenderProxy();
            }
        }

        SIZE_T GetTypeHash() const override
        {
            static size_t Unique;
            return reinterpret_cast<size_t>(&Unique);
        }

        uint32 GetMemoryFootprint() const override
        {
            return static_cast<uint32>(sizeof(*this) + FPrimitiveSceneProxy::GetAllocatedSize());
        }

        FPrimitiveViewRelevance GetViewRelevance(const FSceneView* View) const override
        {
            FPrimitiveViewRelevance Result;
            Result.bDrawRelevance = IsShown(View);
            Result.bShadowRelevance = false;
            Result.bDynamicRelevance = true;
            Result.bRenderInMainPass = ShouldRenderInMainPass();
            Relevance.SetPrimitiveViewRelevance(Result);
            return Result;
        }

        void GetDynamicMeshElements(const TArray<const FSceneView*>& Views, const FSceneViewFamily&,
            uint32 VisibilityMap, FMeshElementCollector& Collector) const override
        {
            const FPacketPtr Snapshot = Mailbox->Read();
            if (!Snapshot) return;
            FDynamicMeshBuilderSettings Settings;
            Settings.bDisableBackfaceCulling = true;
            Settings.CastShadow = false;
            Settings.bReceivesDecals = false;
            Settings.bUseSelectionOutline = false;
            for (int32 Index = 0; Index < 3; ++Index)
            {
                const FBatch& Draw = Snapshot->Batches[Index];
                if (Draw.Indices.IsEmpty() || !Materials[Index]) continue;
                for (int32 Eye = 0; Eye < Views.Num(); ++Eye)
                {
                    if (!(VisibilityMap & (1u << Eye))) continue;
                    FDynamicMeshDrawOffset Range;
                    const bool Reflected = Views[Eye]->bIsPlanarReflection && Draw.ReflectTo >= 0;
                    if (Reflected)
                    {
                        if (Draw.ReflectTo <= Draw.ReflectFrom) continue;
                        Range.FirstIndex = Draw.ReflectFrom;
                        Range.NumPrimitives = (Draw.ReflectTo - Draw.ReflectFrom) / 3;
                        Range.MaxVertexIndex = Draw.Vertices.Num() - 1;
                    }
                    FDynamicMeshBuilder Mesh(GetScene().GetFeatureLevel(), 2);
                    Mesh.AddVertices(Draw.Vertices);
                    Mesh.AddTriangles(Draw.Indices);
                    Mesh.GetMesh(FMatrix::Identity, Materials[Index], SDPG_World, Settings, Reflected ? &Range : nullptr, Eye, Collector);
                }
            }
        }
    };
}

UVigilEffectSurface::UVigilEffectSurface(const FObjectInitializer& Init) : Super(Init)
{
    SetMobility(EComponentMobility::Movable);
    SetCanEverAffectNavigation(false);
    SetCastShadow(false);
    SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SetGenerateOverlapEvents(false);
    SetAbsolute(true, true, true);
}

FPrimitiveSceneProxy* UVigilEffectSurface::CreateSceneProxy()
{
    return Mailbox ? new VigilFX::FSurfaceProxy(this) : nullptr;
}

FBoxSphereBounds UVigilEffectSurface::CalcBounds(const FTransform&) const
{
    // Packet vertices are world-space centimetres. Include the lamp rings,
    // the highest arcing projectiles, and columns falling from the gallery.
    return FBoxSphereBounds(FBox(FVector(-3400, -2600, -400), FVector(3400, 2600, 2600)));
}

#include "VigilEffects.Canvas.inl"
#include "VigilEffects.Hour.h"
#include "VigilKeeper.h"
#include "VigilEffects.KeeperStudy.h"
#include "VigilEffects.Dial.inl"
#include "VigilEffects.State.inl"
#include "VigilEffects.Clarity.inl"
#include "VigilEffects.Keeper.inl"
#include "VigilEffects.Boons.inl"
#include "VigilEffects.Threats.inl"
#include "VigilEffects.Glass.inl"
#include "VigilEffects.Stone.inl"
#include "VigilEffects.Queen.inl"
#include "VigilEffects.Foundry.inl"
#include "VigilEffects.Sounder.inl"
#include "VigilEffects.Hour.inl"
#include "VigilEffects.Armaments.inl"
#include "VigilEffects.Fields.inl"
#include "VigilEffects.Particles.inl"
#include "VigilEffects.Events.inl"
#include "VigilEffects.Signs.inl"
#include "VigilEffects.Motion.inl"
#include "VigilEffects.Heroes.inl"
#include "VigilEffects.Matter.inl"
#include "VigilEffects.Bodies.inl"
#include "VigilEffects.Afterglow.inl"
#include "VigilEffects.Checks.inl"

void VigilFX::FShow::Draw()
{
    if (Frame.DawnSeconds >= 0.f)
    {
        // A presentation-only copy of the living crew. The last attack,
        // active lights, pickups and duplicate-kit markers do not belong to
        // the first-light shot, even on a skip straight to the summary.
        State.Clear();
        for (const auto& B : Frame.Bodies)
            if (B.IsHero() && B.Live()) Contacts(B);
        auto& Shade = Packet.Batches[Veil];
        Shade.ReflectFrom = Shade.ReflectTo = Shade.Indices.Num();
        SubmitLights();
        return;
    }
    if (Frame.VictorySeconds >= 0.f)
    {
        Victory();
        return;
    }
    if (State.VictoryTime >= 0.f) State.Clear();
    // The intermission camera hides the fighters but keeps their poses warm.
    // Publish an empty packet and extinguish lamps before showing that view.
    if (Frame.Phase == TEXT("choice"))
    {
        State.Clear();
        SubmitLights();
        return;
    }
#if UE_BUILD_SHIPPING
    PrepareMelee(true);
#else
    static const bool LegacyMelee = FParse::Param(FCommandLine::Get(), TEXT("VigilLegacyMelee"));
    static const bool NoCoolRim = FParse::Param(FCommandLine::Get(), TEXT("VigilNoCoolRim"));
    if (!LegacyMelee) PrepareMelee(!NoCoolRim);
#endif
    // End each translucent pass with the threats, so the mosaic and smoke
    // layers cannot paint over them. Reserve space before decorative work.
    const int32 Count = FMath::Min(Warnings.Num(), 18);
    Packet.Batches[Veil].VertexLimit -= Count * 1920;
    Packet.Batches[Glow].VertexLimit -= Count * 1056;
    if (Noon.Count || State.LastNoon.Count)
    {
        Packet.Batches[Veil].VertexLimit -= 5750 * FMath::Max(Noon.Count, State.LastNoon.Count);
        Packet.Batches[Glow].VertexLimit -= 1344 * FMath::Max(Noon.Count, State.LastNoon.Count);
    }
    // The reflected view draws physical objects, never a second image of
    // contact marks or warning graphics through the underside of the floor.
    for (const auto& B : Frame.Bodies) Contacts(B);
    PartyMarker();
    Packet.Batches[Veil].ReflectFrom = Packet.Batches[Veil].Indices.Num();
    Packet.Batches[Glow].ReflectFrom = Packet.Batches[Glow].Indices.Num();
    for (const auto& E : Frame.Events) Event(E);
    for (const auto& Zone : Frame.Fields) Field(Zone);
    for (const FThreat& Threat : Warnings) if (Threat.Rolling) Wake(Threat, false);
    EndFields();
    for (const auto& B : Frame.Bodies) Body(B);
    for (const auto& Shot : Frame.Shots) Travel(Shot);
    Trails();
    UpdateSigns();
    UpdateFragments();
    if (Keeper) KeeperLights();
    Packet.Batches[Veil].VertexLimit = 65532;
    Packet.Batches[Glow].VertexLimit = 65532;
    Packet.Batches[Veil].ReflectTo = Packet.Batches[Veil].Indices.Num();
    Packet.Batches[Glow].ReflectTo = Packet.Batches[Glow].Indices.Num();
    if (Noon.Count || State.LastNoon.Count) NoonFloor();
    for (const FThreat& Threat : Warnings)
    {
        if (Threat.Rolling) Wake(Threat, true);
        else Warning(Threat);
    }
    SubmitLights();

    if (!State.Report) return;
    for (int32 I = 0; I < 3; ++I)
    {
        const auto& Batch = Packet.Batches[I];
        State.Peak[I] = FMath::Max(State.Peak[I], Batch.Vertices.Num());
        State.Dropped += Batch.Dropped;
        for (const auto& Vtx : Batch.Vertices)
            if (Vtx.Position.ContainsNaN() || Vtx.TextureCoordinate[0].ContainsNaN() || Vtx.TextureCoordinate[1].ContainsNaN())
            {
                UE_LOG(LogVigilEffects, Error, TEXT("Non-finite effect vertex at tick %d in layer %d"), Frame.Tick, I);
                break;
            }
        for (uint32 Index : Batch.Indices)
            if (Index >= uint32(Batch.Vertices.Num()))
            {
                UE_LOG(LogVigilEffects, Error, TEXT("Invalid effect index at tick %d in layer %d"), Frame.Tick, I);
                break;
            }
    }
    State.PeakParticles = FMath::Max(State.PeakParticles, State.Fragments.Num());
    State.ProfileTime += Dt;
    if (State.ProfileTime >= 5)
    {
        UE_LOG(LogVigilEffects, Display,
               TEXT("FX peak solid=%d veil=%d glow=%d particles=%d dropped=%d"),
               State.Peak[0], State.Peak[1], State.Peak[2], State.PeakParticles, State.Dropped);
        for (int32& N : State.Peak) N = 0;
        State.PeakParticles = State.Dropped = 0;
        State.ProfileTime = 0;
    }
}

struct FVigilEffects::FImpl : VigilFX::FState {};

void FVigilEffects::Update(const FVigilFrame& Frame, float DeltaSeconds, const FVigilActors& Actors, float RenderedSurfaceCm)
{
    if (!Impl || !Impl->Surface.IsValid()) return;
    const bool MenuChanged = (Frame.Phase == TEXT("hub")) != (Impl->LastPhase == TEXT("hub"));
    const auto* Player = Frame.Local();
    const int32 Spawn = Player ? Player->SpawnTick : -1;
    const bool Dawn = Frame.DawnSeconds >= 0.f;
    const bool LeftVictory = Frame.VictorySeconds < 0.f && Impl->VictoryTime >= 0.f;
    if (MenuChanged || LeftVictory || Dawn != Impl->WasDawn || Impl->Night != Frame.NightId ||
        Frame.Tick + 6 < Impl->LastTick || Spawn != Impl->LastSpawn)
    {
        Impl->Clear();
        Impl->Night = Frame.NightId;
    }
    else if (!Dawn && Frame.VictorySeconds < 0.f && Impl->VictoryTime < 0.f &&
             Frame.Paused && !Frame.Online && Frame.Tick == Impl->LastTick && Frame.Events.IsEmpty() &&
             Frame.Phase == Impl->LastPhase)
        return;
    Impl->LastTick = Frame.Tick;
    Impl->LastSpawn = Spawn;
    Impl->LastPhase = Frame.Phase;
    Impl->WasDawn = Dawn;
    const float Step = Frame.VictorySeconds >= 0.f ?
        FMath::Max(0.f, Frame.VictorySeconds - FMath::Max(0.f, Impl->VictoryTime)) :
        FMath::Clamp(DeltaSeconds, 0.f, .075f);
    Impl->Clock += Step;
    const auto Packet = Impl->BeginPacket();
    VigilFX::FShow Show(*Packet, *Impl, Frame, &Actors, Step, RenderedSurfaceCm);
    Show.Draw();
    Impl->Surface->Mailbox->Publish(Packet);
}

FVigilEffects::FVigilEffects() = default;
FVigilEffects::~FVigilEffects() = default;

void FVigilEffects::Init(AActor* Owner)
{
    Shutdown();
    if (!IsValid(Owner) || Owner->GetNetMode() == NM_DedicatedServer || !FApp::CanEverRender()) return;
    Impl = MakeUnique<FImpl>();
    auto* Surface = NewObject<UVigilEffectSurface>(Owner, NAME_None, RF_Transient);
    // The nave's additive lava and smoke share world-space depth with the
    // hazard inlay. Draw our ink last even if the camera changes banks.
    Surface->SetTranslucentSortPriority(1);
    Surface->Mailbox = MakeShared<FVigilEffectMailbox, ESPMode::ThreadSafe>();
    static const TCHAR* const Paths[] =
    {
        TEXT("/Game/Effects/M_VigilChip.M_VigilChip"),
        TEXT("/Game/Effects/M_VigilVeil.M_VigilVeil"),
        TEXT("/Game/Effects/M_VigilGlow.M_VigilGlow")
    };
    int32 Ready = 0;
    for (int32 Index = 0; Index < 3; ++Index)
    {
        if (UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, Paths[Index]))
        {
            Surface->SetMaterial(Index, Material);
            ++Ready;
        }
        else UE_LOG(LogVigilEffects, Error, TEXT("Missing %s. Run Tools/Effects/import_effects.py before cooking."), Paths[Index]);
    }
    Surface->RegisterComponent();
    Impl->Surface = Surface;
    for (auto& Handle : Impl->Lights)
    {
        auto* Light = NewObject<UPointLightComponent>(Owner, NAME_None, RF_Transient);
        Light->SetMobility(EComponentMobility::Movable);
        Light->SetAbsolute(true, true, true);
        Light->SetCastShadows(false);
        Light->SetUseInverseSquaredFalloff(false);
        Light->SetLightFalloffExponent(3.f);
        Light->SetAttenuationRadius(250.f);
        Light->SetSourceRadius(14.f);
        Light->SetIntensity(0.f);
        Light->SetVolumetricScatteringIntensity(0.f);
        Light->RegisterComponent();
        Handle = Light;
    }
    UE_LOG(LogVigilEffects, Display, TEXT("Vigil combat effects ready: %d/3 native materials"), Ready);
}

void FVigilEffects::Shutdown()
{
    if (!Impl) return;
    if (UVigilEffectSurface* Surface = Impl->Surface.Get()) Surface->DestroyComponent();
    for (auto& Handle : Impl->Lights)
        if (UPointLightComponent* Light = Handle.Get()) Light->DestroyComponent();
    Impl.Reset();
}
