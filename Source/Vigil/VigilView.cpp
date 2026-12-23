#include "VigilController.h"
#include "VigilClient.h"
#include "VigilDawn.h"
#include "VigilEffects.KeeperStudy.h"
#include "VigilCombat.h"
#include "VigilEnemies.h"
#include "VigilHUD.h"
#include "VigilMode.h"
#include "VigilArena.h"
#include "VigilRenderTime.h"
#include "Camera/CameraTypes.h"
#include "Engine/World.h"
#include "Engine/GameViewportClient.h"
#include "UnrealClient.h"

namespace
{
    struct FAngle
    {
        const TCHAR* Label;
        const TCHAR* State;
        float X,Y,Z,Tx,Ty,Tz,Vertical;
    };
    // These cameras reproduce tools/render-check.mjs in the original build.
    static const FAngle Angles[]={
        {TEXT("hall"),TEXT("gilded"),0,3.35f,19,0,1,4,60},
        {TEXT("apse"),TEXT("gilded"),-4,1.65f,15,1,7.2f,-16,65},
        {TEXT("stone"),TEXT("gilded"),11.4f,1.7f,4.7f,14.55f,2.65f,2.1f,65},
        {TEXT("dome"),TEXT("gilded"),0,3,5,0,44,-6,85},
        {TEXT("water"),TEXT("drowned"),-2,1.55f,18,0,2,1,67},
        {TEXT("fire"),TEXT("burning"),1,2.25f,18,0,1.6f,4,63}
    };
}

void AVigilController::Preview(float Dt)
{
    if (!Client || Profile.bLoadFailed || !Profile.Roster.IsValidIndex(Profile.Active)) return;
    auto& C=*Client;
    const auto* HUD=Cast<AVigilHUD>(GetHUD());
    const FName Page=HUD ? HUD->Page : FName(TEXT("title"));
    const bool Display=Page==TEXT("fighters") || Page==TEXT("mirror") || Page==TEXT("customise") || Page==TEXT("practice") || Page==TEXT("refit");
    const bool Creating=HUD && HUD->CreatingFighter();
    FName Hero=HUD ? HUD->PreviewHero():NAME_None;
    if (!Vigil::Hero(Hero)) Hero=Profile.Current().Hero;
    const bool Select=Page==TEXT("fighters") && !Profile.Settings.bReducedMotion &&
        (C.LastPage!=Page || C.CreatingFighter!=Creating || C.RosterIndex!=Profile.Active ||
         Visible.Bodies.IsEmpty() || Visible.Bodies[0].Kind!=Hero);
    const double Sample=double(C.Seconds)*60.;
    Visible.Phase=TEXT("hub"); Visible.Tick=FMath::FloorToInt32(Sample);
    Visible.PoseFraction=float(Sample-Visible.Tick);
    Visible.State=C.TestState; Visible.Lamps=4095; Visible.LocalId=1; Visible.HeroPreview=Display;
    Visible.Events.Reset();
    if (Visible.Bodies.IsEmpty() || Visible.Bodies[0].Kind!=Hero || C.LastPage!=Page ||
        C.CreatingFighter!=Creating || C.RosterIndex!=Profile.Active || C.StartAt!=Profile.Revision)
    {
        C.CreatingFighter=Creating; C.LastPage=Page; C.RosterIndex=Profile.Active; C.StartAt=Profile.Revision;
        Visible.Bodies.Reset();
        const auto* F=Creating ? nullptr : Hero==Profile.Current().Hero ? &Profile.Current() :
            Profile.Roster.FindByPredicate([Hero](const auto& Candidate){return Candidate.Hero==Hero;});
        auto& P=Visible.Bodies.AddDefaulted_GetRef();
        P.Id=1; P.Kind=Hero; P.Name=F ? F->Name : Hero.ToString();
        if (F) P.Build=Profile.ComputeStats(*F);
        else P.Build=FVigilProfile::StarterBuild(Hero);
        P.Gear=P.Build.Gear; P.Tier=P.Build.Tier;
        VigilCombat::InitHero(P);
        P.X=P.PrevX=Display ? 0.f : 1.26f;
        P.Z=P.PrevZ=Display ? 30.5f : 15.45f;
        P.Yaw=Display ? -.19f : -2.78f;
        if (Select)
        {
            const int32 Duration=(Hero==TEXT("varangian") || Hero==TEXT("kandelaptes")) ? 107 :
                (Hero==TEXT("toxotes") || Hero==TEXT("melodos")) ? 100 : 76;
            P.Act(Visible.Tick,TEXT("taunt"),0,0,Duration);
        }
        else P.Act(Visible.Tick,TEXT("locomotion"));
    }
    if (auto* P=Visible.Find(Visible.LocalId); P && P->Action==TEXT("taunt") &&
        (P->ActionTick+P->Duration()<=Visible.Tick || Profile.Settings.bReducedMotion || Page!=TEXT("fighters")))
        P->Act(Visible.Tick,TEXT("locomotion"));
    if (Display && HUD && !Visible.Bodies.IsEmpty())
    {
        // Start with each weapon inside the opening between the two panels.
        const float Pose=Hero==TEXT("spatharios") ? .075f : Hero==TEXT("melodos") ? .005f :
            Visible.Bodies[0].Build.WeaponSet==TEXT("mattock") ? -.10f :
            Hero==TEXT("martim") ? .35f : Hero==TEXT("varangian") ? -.29f :
            Hero==TEXT("kandelaptes") ? .15f : Hero==TEXT("alchemist") ? -.33f : -.12f;
        Visible.Bodies[0].Yaw=FMath::Lerp(Pose,Hero==TEXT("melodos") ? -.04f : 0.f,C.Camera.Face)+HUD->PreviewYaw();
    }
}

void AVigilController::UpdateCameraManager(float Dt)
{
    if (Client && Client->Loaded && IsLocalController()) Presentation(Dt);
    Super::UpdateCameraManager(Dt);
}

void AVigilController::Presentation(float Dt)
{
    auto& C=*Client;
    C.Seconds+=FMath::Clamp(Dt,0.f,.1f);
    const auto* HUD=Cast<AVigilHUD>(GetHUD());
    const FName Page=HUD ? HUD->Page:FName(TEXT("title"));
    if (!C.Active) Preview(Dt);
    if (C.bRemote && C.SnapshotCount)
    {
        const bool Paused=Visible.Paused;
        C.Guest.Sample(Dt,Visible);
        Visible.LocalId=FighterId; Visible.Paused=Paused;
        C.Guest.Present(Visible);
    }
    if (C.Active && !C.bRemote)
    {
        const auto* Mode=GetWorld()->GetAuthGameMode<AVigilMode>();
        Visible.PoseFraction=(Mode && Mode->Sim.Tick==Visible.Tick && Visible.Fighting() && !Visible.Paused)
            ? VigilRenderTime::Fraction(Mode->Accumulator) : 0.f;
    }
    static const bool Whole=FParse::Param(FCommandLine::Get(),TEXT("VigilWholePoses"));
    if (Whole || Visible.Paused) Visible.PoseFraction=0.f;
    const auto& S=Profile.Settings;
    Visible.Events.Reset();
    if (C.bRemote && !C.Pending.IsEmpty() && C.Pending.Last().Tick>Visible.Tick)
    {
        int32 Due=0;
        while (Due<C.Pending.Num() && C.Pending[Due].Tick<=Visible.Tick) ++Due;
        Visible.Events.Append(C.Pending.GetData(),Due);
        C.Pending.RemoveAt(0,Due,EAllowShrinking::No);
    }
    else Swap(Visible.Events,C.Pending);
    Visible.Volume=S.Master; Visible.Music=S.Music; Visible.Effects=S.Effects; Visible.Ambience=S.Ambience;
    Visible.Flash=S.Flash; Visible.Shake=S.EffectiveShake(); Visible.Rumble=S.Rumble;
    C.Camera.AutoRelock=S.bAutoRelock; Visible.Freeze=S.Freeze; Visible.Quality=C.Quality;
    if (FPlatformTime::Seconds()-C.LastNotice<5) Visible.Notice=C.Notice;
    else Visible.Notice.Empty();
    FVigilHaptics Pulse;
    for (const auto& E:Visible.Events)
    {
        // A sweep through a group produces one pulse on each motor.
        const auto Hit=C.Camera.Impact(E,Visible);
        Pulse.Strong=FMath::Max(Pulse.Strong,Hit.Strong);
        Pulse.Weak=FMath::Max(Pulse.Weak,Hit.Weak);
        Pulse.Duration=FMath::Max(Pulse.Duration,Hit.Duration);
        C.Contacts+=E.Type==TEXT("hit");
        C.Kills+=E.Type==TEXT("death");
    }
    if (Pulse.Duration>0 && C.bPadActive && !C.IsTest && !C.Menu && !C.bFreezeControls && !Visible.Paused)
    {
        PlayDynamicForceFeedback(Pulse.Strong,Pulse.Duration,true,false,true,false);
        PlayDynamicForceFeedback(Pulse.Weak,Pulse.Duration,false,true,false,true);
    }
    int32 W=0,H=0;
    GetViewportSize(W,H);
    const float Aspect=H>0 ? float(W)/H : 16.f/9;
    // Isolated lamp studies, before and after the same wick goes out at 3 s.
    // These view-only fixtures never reach a live fighter or the authority.
    const bool LampPair=C.IsTest && !C.Active && C.TestCamera==TEXT("lamps");
    const bool LampLock=C.IsTest && !C.Active && (C.TestCamera==TEXT("lamp_lock") || C.TestCamera==TEXT("lamp_near"));
    if (LampPair || LampLock)
    {
        Visible.Phase=TEXT("wave");
        Visible.State=C.TestState;
        Visible.Lamps=4095;
        if (C.Seconds>=3.f) Visible.Lamps&=~(1<<(LampPair ? 10 : 0));
        Visible.Fields.Reset();
        if (LampPair) Visible.Bodies.Reset();
        else if (auto* LampFighter=Visible.Find(Visible.LocalId))
        {
            LampFighter->X=LampFighter->PrevX=-7.5f;
            LampFighter->Z=LampFighter->PrevZ=C.TestCamera==TEXT("lamp_near") ? 11.f : 5.f;
            LampFighter->Yaw=0.f;
            if (Visible.Bodies.Num()==1)
            {
                auto& Figure=Visible.Bodies.AddDefaulted_GetRef();
                Figure.Id=2; Figure.Kind=TEXT("bellfounder");
                VigilEnemies::Init(Figure);
                Figure.X=Figure.PrevX=-7.5f; Figure.Z=Figure.PrevZ=13.5f;
                Figure.Yaw=PI;
            }
            C.Camera.Lock=2;
        }
    }
    // Exercise the ordinary lock and its visual framing against a replay.
    // The simulated fighter continues using its unmodified combat policy.
    static const bool LockReplay=FParse::Param(FCommandLine::Get(),TEXT("VigilLockReplay"));
    if (LockReplay && C.IsTest && C.Auto && C.Camera.Started && !C.Camera.Lock && Visible.Fighting() && !Visible.Paused)
        C.Camera.ToggleLock(Visible);
    C.Camera.Inspect=HUD && HUD->InspectFace();
    // Never pause the host, move a vote deadline or mutate the paid roster.
    C.Victory.Step(Visible,Dt,C.Active && !C.Closing && C.Scene.IsValid() &&
        !S.bReducedMotion && C.Drill.IsNone() && !C.Crowd && C.TestCamera.IsNone());
    const bool Finishing=C.Victory.Showing();
    if (Finishing)
    {
        auto& Fall=C.Victory.Shot;
        C.Camera.Update(Fall,Dt,Aspect,false,Page);
        Visible.Camera=Fall.Camera;
        Visible.View=Fall.View;
        Visible.LockId=0;
    }
    else C.Camera.Update(Visible,Dt,Aspect,S.bReducedMotion,Page);
    Visible.FaceStudy=Visible.Phase==TEXT("hub") &&
        (Page==TEXT("fighters") || Page==TEXT("mirror") || Page==TEXT("customise")) ? C.Camera.Face : 0.f;
    if (LampPair)
    {
        Visible.Camera=Vigil::World(0,-1,1.70f);
        Visible.View=(Vigil::World(0,-15,4.f)-Visible.Camera).Rotation();
        C.Camera.HorizontalFov=FMath::RadiansToDegrees(2.f*FMath::Atan(FMath::Tan(FMath::DegreesToRadians(28.f))*Aspect));
    }
    // Optional second angle on the same unmodified drill. Both ends of
    // the implement, the hands, floor contact and release are in frame.
    static const bool SideStudy=FParse::Param(FCommandLine::Get(),TEXT("VigilWeaponStudy"));
    if (SideStudy && C.IsTest && !C.Drill.IsNone() && Visible.Fighting())
    {
        if (const auto* Fighter=Visible.Local())
        {
            const float A=Fighter->Yaw, Fx=FMath::Sin(A),Fz=FMath::Cos(A);
            const float Hand=Fighter->Kind==TEXT("kandelaptes") ? -1.f:1.f;
            const float Horizontal=FMath::Max(Aspect,1.35f);
            const float Arm=3.65f*FMath::Max(1.f,1.55f/Aspect);
            Visible.Camera=Vigil::World(Fighter->X-1.42f*Fx-Arm*Hand*Fz,Fighter->Z-1.42f*Fz+Arm*Hand*Fx,1.73f);
            Visible.View=(Vigil::World(Fighter->X+.76f*Fx,Fighter->Z+.76f*Fz,.99f)-Visible.Camera).Rotation();
            C.Camera.HorizontalFov=FMath::RadiansToDegrees(2.f*FMath::Atan(FMath::Tan(FMath::DegreesToRadians(19.f))*Horizontal));
        }
    }
    if (C.IsTest && (!C.TestCamera.IsNone() || C.Demo==TEXT("hall")))
    {
        const int32 Index=FMath::Min(5,FMath::FloorToInt(C.Seconds/3.f));
        for (const auto& Angle:Angles)
        {
            if ((C.Demo==TEXT("hall")) ? (&Angle!=&Angles[Index]) : (C.TestCamera!=Angle.Label)) continue;
            Visible.State=Angle.State;
            Visible.Camera=Vigil::World(Angle.X,Angle.Z,Angle.Y);
            Visible.View=(Vigil::World(Angle.Tx,Angle.Tz,Angle.Ty)-Visible.Camera).Rotation();
            C.Camera.HorizontalFov=FMath::RadiansToDegrees(2.f*FMath::Atan(FMath::Tan(FMath::DegreesToRadians(Angle.Vertical*.5f))*Aspect));
            Visible.Bodies.Reset();
            Visible.Fields.Reset();
            if (Visible.State==TEXT("burning"))
            {
                auto& Lane=Visible.Fields.AddDefaulted_GetRef();
                Lane.Id=1; Lane.Kind=TEXT("burning_river"); Lane.Z=15; Lane.R=.7f;
                Lane.End=Lane.Until=Visible.Tick+600;
            }
            break;
        }
    }
    // Side studies isolate the last four stages of the stolen flame.
    // Practice countdown ends at tick 180. Give the camera half a second
    // to settle before the first pose. This copy never advances the AI.
    if (C.IsTest && C.Active && !C.TestCamera.IsNone() &&
        VigilKeeperStudy::Frame(Visible,C.TestCamera,FMath::Max(0,Visible.Tick-210)))
        VigilKeeperStudy::Camera(Visible,C.TestCamera,C.Camera.HorizontalFov);
    // Preview multiple loadouts and aspect ratios without simulating a
    // victory. View mode is isolated from the host and never issues a receipt.
    const bool StudyDawn=C.IsTest && !C.Active && C.TestCamera==TEXT("dawn");
    if (StudyDawn && Visible.Local())
    {
        Visible.Phase=TEXT("over"); Visible.Watch=12; Visible.Result=TEXT("dawn");
        Visible.Tick=120; Visible.Flood=Visible.State==TEXT("drowned") ? 1.f : 0.f;
        for (const TCHAR* ClassId:{TEXT("martim"),TEXT("varangian"),TEXT("alchemist"),TEXT("kandelaptes")})
        {
            if (Visible.Bodies.Num()>=C.PartySize) break;
            if (Visible.Local()->Kind==ClassId) continue;
            const int32 Id=Visible.Bodies.Num()+1;
            auto& Guest=Visible.Bodies.AddDefaulted_GetRef();
            Guest.Kind=ClassId; Guest.Id=Id; Guest.Build=FVigilProfile::StarterBuild(Guest.Kind);
            VigilCombat::InitHero(Guest);
        }
    }
    // Keep the clock private to this client. Network snapshots can continue to
    // arrive, including while a returning guest's last event is playing out.
    C.DawnSeconds=VigilDawn::Time(C.DawnSeconds,Dt,(C.Active || StudyDawn) &&
        !Finishing && !C.Closing && VigilDawn::Eligible(Visible),S.bReducedMotion);
    Visible.DawnSeconds=C.DawnSeconds;
    if (C.DawnSeconds>=0)
    {
        C.Camera.ProjectionShift=0;
        Visible.LockId=0;
        VigilDawn::Camera(Visible,Aspect,C.Camera.HorizontalFov);
    }
    if (C.Scene.IsValid())
    {
        const float Elapsed=Visible.Paused && !Visible.Online ? 0.f:Dt;
        TOptional<FVigilFrame> Tableau;
        const bool UseSample=C.Active && !C.bRemote && Visible.PoseFraction>0.f && Visible.Fighting() && C.TestCamera.IsNone();
        if (C.DawnSeconds>=0)
        {
            Tableau.Emplace(Visible);
            VigilDawn::PlaceCrew(Tableau.GetValue());
        }
        else if (UseSample)
        {
            // Reuse the scratch frame at high refresh rates. Never feed
            // forecast positions into the camera, aiming, events or audio.
            C.RenderSample=Visible;
            VigilRenderTime::Advance(C.RenderSample);
        }
        const FVigilFrame& Display=Finishing ? C.Victory.Shot :
            Tableau.IsSet() ? Tableau.GetValue() : (UseSample ? C.RenderSample : Visible);
        C.Nave.Update(Display,Elapsed,C.DawnSeconds);
        C.Actors.Update(Display,Elapsed);
        if (Visible.Phase==TEXT("hub") && C.Camera.Face>.001f && C.Camera.ProjectionShift==0.f)
        {
            FVector Eyes;
            if (C.Actors.Socket(Visible.LocalId,TEXT("portraitEyes"),Eyes))
                C.Camera.FramePortrait(Visible,Eyes,Aspect,Dt);
        }
        C.FX.Update(Display,Elapsed,C.Actors,C.Nave.RenderedSurfaceCm());
        // The final hit and the reward cue each play once, on their own cuts.
        if (Finishing || C.Victory.bCut)
            C.Audio.Update(C.Victory.ForSound(Visible),Dt);
        else if (C.bRemote)
        {
            // Local hands can anticipate a press. Only an answered action may sound.
            FVigilGuest::FAuthority Authority(C.Guest,Visible);
            C.Audio.Update(Visible,Dt);
        }
        else C.Audio.Update(Visible,Dt);
    }
    if (C.IsTest || !C.ShotTimes.IsEmpty()) Proof(Dt);
}

void AVigilController::CalcCamera(float DeltaTime,FMinimalViewInfo& Result)
{
    if (!Client || !Client->Loaded) { Super::CalcCamera(DeltaTime,Result); return; }
    Result.Location=Visible.Camera;
    Result.Rotation=Visible.View;
    Result.FOV=Client->Camera.HorizontalFov;
    Result.OffCenterProjectionOffset=FVector2D(Client->Camera.ProjectionShift,0.f);
    Result.bConstrainAspectRatio=false;
    Result.ProjectionMode=ECameraProjectionMode::Perspective;
    Result.AspectRatioAxisConstraint=AspectRatio_MaintainXFOV;
    Result.PostProcessBlendWeight=1.f;
    // Keep fast weapon edges legible, capped near 12 pixels at 1920 wide.
    Result.PostProcessSettings.bOverride_MotionBlurMax=true;
    Result.PostProcessSettings.MotionBlurMax=.62f;
    Result.PostProcessSettings.bOverride_MotionBlurAmount=true;
    Result.PostProcessSettings.MotionBlurAmount=(Client->Quality>=2 && Visible.Fighting() && !Visible.Paused)
        ? Profile.Settings.EffectiveMotionBlur()*.29f : 0.f;
}
