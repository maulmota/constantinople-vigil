#include "VigilCamera.h"
#include "VigilArena.h"

namespace
{
    float Smooth(float Rate,float Dt) { return 1.f-FMath::Exp(-Rate*Dt); }
    float Horizontal(float Vertical,float Aspect)
    {
        return FMath::RadiansToDegrees(2.f*FMath::Atan(FMath::Tan(FMath::DegreesToRadians(Vertical*.5f))*Aspect));
    }
    float D2(float X,float Z) { return FMath::Square(X)+FMath::Square(Z); }
    bool IsNear(const FVigilBody& Self,const FVigilBody& B,float R)
    {
        return D2(Self.X-B.X,Self.Z-B.Z)<FMath::Square(R);
    }
    bool UnderWater(const FVigilFrame& F,const FVigilBody& B)
    {
        // The first 48 ticks of a long entry are reflection-only.
        return F.State==TEXT("drowned") && B.Action==TEXT("spawn") && B.Duration()>=120 &&
            F.Tick-B.ActionTick<48 && !(B.Kind==TEXT("porphyry_empress") && B.Variant!=0);
    }
    bool CanAcquire(const FVigilFrame& F,const FVigilBody& P,const FVigilBody& B)
    {
        return !B.IsHero() && B.Live() && !UnderWater(F,B) && IsNear(P,B,22.f) &&
            !VigilArena::Blocked(F,P.X,P.Z,B.X,B.Z);
    }
}

float FVigilCamera::MovementYaw(const FVigilFrame& Frame,int32 FighterId) const
{
    // Keep the controls anchored to the duel with a lock. Off lock, walking
    // straight ahead should follow the picture, even during a shoulder change.
    const auto* Target=Lock ? Frame.Find(Lock) : nullptr;
    if (Target && Target->Live() && !Target->IsHero()) return Bearing(Frame,FighterId);
    return FMath::UnwindRadians(Yaw+Orbit);
}

float FVigilCamera::Bearing(const FVigilFrame& Frame,int32 ShooterId) const
{
    // Move relative to the shoulder camera, then aim from the fighter.
    const auto* Me=Frame.Find(ShooterId);
    if (!Me || !Me->Live()) return Yaw;
    if (const auto* Target=Lock ? Frame.Find(Lock) : nullptr; Target && Target->Live() && !Target->IsHero())
        return FMath::Atan2(Target->X-Me->X,Target->Z-Me->Z);
    if (!Started || Followed!=ShooterId || (Me->Kind!=TEXT("toxotes") &&
        Me->Kind!=TEXT("kandelaptes") && Me->Kind!=TEXT("alchemist"))) return Yaw;
    // Vigil's original 14 m convergence distance shortens to the first
    // silhouette touching the centre line. Camera pitch only changes framing.
    // If a ranged fighter just released a lock, keep the shot on the
    // displayed reticle while the boom settles behind the shoulder.
    const float Fx=FMath::Sin(Yaw+Orbit),Fz=FMath::Cos(Yaw+Orbit);
    float Far=14.f;
    for (const auto& B:Frame.Bodies)
    {
        if (B.IsHero() || !B.Live()) continue;
        const float Dx=B.X-EyeX,Dz=B.Z-EyeZ,Ahead=Dx*Fx+Dz*Fz;
        if (Ahead>2.f && Ahead<Far && FMath::Abs(Dx*Fz-Dz*Fx)<B.Radius+.35f) Far=Ahead;
    }
    return FMath::Atan2(EyeX+Fx*Far-Me->X,EyeZ+Fz*Far-Me->Z);
}

void FVigilCamera::FramePortrait(FVigilFrame& F,const FVector& Eyes,float Aspect,float Dt)
{
    // The standing pose and shoulder roll vary by kit. Align on the actual
    // pupils once the mesh has posed, allowing the idle to breathe inside
    // that frame instead of transferring every head bob to the background.
    const FVigilBody* Actor=F.Local();
    if (!Actor || Face<=.001f || F.Phase!=TEXT("hub") || Eyes.ContainsNaN()) return;
    if (PortraitHero!=Actor->Kind || FMath::Abs(PortraitAnchor.Z-Eyes.Z)>3.5)
    {
        PortraitHero=Actor->Kind;
        PortraitAnchor=Eyes;
    }
    else if (FVector::DistSquared2D(PortraitAnchor,Eyes)>1.5*1.5)
    {
        const double Alpha=Smooth(6.f,FMath::Clamp(Dt,0.f,.1f));
        PortraitAnchor.X+=Alpha*(Eyes.X-PortraitAnchor.X);
        PortraitAnchor.Y+=Alpha*(Eyes.Y-PortraitAnchor.Y);
    }
    const FVector At=F.View.UnrotateVector(PortraitAnchor-F.Camera);
    if (At.X<40 || At.X>480) return;
    const double HalfWidth=At.X*FMath::Tan(FMath::DegreesToRadians(HorizontalFov*.5f));
    const double HalfHeight=HalfWidth/FMath::Clamp(Aspect,1.f,4.f);
    const FVector Shift(0,At.Y-.33*HalfWidth,At.Z-.14*HalfHeight);
    F.Camera+=F.View.RotateVector(Shift)*FMath::SmoothStep(0.f,1.f,Face);
}

void FVigilCamera::ToggleLock(const FVigilFrame& F)
{
    if (Lock) { Lock=0; return; }
    const FVigilBody* P=F.Local();
    if (!P) return;
    float Best=BIG_NUMBER;
    for (const auto& B:F.Bodies)
    {
        if (!CanAcquire(F,*P,B)) continue;
        const float Dx=B.X-P->X,Dz=B.Z-P->Z;
        const float Off=FMath::Abs(FMath::UnwindRadians(FMath::Atan2(Dx,Dz)-Yaw));
        const float Score=Off*9+FMath::Sqrt(D2(Dx,Dz))*.5f-(B.IsBoss()?3.f:0.f);
        if (Off<=1.2f && Score<Best) { Best=Score; Lock=B.Id; }
    }
}

void FVigilCamera::StepLock(const FVigilFrame& F,int32 Direction)
{
    // Zero is used only for a confirmed kill. For manual steps choose the
    // neighbouring silhouette on that side of the screen, with no wrap.
    const auto* P=F.Local();
    const auto* Old=Lock ? F.Find(Lock) : nullptr;
    if (!P || !P->Live() || (Direction && (!Old || !Old->Live()))) return;
    const double Half=FMath::Tan(FMath::DegreesToRadians(.5f*HorizontalFov));
    auto Project=[&](const FVigilBody& B)
    {
        return F.View.UnrotateVector(B.World(FMath::Clamp(.5f*B.Height,.38f,1.8f))-F.Camera);
    };
    const FVector Origin=Old ? Project(*Old) : FVector::ZeroVector;
    const double Start=Origin.X>1. ? Origin.Y/Origin.X : 0.;
    int32 Candidate=0;
    double Score=BIG_NUMBER;
    for (const auto& B:F.Bodies)
    {
        if (B.Id==Lock || !CanAcquire(F,*P,B)) continue;
        const FVector Eye=Project(B);
        if (Eye.X<=1. || FMath::Abs(Eye.Y)>Half*Eye.X || FMath::Abs(Eye.Z)*ScreenAspect>Half*Eye.X) continue;
        const double SideGap=Eye.Y/Eye.X-Start;
        if (Direction && SideGap*Direction<=.002) continue;
        const double Rank=FMath::Abs(SideGap)+.015*FMath::Abs(Eye.Z/Eye.X)+.000001*Eye.X;
        if (Rank<Score) { Candidate=B.Id; Score=Rank; }
    }
    if (Candidate) Lock=Candidate;
}

FVigilHaptics FVigilCamera::Impact(const FVigilEvent& E,const FVigilFrame& F)
{
    if (F.LocalId<=0) return {};
    const float Gain=FMath::Clamp(F.Rumble,0.f,1.f);
    auto ApplyImpulse=[&](float OffsetX,float OffsetZ,float Strength,float Zoom)
    {
        const float Force=F.Shake*Strength;
        Impulse+=FVector3f(OffsetX,-.28f,OffsetZ)*Force*22;
        Impulse=Impulse.GetClampedToMaxSize(15.f);
        Spin+=(FMath::Sin(Yaw)*OffsetZ-FMath::Cos(Yaw)*OffsetX)*Force*.5f;
        Punch=FMath::Min(9.f,Punch+F.Shake*Zoom);
    };
    const auto Pulse=[Gain](float Strong,float Weak,float Duration) -> FVigilHaptics
    {
        if (Gain<=0) return {};
        return {Gain*Strong,Gain*Weak,Duration};
    };
    if (E.Type==TEXT("perfectDodge") && E.By==F.LocalId)
    {
        ApplyImpulse(0,0,0,3.f);
        return Pulse(.10f,.43f,.085f);
    }
    if (E.Type==TEXT("loose") && E.By==F.LocalId)
    {
        // A single pull may release a fan of five shards or jets.
        if (E.Tick==LastRecoil) return {};
        LastRecoil=E.Tick;
        const float Power=FMath::Clamp(E.Power,0.f,1.f);
        const float Strength=E.Kind==TEXT("great_fire") ? .13f : .03f+.09f*Power;
        ApplyImpulse(-E.Dx,-E.Dz,Strength,Power>.95f ? 2.f:0.f);
        return Pulse(Strength,Strength*2.f,.055f);
    }
    if (E.Type==TEXT("impact") && (E.Move==TEXT("slam") || E.Move==TEXT("keeper_tamp") ||
        E.Move==TEXT("shipbreaker") || E.Move==TEXT("vein") || E.Move==TEXT("foundry_crush")))
    {
        const FVigilBody* Hero=F.Local();
        if (!Hero || !Hero->Live() || LastSlam==E.Tick) return {};
        const float OffsetX=Hero->X-E.X,OffsetZ=Hero->Z-E.Z;
        const float D=FMath::Max(.01f,FMath::Sqrt(D2(OffsetX,OffsetZ)));
        if (D>16.f) return {};
        LastSlam=E.Tick;
        const float Strength=.42f/(1.f+.12f*D);
        ApplyImpulse(OffsetX/D,OffsetZ/D,Strength,0);
        return Pulse(Strength,.45f*Strength,.12f);
    }
    if (E.Type!=TEXT("hit") || (E.By!=F.LocalId && E.Target!=F.LocalId)) return {};
    const bool Execution=E.Weight==TEXT("execution"), Heavy=E.Weight==TEXT("heavy"), Perfect=E.Weight==TEXT("perfect");
    const float Amount=Execution ? .55f : Heavy ? .3f : Perfect ? .25f : E.Weight==TEXT("guarded") ? .1f : .12f;
    const FVigilBody* P=F.Local();
    const float DistanceScale=(P && E.By==P->Id && D2(P->X-E.X,P->Z-E.Z)>16.f) ? .18f:1.f;
    const float Zoom=Execution ? 7.f : Perfect && E.Target==F.LocalId ? 4.f :
        E.Crit && E.By==F.LocalId ? 2.5f : Amount*DistanceScale*5.f;
    ApplyImpulse(E.Dx,E.Dz,Amount*DistanceScale,Zoom);
    if (Gain<=0.f) return {};
    if (E.Target==F.LocalId) return {.7f*Gain,.4f*Gain,.13f};
    const float Duration=Execution ? .2f : Heavy ? .135f : Perfect ? .16f : E.Weight==TEXT("guarded") ? .07f : .085f;
    return {Gain*FMath::Min(1.f,Amount*1.6f),Gain*FMath::Min(1.f,Amount*2.4f),Duration};
}

void FVigilCamera::Update(FVigilFrame& F,float Dt,float Aspect,bool ReducedMotion,FName Page)
{
    Dt=FMath::Clamp(Dt,0.f,.1f); Aspect=FMath::Clamp(Aspect,1.f,4.f);
    ScreenAspect=FMath::Max(.1f,Aspect);
    if (!ReducedMotion && !F.Paused) Clock+=Dt;
    ProjectionShift=0.f;
    const float Drift=ReducedMotion ? 0 : FMath::Sin(float(Clock)*.24f);
    if (F.Phase==TEXT("hub"))
    {
        Started=false; Lock=0; SplitSeen=false; F.LockId=0;
        if (Page==TEXT("fighters") || Page==TEXT("mirror") || Page==TEXT("customise") || Page==TEXT("practice") || Page==TEXT("refit"))
        {
            const bool Practice=Page==TEXT("practice") || Page==TEXT("refit");
            const float Target=Inspect && !Practice ? 1.f:0.f;
            Face=ReducedMotion ? Target : FMath::Lerp(Face,Target,Smooth(13.f,Dt));
            const auto* Actor=F.Local();
            const float FaceZ=Actor && Actor->Kind==TEXT("varangian") ? 174.f :
                Actor && (Actor->Kind==TEXT("toxotes") || Actor->Kind==TEXT("melodos")) ? 154.f : 162.f;
            if (Face<.001f) PortraitHero=NAME_None;
            const float FOV=FMath::Lerp(38.f,26.f,Face);
            // Leave room for the crosswise pick while preserving the
            // portrait lens and the existing composition of the spear.
            const bool Pick=Actor && Actor->Build.WeaponSet==TEXT("mattock");
            const float WideAspect=FMath::Max(Pick ? FMath::Lerp(16.f/9.f,1.5f,Face) : 1.5f,Aspect);
            const float Arm=FMath::Lerp(Practice ? (Pick ? 436.f : 425.f) : (Pick ? 375.f : 354.f),164.f,Face);
            const float Right=Arm*FMath::Tan(FMath::DegreesToRadians(FOV*.5f))*WideAspect;
            // Slide the lens, not the viewing angle, to keep the same silhouette
            // and weapon clearance as the fighter selection portrait.
            const float Framing=Page==TEXT("fighters") ? (Pick ? -36.f : -26.f) : (Pick ? 18.f : -16.f);
            float Offset=FMath::Lerp(Framing,.33f*Right,Face);
            if (Practice)
            {
                Offset=-26.f*Arm/354.f;
                ProjectionShift=(Pick?.572f:.547f)*FMath::Min(1.f,(16.f/9.f)/Aspect)+Offset/Right;
            }
            F.Camera=FVector(3050+Arm,Offset,FMath::Lerp(Practice ? 105.f : 122.f,FaceZ+3.f,Face));
            F.View=(FVector(3050,Offset,FMath::Lerp(Practice ? 80.f : 99.f,FaceZ-3.f,Face))-F.Camera).Rotation();
            HorizontalFov=Horizontal(FOV,WideAspect);
        }
        else
        {
            Face=0;
            F.Camera=FVector(1910,14*Drift,142);
            F.View=(FVector(-980,540,442+10*Drift)-F.Camera).Rotation();
            HorizontalFov=Horizontal(51.f,Aspect);
        }
        return;
    }
    if (F.Phase==TEXT("choice"))
    {
        F.Camera=FVector(296,211+15*Drift,170); F.View=FRotator(-13.29,0,0);
        HorizontalFov=Horizontal(48.98f,Aspect);
        return;
    }
    const FVigilBody* P=F.Local();
    if (!P || P->RungOut || P->Out)
        for (const auto& B:F.Bodies) if (B.IsHero() && B.Live()) { P=&B; break; }
    if (!P) { F.Camera=FVector(1920,0,265); F.View=FRotator(-4,180,0); return; }
    if (!Started || Followed!=P->Id)
    {
        X=P->X; Z=P->Z; Y=1.52f; Distance=3.7f; Side=.5f; Yaw=P->Yaw; Pitch=.16f; Roll=Spin=Punch=0;
        Kick=Impulse=FVector3f::ZeroVector; Started=true; Followed=P->Id; Crowd=Sight=Squeeze=Chariot=Overtake=Tall=Mirror=Orbit=0;
        Shoulder=1;
    }
    if (F.Paused && !F.Online) Dt=0;
    bool Big=false, Doubles=false, Cart=false;
    float Headroom=0, Overtaking=0;
    int32 Near=0;
    for (const auto& B:F.Bodies) if (B.Live() && !B.IsHero())
    {
        Big|=B.IsBoss() && IsNear(*P,B,14.f);
        if (B.Kind==TEXT("quadriga") && IsNear(*P,B,11.f))
        {
            Cart=true;
            // The harness extends several metres past its collision disc.
            // Keep the player's view above a passing wheel without turning
            // the camera toward a horse they deliberately ran past.
            const float Dx=B.X-P->X,Dz=B.Z-P->Z;
            const float Along=-(Dx*FMath::Sin(Yaw)+Dz*FMath::Cos(Yaw));
            const float Across=FMath::Abs(Dx*FMath::Cos(Yaw)-Dz*FMath::Sin(Yaw));
            const bool Loose=FMath::CountBits(uint32(B.Variant&15))>=3;
            Overtaking=FMath::SmoothStep(-1.5f,.9f,Along)*(1.f-FMath::SmoothStep(5.f,9.f,Along))*
                (1.f-FMath::SmoothStep(Loose?.8f:1.5f,Loose?2.f:3.9f,Across))*(Loose?.48f:1.f);
        }
        // Frame the top of a lifted mallet, chain or steering oar. Fade out
        // as the fighter turns away, so a pursuer cannot steer the view.
        if (B.IsBoss() && B.Kind!=TEXT("quadriga") && B.Height>3.3f)
        {
            const float Dx=B.X-P->X,Dz=B.Z-P->Z;
            const float Range=FMath::Sqrt(D2(Dx,Dz));
            const float Front=(Dx*FMath::Sin(Yaw)+Dz*FMath::Cos(Yaw))/FMath::Max(.01f,Range);
            const float Amount=FMath::SmoothStep(.15f,.76f,Front)*(1.f-FMath::SmoothStep(2.7f,8.f,Range));
            Headroom=FMath::Max(Headroom,Amount);
        }
        Doubles|=B.Kind==TEXT("porphyry_empress") && B.Variant!=0;
        Near+=IsNear(*P,B,4.5f);
    }
    // Do not let a lock acquired before the split point out the original.
    // All three figures remain valid and equally weighted for a fresh lock.
    const auto* Focus=Lock ? F.Find(Lock):nullptr;
    const bool ConfirmedKill=Focus && !Focus->IsHero() && Focus->Hp<=0.f;
    if (!Focus || !Focus->Live() || UnderWater(F,*Focus) || !IsNear(*P,*Focus,25.f) ||
        (Doubles && !SplitSeen && Focus->Kind==TEXT("porphyry_empress")))
    {
        Focus=nullptr; Lock=0;
        if (AutoRelock && ConfirmedKill && !Doubles && !SplitSeen && !F.Paused && F.Fighting())
        {
            StepLock(F,0);
            if (Lock) Focus=F.Find(Lock);
        }
    }
    SplitSeen=Doubles;
    // Give all three silhouettes the same floor space, without revealing which one is real.
    Mirror=FMath::Lerp(Mirror,Doubles?1.f:0.f,Smooth(5.f,Dt));
    Chariot=FMath::Lerp(Chariot,Cart?1.f:0.f,Smooth(5.f,Dt));
    Tall=FMath::Lerp(Tall,Headroom,Smooth(5.f,Dt));
    Overtake=FMath::Lerp(Overtake,Overtaking,Smooth(Overtaking>Overtake?8.f:3.f,Dt));
    if (Focus)
    {
        const float Dx=Focus->X-P->X,Dz=Focus->Z-P->Z;
        if (D2(Dx,Dz)>.36f) Yaw+=FMath::UnwindRadians(FMath::Atan2(Dx,Dz)-Yaw)*Smooth(9,Dt);
        Pitch=FMath::Lerp(Pitch,Big?.06f:.20f,Smooth(3,Dt));
    }
    if (P->Id!=F.LocalId) Yaw+=FMath::UnwindRadians(P->Yaw-Yaw)*Smooth(5,Dt);
    Yaw=FMath::UnwindRadians(Yaw); Pitch=FMath::Clamp(Pitch,-.50f,1.05f);
    const float Follow=Smooth(16+20*Squeeze,Dt);
    X=FMath::Lerp(X,P->X,Follow); Z=FMath::Lerp(Z,P->Z,Follow);
    Y=FMath::Lerp(Y,1.52f+P->Y*.5f,Smooth(10,Dt));
    const bool AimClass=P->Kind==TEXT("toxotes") || P->Kind==TEXT("alchemist");
    const bool Shooter=AimClass || P->Kind==TEXT("kandelaptes");
    const bool Aim=AimClass && (P->Action==TEXT("guard") || P->Action==TEXT("charge") || (P->Input.Buttons&VigilButton::Guard));
    Sight=FMath::Lerp(Sight,Aim?1.f:Shooter?.35f:0.f,Smooth(9,Dt));
    Crowd=FMath::Lerp(Crowd,(Near>=3 && !Big) ? 1.f:0.f,Smooth(6,Dt));
    const float Close=FMath::Max(0.f,(Sight-.35f)/.65f), Wide=FMath::Min(1.f,Sight/.35f);
    const float TallView=Tall*(1.f-Close);
    const float Desired=(Big?5.2f:3.7f+.65f*Crowd)+.35f*Wide-1.75f*Close+.75f*Chariot+.83f*TallView;
    const float CP=FMath::Cos(Pitch),SP=FMath::Sin(Pitch);
    auto Clear=[&](float Px,float Pz,float R)
    {
        // Fallen porphyry fades only along the eye-to-shoulder ray. It
        // still blocks every actor, attack, projectile and fresh lock.
        if (VigilArena::Place(Px,Pz,R)) return false;
        for (const auto& B:F.Bodies)
        {
            // All three figures fade along the sight line. Applying physical
            // camera collision to even one would either crush the boom or
            // identify the real queen through the player's back.
            if ((Doubles && B.Kind==TEXT("porphyry_empress")) || B.Kind==TEXT("quadriga")) continue;
            // Regular fighters already fade on the eye-to-shoulder ray.
            if (B.IsBoss() && B.Live() && B.Radius>.55f && D2(B.X-Px,B.Z-Pz)<FMath::Square(B.Radius+.12f)) return false;
        }
        return true;
    };
    // At arm's length the fighter can hide an entire striking hand or
    // the identifying reflection. Orbit the lens independently of aim and
    // movement. Never move a free shooter's reticle off the convergence ray.
    float Reveal=0.f;
    if (Big && !ReducedMotion && (Focus || !Shooter))
    {
        const float ForwardX=FMath::Sin(Yaw),ForwardZ=FMath::Cos(Yaw);
        for (const auto& B:F.Bodies)
        {
            if (!B.Live() || !B.IsBoss() || (Focus && B.Id!=Focus->Id)) continue;
            const float Dx=B.X-P->X,Dz=B.Z-P->Z;
            const float Range=FMath::Sqrt(D2(Dx,Dz));
            const float Front=(Dx*ForwardX+Dz*ForwardZ)/FMath::Max(.01f,Range);
            // Equally close replicas get exactly the same consideration.
            const float SideBySide=FMath::SmoothStep(.74f,.965f,Front)*
                (1.f-FMath::SmoothStep(1.8f,5.4f,Range));
            Reveal=FMath::Max(Reveal,SideBySide*(B.Kind==TEXT("quadriga")?.60f:1.f));
        }
    }
    // Bring the iron into view as the player loads the mattock. Lead into
    // the hammer stroke during charge, never orbit around a free reticle.
    // A close boss still needs the wider of the two angles.
    float WantIron=0.f;
    if (!ReducedMotion && P->Build.WeaponSet==TEXT("mattock") &&
        (P->Action==TEXT("charge") || P->Action==TEXT("mattock_heavy")))
    {
        const float Facing=FMath::UnwindRadians(P->Yaw-Yaw);
        const float Along=FMath::Max(1.f,Distance*CP);
        const float DesiredIron=Facing+FMath::DegreesToRadians(12.f)-FMath::Atan2(.5f,Along);
        WantIron=FMath::Clamp(DesiredIron,0.f,.32f)*(1.f-FMath::SmoothStep(.34f,.66f,FMath::Abs(Facing)));
    }
    const float WantedOrbit=FMath::Max(WantIron,Reveal*(Focus?.54f:.415f)*(1.f-.32f*Close));
    if (WantedOrbit>.12f)
    {
        // Prefer a stable shoulder. Switch only when the other boom
        // actually buys space in the arcade or against an end wall.
        auto Room=[&](float Hand)
        {
            const float A=Yaw+Hand*WantedOrbit,Sin=FMath::Sin(A),Cos=FMath::Cos(A);
            const float Limit=FMath::Min(4.6f,Desired);
            for (float D=.55f; D<Limit; D+=.25f)
                if (!Clear(X-.5f*Hand*Cos-Sin*CP*D,Z+.5f*Hand*Sin-Cos*CP*D,.3f)) return D;
            return Limit;
        };
        const float Available=Room(Shoulder);
        if (Available<3.2f && Room(-Shoulder)>Available+1.1f) Shoulder=-Shoulder;
    }
    else if (FMath::Abs(Orbit)<.015f) Shoulder=1.f;
    const float Turn=(WantedOrbit*Shoulder-Orbit)*Smooth(6.f,Dt);
    if (ReducedMotion) { Orbit=0; Shoulder=1.f; }
    else Orbit+=FMath::Clamp(Turn,-1.4f*Dt,1.4f*Dt);
    const float OrbitStrength=FMath::Min(1.f,FMath::Abs(Orbit)/.5f);
    const float Fx=FMath::Sin(Yaw+Orbit),Fz=FMath::Cos(Yaw+Orbit),Rx=-Fz,Rz=Fx;
    const float SwingSide=1.f-2.f*FMath::SmoothStep(0.f,.34f,-Orbit);
    const float Offset=(.5f+.1f*Wide+.12f*Close-.15f*Squeeze+.54f*Mirror*(1.f-Close))*SwingSide;
    float SideFree=Clear(X+Rx*Offset,Z+Rz*Offset,.25f)?Offset:.1f*SwingSide;
    if (ReducedMotion && Focus && Focus->IsBoss() && Big && SideFree>.2f)
    {
        // A fixed lateral viewpoint separates the two bodies without
        // pivoting the view away from the aim vector. Walk the full boom
        // before widening so a pier cannot force the eye into the fighter.
        const float Spread=FMath::Min(1.98f,Desired*FMath::Min(1.8f,Aspect)*.235f)*(1.f-.35f*Close);
        for (float D=Offset+.16f; D<=Spread+.001f; D+=.16f)
        {
            bool Blocked=false;
            for (float Back=0;Back<Desired+.15f;Back+=.25f)
                if (!Clear(X+Rx*D-Fx*CP*Back,Z+Rz*D-Fz*CP*Back,.34f)) { Blocked=true; break; }
            if (Blocked) break;
            SideFree=D;
        }
    }
    Side=FMath::Lerp(Side,SideFree,Smooth(8,Dt));
    float Free=.55f;
    for (float S=.55f;S<=Desired+.10f;S+=.10f)
    {
        if (!Clear(X+Rx*Side-Fx*CP*S,Z+Rz*Side-Fz*CP*S,.28f)) break;
        Free=FMath::Min(S,Desired);
    }
    Distance=FMath::Min(Free+.07f,FMath::Lerp(Distance,Free,Smooth(Free<Distance ? 26.f:3.2f,Dt)));
    Squeeze=FMath::Lerp(Squeeze,FMath::Clamp((2.2f-Free)/1.1f,0.f,1.f),Smooth(8,Dt));
    const int32 Steps=FMath::Max(1,FMath::CeilToInt(Dt/.008f));
    const float H=Dt/Steps;
    for (int32 I=0;I<Steps;++I)
    {
        Impulse-=H*(Kick*420.f+Impulse*32.f);
        Kick+=H*Impulse;
        Spin-=H*(260.f*Roll+24.f*Spin); Roll+=H*Spin;
    }
    Punch*=FMath::Exp(-7*Dt);
    const float K=Squeeze*Squeeze*(3.f-2.f*Squeeze);
    float Px=X+Rx*Side-Fx*CP*Distance+Kick.X,Pz=Z+Rz*Side-Fz*CP*Distance+Kick.Z;
    VigilArena::Place(Px,Pz,.18f);
    const float Rise=Overtake*(ReducedMotion?.65f:1.55f)*(1.f-.65f*Close);
    const float Open=Y+.12f+SP*Distance+.38f*Crowd+.54f*Mirror*(1.f-Close)+Rise+(Focus?.57f:0.f)*OrbitStrength*(1.f-Close);
    const float Py=FMath::Max(.35f,FMath::Lerp(Open,FMath::Max(Open,P->Y+2.6f),K)+Kick.Y);
    const float Ahead=FMath::Lerp(6*CP,1.9f,K);
    const float Lift=Chariot*(1.f-Close)*(Focus?.35f:1.18f)*(1.f-Overtake)+TallView*(Focus?.18f:1.35f);
    const float AimY=FMath::Lerp(Y+.10f-SP*6+(Big && Focus ? .5f:0.f)+Lift,P->Y+.75f,K);
    const FVector AimAt=Vigil::World(X+Rx*Side*.9f+Fx*Ahead+.4f*Kick.X,Z+Rz*Side*.9f+Fz*Ahead+.4f*Kick.Z,AimY);
    EyeX=Px; EyeZ=Pz;
    F.Camera=Vigil::World(Px,Pz,Py);
    F.View=(AimAt-F.Camera).Rotation(); F.View.Roll=FMath::RadiansToDegrees(Roll);
    HorizontalFov=Horizontal(56.f+12.f*K-9.f*Close-Punch+3.f*Chariot+3.5f*TallView,Aspect);
    F.LockId=Lock;
}
