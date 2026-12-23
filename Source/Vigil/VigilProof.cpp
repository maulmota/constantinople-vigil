#include "VigilController.h"
#include "VigilOrigin.h"
#include "VigilClient.h"
#include "VigilCombat.h"
#include "VigilEnemies.h"
#include "VigilArena.h"
#include "VigilMode.h"
#include "VigilTests.h"
#include "VigilRenderTime.h"
#include "VigilDeck.h"
#include "VigilDawn.h"
#include "VigilWire.h"
#include "VigilDrill.h"
#include "VigilPractice.h"
#include "VigilHUD.h"
#include "Engine/World.h"
#include "UnrealClient.h"
#include "InputKeyEventArgs.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

namespace
{
    bool CheckImpact()
    {
        FVigilFrame F;
        F.LocalId=1; F.Shake=1;
        FVigilCamera Camera;
        FVigilEvent E;
        E.Type=TEXT("hit"); E.By=1; E.Target=2;
        const auto Check=[&](FName Weight,float Large,float Small,float Time)
        {
            E.Weight=Weight;
            const auto Pulse=Camera.Impact(E,F);
            constexpr float Tolerance=1.e-6f; // The large and small amplitudes are products of two floats.
            const bool Matches=FMath::IsNearlyEqual(Pulse.Strong,Large,Tolerance)
                && FMath::IsNearlyEqual(Pulse.Weak,Small,Tolerance) && FMath::IsNearlyEqual(Pulse.Duration,Time,Tolerance);
            if (!Matches) UE_LOG(LogTemp,Warning,TEXT("Impact %s gave %.7f / %.7f for %.7fs"),*Weight.ToString(),Pulse.Strong,Pulse.Weak,Pulse.Duration);
            return Matches;
        };
        if (!Check(TEXT("light"),.192f,.288f,.085f) || !Check(TEXT("heavy"),.48f,.72f,.135f)
            || !Check(TEXT("execution"),.88f,1.f,.2f) || !Check(TEXT("guarded"),.16f,.24f,.07f)
            || !Check(TEXT("perfect"),.4f,.6f,.16f)) return false;
        E.By=3;
        if (!Check(TEXT("light"),0,0,0)) return false;
        E.Target=1;
        if (!Check(TEXT("heavy"),.7f,.4f,.13f)) return false;
        F.Shake=0; F.Rumble=.65f; Camera=FVigilCamera();
        if (!Check(TEXT("heavy"),.455f,.26f,.13f) || !Camera.Impulse.IsNearlyZero() || Camera.Punch!=0) return false;
        F.Rumble=0; F.Shake=1;
        if (!Check(TEXT("heavy"),0,0,0) || Camera.Punch<=0) return false;
        Camera=FVigilCamera(); E.By=1; E.Target=2; E.Crit=true;
        if (!Check(TEXT("light"),0,0,0) || Camera.Punch!=2.5f) return false;
        Camera=FVigilCamera(); F.Rumble=1.f; E=FVigilEvent();
        E.Type=TEXT("loose"); E.By=1; E.Tick=13; E.Dx=1; E.Power=1.f;
        if (!Check(NAME_None,.12f,.24f,.055f) || Camera.Impulse.X>=0 || Camera.Punch!=2.f) return false;
        if (!Check(NAME_None,0,0,0) || Camera.Punch!=2.f) return false;
        E.By=3; E.Tick++;
        if (!Check(NAME_None,0,0,0)) return false;
        Camera=FVigilCamera(); E.Type=TEXT("perfectDodge"); E.By=1;
        if (!Check(NAME_None,.10f,.43f,.085f) || Camera.Punch!=3.f) return false;
        E.Type=TEXT("impact"); E.Move=TEXT("name_home"); E.By=2;
        if (!Check(NAME_None,0,0,0)) return false;
        auto& P=F.Bodies.AddDefaulted_GetRef(); P.Kind=TEXT("martim"); P.Id=1; P.X=1;
        E.Move=TEXT("slam"); Camera=FVigilCamera(); F.Shake=0;
        if (!Check(NAME_None,.375f,.16875f,.12f) || !Camera.Impulse.IsNearlyZero() || Camera.Punch!=0) return false;
        E.Tick++; E.X=26;
        return Check(NAME_None,0,0,0);
    }

    bool CheckRenderTime()
    {
        FVigilFrame World;
        World.LocalId=1; World.Phase=TEXT("wave"); World.Tick=120;
        auto& Body=World.Bodies.AddDefaulted_GetRef();
        Body.Kind=TEXT("martim"); Body.Id=1; Body.PrevX=-.05f; Body.Vx=3.f;
        Body.Yaw=-UE_PI+.02f; Body.PrevYaw=UE_PI-.02f;
        auto& Arrow=World.Shots.AddDefaulted_GetRef();
        Arrow.Id=2; Arrow.By=1; Arrow.Kind=TEXT("arrow"); Arrow.Friendly=true;
        Arrow.X=-1.f; Arrow.Y=1.25f; Arrow.Vx=18.f;
        auto& Event=World.Events.AddDefaulted_GetRef(); Event.Tick=World.Tick; Event.Type=TEXT("loose");
        for (const int32 Rate:{60,120,240})
        {
            const int32 Divisions=Rate/60;
            for (int32 Step=0;Step<Divisions;++Step)
            {
                const float T=float(Step)/Divisions;
                FVigilFrame Display=World;
                Display.PoseFraction=VigilRenderTime::Fraction(double(Step)/Rate);
                VigilRenderTime::Advance(Display);
                if (Display.Tick!=120 || !FMath::IsNearlyEqual(Display.PoseFraction,T,1.e-6f) ||
                    !FMath::IsNearlyEqual(Display.Local()->X,.05f*T,1.e-6f) ||
                    !FMath::IsNearlyEqual(Display.Local()->Yaw,Body.Yaw+.04f*T,1.e-5f) ||
                    !FMath::IsNearlyEqual(Display.Shots[0].X,-1.f+.30f*T,1.e-6f) ||
                    Display.Events.Num()!=1 || Display.Events[0].Tick!=120 || Body.X!=0.f || Arrow.X!=-1.f) return false;
            }
        }
        World.PoseFraction=.75f;
        for (int32 Case=0;Case<7;++Case)
        {
            FVigilFrame Display=World;
            auto& B=Display.Bodies[0];
            switch (Case)
            {
            case 0: Display.Paused=true; break;
            case 1: B.FrozenUntil=121; break;
            case 2: B.Act(120,TEXT("heavy"),20,3,12); break;
            case 3: B.PrevX=1.f; break;
            case 4: B.Hp=0; break;
            case 5: B.SpawnTick=120; break;
            case 6: B.X=15.59f; B.PrevX=15.44f; break;
            }
            const float X=B.X;
            VigilRenderTime::Advance(Display);
            if (X!=B.X) return false;
        }
        // Do not lead the arrow through an enemy before a real impact.
        auto& Enemy=World.Bodies.AddDefaulted_GetRef();
        Enemy.Kind=TEXT("hound"); Enemy.Id=3; Enemy.X=-.5f;
        VigilRenderTime::Advance(World);
        return Arrow.X==-1.f;
    }

    bool CheckSight()
    {
        FVigilCamera Camera;
        Camera.Started=true; Camera.Followed=1; Camera.Yaw=0;
        Camera.EyeX=.72f; Camera.EyeZ=-3.f;
        FVigilFrame F;
        F.Bodies.Reserve(4);
        auto& Me=F.Bodies.AddDefaulted_GetRef();
        Me.Id=1; Me.Kind=TEXT("toxotes");
        auto& Front=F.Bodies.AddDefaulted_GetRef();
        Front.Id=2; Front.Kind=TEXT("cinder_archer"); Front.Z=4; Front.X=.72f;
        auto& Back=F.Bodies.AddDefaulted_GetRef();
        Back.Id=3; Back.Kind=Front.Kind; Back.Z=9; Back.X=.72f;
        auto Check=[&](float Dx,float Dz){ return FMath::IsNearlyEqual(Camera.Bearing(F,1),FMath::Atan2(Dx,Dz),1.e-5f); };
        if (!Check(.72f,4.f)) return false;
        Front.Hp=0;
        if (!Check(.72f,9.f)) return false;
        Back.X=4.f;
        for (auto Kind : {TEXT("alchemist"),TEXT("kandelaptes"),TEXT("toxotes")})
        {
            Me.Kind=Kind;
            if (!Check(.72f,11.f)) return false;
        }
        Me.Kind=TEXT("martim");
        if (!Check(0.f,1.f)) return false;
        Camera.Lock=3;
        if (!Check(4.f,9.f)) return false;
        Back.Hp=0;
        return Check(0.f,1.f);
    }
    bool CheckLock()
    {
        FVigilFrame F;
        F.Phase=TEXT("wave"); F.LocalId=1;
        F.Bodies.Reserve(4);
        auto& Me=F.Bodies.AddDefaulted_GetRef();
        Me.Id=1; Me.Kind=TEXT("martim"); Me.Z=5; Me.Yaw=UE_PI;
        auto& Boss=F.Bodies.AddDefaulted_GetRef();
        Boss.Id=2; Boss.Kind=TEXT("porphyry_empress");
        FVigilCamera Camera;
        auto Frame=[&](){ ++F.Tick; Camera.Update(F,Vigil::Dt,16.f/9.f,false,NAME_None); };
        Frame(); Camera.ToggleLock(F); Frame();
        if (F.LockId!=2) return false;
        for (int32 I=1;I<=2;++I)
        {
            auto& Mirror=F.Bodies.AddDefaulted_GetRef();
            Mirror.Id=I+2; Mirror.Kind=Boss.Kind; Mirror.Variant=I; Mirror.X=(I==1 ? 3.f:-3.f);
        }
        Frame();
        if (F.LockId) return false;
        for (int32 I=1;I<=3;++I)
        {
            const auto& B=F.Bodies[I];
            Camera.Yaw=FMath::Atan2(B.X-Me.X,B.Z-Me.Z);
            Camera.ToggleLock(F); Frame();
            if (F.LockId!=B.Id) return false;
            Camera.ToggleLock(F); Frame();
        }
        Camera.ToggleLock(F); Frame();
        F.Bodies.Pop(); Frame();
        return Camera.Lock==0 && F.LockId==0;
    }
    bool CheckTargetSteps()
    {
        FVigilFrame F;
        F.Phase=TEXT("wave"); F.LocalId=1; F.Tick=120;
        F.Bodies.Reserve(7);
        const auto Add=[&](int32 Id,float X,float Z) -> FVigilBody&
        {
            auto& B=F.Bodies.AddDefaulted_GetRef();
            B.Id=Id; B.Kind=Id==1 ? TEXT("martim") : TEXT("gilt_hound");
            B.X=X; B.Z=Z; B.Yaw=0;
            return B;
        };
        Add(1,0,0);
        auto& Centre=Add(2,0,5);
        auto& Left=Add(3,2,5);
        auto& Right=Add(4,-2,5);
        Add(5,-.1f,-6);     // behind the lens
        Add(6,-12,3);       // outside the frame
        Add(7,-.3f,4).Kind=TEXT("toxotes");
        F.Camera=Vigil::World(0,-3,1.25f);
        F.View=FRotator::ZeroRotator;
        FVigilCamera C;
        C.Lock=2;
        C.StepLock(F,-1);
        if (C.Lock!=3) return false;
        C.StepLock(F,-1);
        if (C.Lock!=3) return false;
        C.StepLock(F,1);
        if (C.Lock!=2) return false;
        C.StepLock(F,1);
        if (C.Lock!=4) return false;
        C.StepLock(F,1);
        if (C.Lock!=4) return false;
        C.StepLock(F,-1);
        if (C.Lock!=2) return false;
        auto& Fallen=F.Fields.AddDefaulted_GetRef();
        Fallen.Kind=TEXT("column"); Fallen.X=-1; Fallen.Z=2.5f; Fallen.R=.55f; Fallen.Until=220;
        C.StepLock(F,1);
        if (C.Lock!=2) return false;
        F.Fields.Reset();
        F.State=TEXT("drowned");
        Right.Action=TEXT("spawn"); Right.ActionTick=F.Tick-47; Right.Windup=120;
        C.StepLock(F,1);
        if (C.Lock!=2) return false;
        ++F.Tick; C.StepLock(F,1);
        if (C.Lock!=4) return false;
        C.Lock=2;
        Centre.Hp=0.f; Left.Hp=0.f;
        auto Step=[&]() { C.Update(F,Vigil::Dt,16.f/9.f,false,NAME_None); };
        Step();
        if (C.Lock) return false;
        C.AutoRelock=true; C.Lock=2; Step();
        if (C.Lock!=Right.Id || F.LockId!=Right.Id) return false;
        C.ToggleLock(F); Step();
        if (C.Lock || F.LockId) return false;
        C.Lock=2; Left.Kind=Right.Kind=TEXT("porphyry_empress"); Left.Hp=100; Left.Variant=1;
        Step();
        if (C.Lock || F.LockId) return false;
        // On a stable split the player can choose any image manually.
        C.Lock=3; C.StepLock(F,1);
        return C.Lock==4;
    }

    bool CheckShoulder()
    {
        FVigilFrame F;
        F.Phase=TEXT("wave"); F.LocalId=1; F.Bodies.Reserve(2);
        auto& Me=F.Bodies.AddDefaulted_GetRef();
        Me.Id=1; Me.Kind=TEXT("martim"); Me.Yaw=UE_PI;
        auto& Boss=F.Bodies.AddDefaulted_GetRef();
        Boss.Id=2; Boss.Kind=TEXT("bellfounder"); Boss.Height=4.12f; Boss.Radius=1.1f;
        for (float Ratio:{4.f/3.f,16.f/9.f,21.f/9.f})
        for (float Gap:{1.6f,2.7f,4.5f})
        {
            Boss.Z=-Gap;
            FVigilCamera Rest;
            Rest.Lock=2;
            for (int I=0;I<150;++I) Rest.Update(F,Vigil::Dt,Ratio,true,NAME_None);
            const double Half=FMath::Tan(FMath::DegreesToRadians(Rest.HorizontalFov*.5f));
            auto Project=[&](const FVigilBody& B)
            {
                const FVector At=F.View.UnrotateVector(B.World(1.5f)-F.Camera);
                return .5+.5*At.Y/(Half*At.X);
            };
            const double PlayerX=Project(Me),BossX=Project(Boss);
            if (Rest.Orbit!=0.f || Rest.Distance<4.9f || PlayerX<.075 || BossX>.92 ||
                FMath::Abs(BossX-PlayerX)<.018 || FMath::Abs(FMath::UnwindRadians(Rest.MovementYaw(F,1)-UE_PI))>.001f)
            {
                UE_LOG(LogTemp,Warning,TEXT("Stationary shoulder %.3f %.2f eye %.2f, hero %.3f, boss %.3f"),Ratio,Gap,Rest.Distance,PlayerX,BossX);
                return false;
            }
        }
        // The body is turned eleven degrees into the backswing. The iron
        // needs twelve degrees of separation from the lens during contact.
        Boss.Kind=TEXT("practice_post"); Boss.Z=-2.f;
        Me.Build.WeaponSet=TEXT("mattock");
        FVigilCamera Iron;
        Iron.Update(F,Vigil::Dt,16.f/9.f,false,NAME_None);
        Me.Yaw=-2.947f;
        Me.Action=TEXT("charge");
        for (int I=0;I<54;++I) Iron.Update(F,Vigil::Dt,16.f/9.f,false,NAME_None);
        Me.Action=TEXT("mattock_heavy");
        for (int I=0;I<7;++I) Iron.Update(F,Vigil::Dt,16.f/9.f,false,NAME_None);
        const float Facing=FMath::Atan2(Me.X-Iron.EyeX,Me.Z-Iron.EyeZ);
        const float Degrees=FMath::RadiansToDegrees(FMath::UnwindRadians(Facing-Me.Yaw));
        if (Degrees<10.f || Degrees>14.f || Iron.Orbit<.17f ||
            FMath::Abs(FMath::UnwindRadians(Iron.MovementYaw(F,1)-Iron.Yaw-Iron.Orbit))>.001f) return false;
        Iron.Lock=2;
        if (FMath::Abs(FMath::UnwindRadians(Iron.MovementYaw(F,1)-UE_PI))>.001f) return false;
        Iron.Update(F,Vigil::Dt,16.f/9.f,true,NAME_None);
        return Iron.Orbit==0.f;
    }

    bool CheckBossFraming()
    {
        FVigilFrame F;
        F.Phase=TEXT("wave"); F.LocalId=1;
        F.Bodies.Reserve(4);
        auto& Player=F.Bodies.AddDefaulted_GetRef();
        Player.Id=1; Player.Kind=TEXT("martim"); Player.Yaw=UE_PI;
        auto& Foe=F.Bodies.AddDefaulted_GetRef();
        Foe.Id=2; Foe.Kind=TEXT("bellfounder"); Foe.Height=4.12f; Foe.Radius=1.1f;
        for (float Aspect : {4.f/3.f,16.f/9.f,21.f/9.f})
        for (bool Locked : {false,true})
        for (float Gap : {1.6f,2.7f,4.5f,6.f,8.f})
        {
            Foe.Z=-Gap;
            FVigilCamera Cam;
            if (Locked) Cam.Lock=Foe.Id;
            for (int32 I=0; I<120; ++I) Cam.Update(F,Vigil::Dt,Aspect,false,NAME_None);
            const double HalfSlope=FMath::Tan(FMath::DegreesToRadians(Cam.HorizontalFov*.5f))/Aspect;
            auto ScreenY=[&](const FVector& World)
            {
                const FVector Eye=F.View.UnrotateVector(World-F.Camera);
                return Eye.X>1 ? .5-.5*Eye.Z/(Eye.X*HalfSlope) : -1.;
            };
            // Allow space for the full windup above the crown and the
            // player's feet above the info strip, at three aspect ratios.
            const double Head=ScreenY(Foe.World(5.56f)),Feet=ScreenY(Player.World());
            if (!(Head>.055 && Head<.32 && Feet>.65 && Feet<.865))
            {
                UE_LOG(LogTemp,Warning,TEXT("Framing aspect=%.3f lock=%d gap=%.2f head=%.3f feet=%.3f"),Aspect,Locked,Gap,Head,Feet);
                return false;
            }
            if (Gap<=2.7f)
            {
                auto ScreenX=[&](const FVector& World)
                {
                    const FVector Eye=F.View.UnrotateVector(World-F.Camera);
                    return Eye.Y/(Eye.X*2*HalfSlope*Aspect);
                };
                const double Separation=FMath::Abs(ScreenX(Foe.World(1.5f))-ScreenX(Player.World(1.5f)));
                if (Separation<(Locked?.044:.032) || !FMath::IsNearlyZero(FMath::UnwindRadians(Cam.Bearing(F,1)-UE_PI),.001f))
                    return false;
            }
        }

        // Solid to attacks, the fallen shaft fades for our camera. It
        // must not crush the boom into the hero at melee distance.
        Foe.Z=-1.7f;
        auto& Column=F.Fields.AddDefaulted_GetRef();
        Column.Kind=TEXT("column"); Column.X=.4f; Column.Z=1.35f; Column.R=.78f; Column.Until=120;
        FVigilCamera Close;
        for (int32 I=0; I<100; ++I) Close.Update(F,Vigil::Dt,16.f/9.f,false,NAME_None);
        if (Close.Distance<5.f || Close.Squeeze>.01f || !VigilArena::Blocked(F,0.f,0.f,.5f,4.f)) return false;
        F.Fields.Reset();
        FVigilCamera Steady;
        Steady.Lock=2;
        for (int32 I=0; I<100; ++I) Steady.Update(F,Vigil::Dt,16.f/9.f,true,NAME_None);
        if (Steady.Orbit!=0.f) return false;
        Player.Kind=TEXT("toxotes");
        FVigilCamera FreeAim;
        for (int32 I=0; I<100; ++I) FreeAim.Update(F,Vigil::Dt,16.f/9.f,false,NAME_None);
        if (FreeAim.Orbit!=0.f) return false;
        Player.Kind=TEXT("martim");
        Foe.Kind=TEXT("porphyry_empress"); Foe.Height=3.f; Foe.Radius=.94f; Foe.Z=-5.f;
        auto& Rear=F.Bodies.AddDefaulted_GetRef();
        Rear.Id=3; Rear.Kind=Foe.Kind; Rear.Height=Foe.Height; Rear.Radius=Foe.Radius;
        Rear.Variant=1; Rear.X=.6f; Rear.Z=1.95f;
        auto& Other=F.Bodies.AddDefaulted_GetRef();
        Other.Id=4; Other.Kind=Foe.Kind; Other.Variant=2; Other.X=-4.f;
        auto ClearSight=[&]()
        {
            FVigilCamera Cam;
            for (int32 I=0; I<100; ++I) Cam.Update(F,Vigil::Dt,16.f/9.f,false,NAME_None);
            return Cam.Distance>5.f && Cam.Squeeze<.01f;
        };
        if (!ClearSight()) return false;
        Swap(Foe.Variant,Rear.Variant);
        if (!ClearSight()) return false;
        // A broad Sentinel between the shoulder and lens should fade in the
        // actor pass without pinning the camera to the back of the fighter.
        Foe.Kind=TEXT("bellfounder"); Foe.Variant=0;
        Rear.Kind=TEXT("bronze_sentinel"); Rear.Variant=0; Rear.Radius=.72f;
        F.Bodies.Pop();
        return ClearSight();
    }

    bool CheckVictory()
    {
        for (const bool Long:{false,true})
        for (const bool Room:{false,true})
        for (const int32 Rate:{20,60,144})
        {
            FVigilVictory V;
            FVigilFrame F;
            F.NightId=TEXT("proof"); F.LocalId=1;
            F.Watch=Long?9:2; F.Online=Room; F.Boss=Long; F.Tick=999;
            F.Phase=TEXT("wave");
            F.Bodies.SetNum(2);
            auto& P=F.Bodies[0]; auto& B=F.Bodies[1];
            P.Id=1; P.Kind=TEXT("martim");
            P.Act(981,TEXT("heavy"),15,12,25);
            B.Id=8; B.Kind=Long?TEXT("chain_warden"):TEXT("gilt_hound");
            const float Dt=1.f/Rate;
            V.Step(F,Dt,true);
            if (V.Showing()) return false;
            F.Phase=Long?TEXT("over"):TEXT("boon");
            if (Long) F.Result=TEXT("dawn");
            F.Tick=B.DeathTick=1000; B.Hp=0;
            P.Act(F.Tick,TEXT("locomotion")); P.Banked=Long?670:0;
            F.Fields.AddDefaulted(); F.Shots.AddDefaulted(); F.Warnings.AddDefaulted();
            for (const TCHAR* Action:{TEXT("hit"),TEXT("death"),TEXT("watchClear"),TEXT("loot")})
            {
                auto& E=F.Events.AddDefaulted_GetRef(); E.Type=Action; E.Tick=F.Tick;
            }
            V.Step(F,Dt,true);
            if (!V.Showing() || F.VictorySeconds!=0.f || V.Shot.Tick!=1000 ||
                V.Shot.Phase!=TEXT("wave") || V.Shot.Fields.Num() || V.Shot.Shots.Num() ||
                V.Shot.Warnings.Num() || V.Shot.Events.Num()!=4 || V.Shot.Bodies[1].DeathTick!=1000 ||
                V.Shot.Bodies[0].Action!=TEXT("heavy") || V.ForSound(F).Events.Num()!=2) return false;
            if (P.Action!=TEXT("locomotion") || F.Events.Num()!=4 ||
                F.Fields.Num()!=1 || F.Shots.Num()!=1 || F.Warnings.Num()!=1) return false;
            F.Events.Reset();
            int32 Steps=0;
            while (V.Showing() && Steps<2*Rate)
            {
                ++Steps;
                if (!Long) F.Tick=1000+Steps*60/Rate;
                V.Step(F,Dt,true);
                if (V.Showing())
                {
                    if (V.Shot.Tick!=1000+FMath::FloorToInt(V.Seconds*60.f) || V.Shot.PoseFraction<0.f ||
                        V.Shot.PoseFraction>=1.f || V.Shot.Events.Num() || V.ForSound(F).Tick!=1000) return false;
                }
            }
            if (V.Showing() || FMath::Abs(Steps*Dt-(Long?1.4f:.6f))>Dt+.001f ||
                F.Events.Num() || B.DeathTick!=1000 || P.Banked!=(Long?670:0)) return false;
            const auto& Paid=V.ForSound(F);
            if (Paid.Events.Num()!=2 || Paid.Events[0].Type!=TEXT("watchClear") ||
                Paid.Events[1].Type!=TEXT("loot") || Paid.Events[1].Tick!=F.Tick || !F.Events.IsEmpty()) return false;
            V.Step(F,Dt,true);
            if (V.Showing() || V.ForSound(F).Events.Num()!=0) return false;

            // No cut on joining the summary, a lost trial, an absent
            // fighter, a new night or the reduce-motion path.
            for (int32 I=0;I<6;++I)
            {
                F.Tick=1200; F.Phase=TEXT("wave"); F.Result=NAME_None; P.RungOut=false;
                B.Hp=100; B.DeathTick=0; V.Step(F,Dt,I!=0);
                F.Phase=TEXT("over"); F.Tick=B.DeathTick=1201; B.Hp=0;
                F.Practice=B.Kind; F.Result=I==1?TEXT("fell"):TEXT("won");
                if (I==2) F.NightId=TEXT("fresh");
                if (I==3) P.RungOut=true;
                V.Step(F,Dt,I!=4);
                if (V.Showing()!=(I==5)) return false;
            }
            F.Phase=TEXT("hub");
            V.Step(F,Dt,false);
            if (V.Showing() || !V.Ending.IsEmpty() || V.bCut) return false;
        }
        return true;
    }

    bool CheckDawn()
    {
        using namespace VigilDawn;
        FVigilFrame Real;
        Real.Phase=TEXT("over"); Real.Result=TEXT("dawn"); Real.Watch=12;
        Real.LocalId=2; Real.Tick=6712; Real.Lamps=1695; Real.Online=true; Real.State=TEXT("burning");
        if (Eligible(Real)) return false;
        Real.Events.AddDefaulted_GetRef().Type=TEXT("over");
        Real.Fields.AddDefaulted(); Real.Warnings.AddDefaulted(); Real.Shots.AddDefaulted();
        const auto Add=[&](int32 Id,FName ClassId) -> FVigilBody&
        {
            auto& Member=Real.Bodies.AddDefaulted_GetRef();
            Member.Id=Id; Member.Kind=ClassId; Member.Name=ClassId.ToString();
            Member.Build.Hero=ClassId; Member.Act(527,TEXT("heavy")); Member.Tier=3;
            Member.X=9.f; Member.Z=5.f; Member.Hp=40; Member.FrozenUntil=Real.Tick+4;
            Member.Banked=489; Member.Combat.bBrine=ClassId==TEXT("alchemist");
            return Member;
        };
        Add(1,TEXT("martim")).Build.WeaponSet=TEXT("mattock");
        Add(2,TEXT("alchemist"));
        Add(3,TEXT("echo"));
        Add(4,TEXT("toxotes")).Out=true;
        Add(5,TEXT("kandelaptes")).RungOut=true;
        Add(6,TEXT("varangian")).DownUntil=Real.Tick+22;
        if (!Eligible(Real) || CanSkip(Real,.2f) || !CanSkip(Real,1.f) || CanSkip(Real,5.f)) return false;
        for (const int32 Id:{3,4,5,6})
        {
            Real.LocalId=Id;
            if (Eligible(Real) || CanSkip(Real,1.f)) return false;
        }
        Real.LocalId=2; Real.Watch=8;
        if (Eligible(Real)) return false;
        for (int32 Late=9;Late<=12;++Late)
        {
            Real.Watch=Late;
            auto& Self=Real.Bodies[1];
            if (!Eligible(Real)) return false;
            Self.RungOut=Self.RungDawn=true;
            Self.RungWatch=Late-1;
            if (Eligible(Real)) return false;
            Self.RungWatch=Late;
            if (!Eligible(Real)) return false;
            auto Copy=Real;
            Copy.DawnSeconds=0;
            PlaceCrew(Copy);
            if (Copy.Bodies.Num()!=2 || !Copy.Local() || !Copy.Local()->Live() ||
                !Self.RungOut || Self.RungWatch!=Late || !Self.RungDawn || Self.Banked!=489) return false;
            Self.RungOut=Self.RungDawn=false; Self.RungWatch=0;
        }
        Real.Watch=9; Real.Original=true;
        if (!Eligible(Real) || !CanSkip(Real,2.f)) return false;
        Real.Watch=12;
        if (Eligible(Real)) return false;
        Real.Original=false; Real.Practice=TEXT("echo");
        if (Eligible(Real)) return false;
        Real.Practice=NAME_None; Real.Result=TEXT("fell");
        if (Eligible(Real)) return false;
        Real.Result=TEXT("dawn"); Real.Phase=TEXT("wave");
        if (Eligible(Real)) return false;
        Real.Phase=TEXT("over");
        if (Time(-1.f,.9f,true,false)!=0.f || Time(1.f,-.1f,true,false)!=1.f ||
            Time(-1.f,0.f,true,true)!=5.f || Time(4.96f,.1f,true,false)!=5.f ||
            Time(5.f,1.f,true,false)!=5.f || Time(1.f,.2f,false,true)!=-1.f) return false;
        for (int32 Count=1;Count<=4;++Count)
        {
            FVigilFrame Shot=Real;
            Shot.Bodies[0].Out=Count==1;
            Shot.Bodies[3].Out=Count<3;
            Shot.Bodies[4].RungOut=Count<4;
            Shot.DawnSeconds=3.5f;
            PlaceCrew(Shot);
            const auto& Self=Shot.Bodies[0];
            if (Shot.Bodies.Num()!=Count || Self.Id!=2 || !Self.Combat.bBrine || Self.Hp!=40 ||
                Self.Banked!=489 || Self.Kind!=TEXT("alchemist") || Self.Tier!=3 || Self.SpawnTick!=Real.Tick ||
                Shot.Tick!=Real.Tick+210 || Self.Action!=TEXT("locomotion") || Self.FrozenUntil ||
                Shot.Lamps!=Real.Lamps || Shot.State!=Real.State || Shot.LockId || Shot.HeroPreview ||
                Shot.Events.Num() || Shot.Warnings.Num() || Shot.Fields.Num() || Shot.Shots.Num() ||
                (Count>1 && Shot.Bodies[1].Build.WeaponSet!=TEXT("mattock"))) return false;
            for (const auto& Member:Shot.Bodies)
                if (!Member.Live() || !Member.IsHero() || Member.PrevX!=Member.X || Member.PrevZ!=Member.Z) return false;
            for (float Aspect:{4.f/3.f,16.f/9.f,21.f/9.f})
            {
                float Fov=0;
                Camera(Shot,Aspect,Fov);
                const FVector Eye=Shot.Camera;
                if (!Eye.Equals(Vigil::World(-3.2f,9.85f,1.43f),.01) || Fov<80.f || Fov>110.f) return false;
                Shot.DawnSeconds=5.f;
                Camera(Shot,Aspect,Fov);
                if (!Eye.Equals(Shot.Camera,.001)) return false;
            }
        }
        return Real.Bodies.Num()==6 && Real.Local()->X==9.f && Real.Local()->Action==TEXT("heavy") &&
            Real.Tick==6712 && Real.Events.Num()==1 && Real.Fields.Num()==1 && Real.Local()->Banked==489;
    }
    FString ProofRoot(const FString& Label)
    {
        const FString Root=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Proof")/Label);
        IFileManager::Get().MakeDirectory(*Root,true);
        return Root;
    }
    void WriteProof(const FString& Label,const FString& File,const FString& Text)
    {
        const FString Path=ProofRoot(Label)/File;
        if (!FFileHelper::SaveStringToFile(Text,*Path,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
            UE_LOG(LogTemp,Error,TEXT("Could not write %s"),*Path);
    }
}

#include "VigilHands.inl"

void AVigilController::RunChecks()
{
    FString Report,Error;
    const bool Balance=FParse::Param(FCommandLine::Get(),TEXT("VigilBalance"));
    const bool Rules=VigilTests::Run(Report,Balance);
    const bool OriginalRules=VigilOrigin::Check(Error);
    Report.Appendf(TEXT("%s  Original nine-Watch campaign, decisions, cards, rewards and reset %s\n"),OriginalRules?TEXT("PASS"):TEXT("FAIL"),*Error);
    const bool Transport=VigilWire::SelfTest(Error);
    Report.Appendf(TEXT("%s  Snapshot, interpolation and build codec %s\n"),Transport?TEXT("PASS"):TEXT("FAIL"),*Error);
    const bool Economy=FVigilProfile::SelfTest(Report);
    Error.Reset();
    const bool Effects=FVigilEffects::Check(Error);
    Report.Appendf(TEXT("%s  Combat effects geometry and telegraphs %s\n"),Effects?TEXT("PASS"):TEXT("FAIL"),*Error);
    const bool Impact=CheckImpact();
    Report.Appendf(TEXT("%s  Local gamepad impact strengths, timings, remote hits and reduced motion\n"),Impact?TEXT("PASS"):TEXT("FAIL"));
    const bool RenderTime=CheckRenderTime();
    Report.Appendf(TEXT("%s  60/120/240 Hz render motion, seam, freeze, walls and shot contact isolation\n"),RenderTime?TEXT("PASS"):TEXT("FAIL"));
    const bool Sight=CheckSight();
    Report.Appendf(TEXT("%s  Ranged reticle convergence, empty range and exact lock bearing\n"),Sight?TEXT("PASS"):TEXT("FAIL"));
    const bool Framing=CheckBossFraming();
    Report.Appendf(TEXT("%s  Lifted boss weapons, floor framing and equal camera fade paths through the split\n"),Framing?TEXT("PASS"):TEXT("FAIL"));
    const bool Fall=CheckVictory();
    Report.Appendf(TEXT("%s  Final contact, camera clock, one-time rewards, practice, co-op and reduced motion\n"),Fall?TEXT("PASS"):TEXT("FAIL"));
    const bool Dawn=CheckDawn();
    Report.Appendf(TEXT("%s  Dawn survivors, skip, reduced motion, settled camera and untouched rewards\n"),Dawn?TEXT("PASS"):TEXT("FAIL"));
    const bool ShoulderCheck=CheckShoulder();
    Report.Appendf(TEXT("%s  Stationary shoulder, visible mattock and movement independent of a locked orbit\n"),ShoulderCheck?TEXT("PASS"):TEXT("FAIL"));
    const bool TargetSteps=CheckTargetSteps();
    Report.Appendf(TEXT("%s  Target steps, fallen columns, underwater entry and opt-in relock on death\n"),TargetSteps?TEXT("PASS"):TEXT("FAIL"));
    const bool Lock=CheckLock();
    Report.Appendf(TEXT("%s  Empress split breaks lock, allows retargeting and clears a vanished target\n"),Lock?TEXT("PASS"):TEXT("FAIL"));
    Error.Reset();
    const bool Skills=VigilDrill::Check(Error);
    Report.Appendf(TEXT("%s  All 21 real skill casts in the review sequence %s\n"),Skills?TEXT("PASS"):TEXT("FAIL"),*Error);
    Error.Reset();
    const bool Nave=FVigilNave::Check(Error);
    Report.Appendf(TEXT("%s  Nave geometry, lamps, tides and reflected wakes %s\n"),Nave?TEXT("PASS"):TEXT("FAIL"),*Error);
    Error.Reset();
    const bool Practice=VigilPractice::Check(Error);
    Report.Appendf(TEXT("%s  Practice target, solo boss trials and reward isolation %s\n"),Practice?TEXT("PASS"):TEXT("FAIL"),*Error);
    const bool Passed=Rules && OriginalRules && Practice && Transport && Economy && Effects && Impact && RenderTime && Sight && Framing && Fall && Dawn && ShoulderCheck && TargetSteps && Lock && Skills && Nave;
    Report+=Passed?TEXT("VIGIL_TESTS_PASS\n"):TEXT("VIGIL_TESTS_FAIL\n");
    WriteProof(Client->Label,TEXT("Tests.txt"),Report);
    TArray<FString> Lines;
    Report.ParseIntoArrayLines(Lines);
    for (const auto& Line:Lines) UE_LOG(LogTemp,Display,TEXT("%s"),*Line);
    FPlatformMisc::RequestExitWithStatus(false,Passed?0:1);
}

void AVigilController::Proof(float Dt)
{
    auto& C=*Client;
    const auto& F=Visible;
    ++C.Frames;
    if (C.Frames==1 && FParse::Param(FCommandLine::Get(),TEXT("VigilHands"))) C.Hands=MakeShared<FVigilHands>();
    if (C.Hands)
    {
        C.Hands->Run(*this,C);
        if (C.Hands->Done) return;
    }
    const auto* P=F.Local();
    // Sample the same disposable pose and sockets the effects see. Avoid any
    // file I/O during normal play. Authority columns let the companion check
    // compare different rendering rates against one 60 Hz command stream.
    static const bool RenderProbe=FParse::Param(FCommandLine::Get(),TEXT("VigilRenderProbe"));
    if (RenderProbe && C.IsTest && P && C.Scene.IsValid() && F.Tick>=179 && F.Tick<=420)
    {
        const bool Predicted=C.Active && !C.bRemote && F.PoseFraction>0.f && F.Fighting() && C.TestCamera.IsNone();
        const auto* Drawn=Predicted ? C.RenderSample.Local() : P;
        FVector Hand=FVector::ZeroVector, Foot=Hand, Tip=Hand;
        const bool HasHand=C.Actors.Socket(P->Id,TEXT("handR"),Hand);
        const bool HasFoot=C.Actors.Socket(P->Id,TEXT("footL"),Foot);
        const bool HasTip=C.Actors.Socket(P->Id,TEXT("weaponTip"),Tip);
        C.Report.Appendf(TEXT("VIGIL_MOTION %d %d %.6f %.5f %.5f %.5f %.5f %.5f %.5f %d %d %d %s %d ")
            TEXT("%.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f\n"),
            C.Frames,F.Tick,F.PoseFraction,P->X,P->Z,P->Yaw,Drawn?Drawn->X:P->X,Drawn?Drawn->Z:P->Z,
            Drawn?Drawn->Yaw:P->Yaw,F.Events.Num(),P->LastSeq,P->ActionTick,*P->Action.ToString(),
            int32(HasHand)|(int32(HasFoot)<<1)|(int32(HasTip)<<2),
            Hand.X,Hand.Y,Hand.Z,Foot.X,Foot.Y,Foot.Z,Tip.X,Tip.Y,Tip.Z);
    }
    const double Now=FPlatformTime::Seconds();
    if (C.LastFrame>0 && C.Seconds>=3 && C.FrameTimes.Num()<100000 && F.Fighting())
        C.FrameTimes.Add(float((Now-C.LastFrame)*1000.));
    C.LastFrame=Now;
    // Let long unattended runs stop on the actual receipt, even when the
    // hero fell several Watches early. Keep cooperative seats alive until
    // their synchronized timeout and leave enough time for the dawn tableau.
    static const bool ExitAtResult=FParse::Param(FCommandLine::Get(),TEXT("VigilExitAtResult"));
    if (ExitAtResult && C.IsTest && C.Auto && !F.Online && F.Phase==TEXT("over") &&
        F.Phase!=C.LastPhase && C.AutoExit>0.f)
        C.AutoExit=FMath::Min(C.AutoExit,C.Seconds+9.25f);
    const float CaptureTime=(!C.Drill.IsNone() || C.Crowd) ? float(F.Tick)*Vigil::Dt : C.Seconds;
    // Slow frames during asynchronous loading can advance several simulation
    // ticks. Use the actual tick for contact sheets without pinning auto-exit
    // to a clock that stops when a drill is interrupted or an encounter ends.
    static const bool TickShots=FParse::Param(FCommandLine::Get(),TEXT("VigilTickShots"));
    const float ShotClock=TickShots ? float(F.Tick)*Vigil::Dt : CaptureTime;
    // A result can be settled while the last weapon is still falling.
    // Start Dawn captures when its camera opens, even on a later frame.
    if (C.IsTest && !TickShots && F.VictorySeconds==0.f &&
        FParse::Param(FCommandLine::Get(),TEXT("VigilVictoryShots")))
    {
        const bool Long=C.Victory.Shot.Boss;
        for (const float Delay:{.015f,.18f,.38f,.57f,.76f,1.10f,1.36f,1.51f})
            if (Long || Delay<=.76f) C.ShotTimes.Add(ShotClock+Delay);
        C.ShotTimes.Sort();
    }
    if (C.LastPhase!=F.Phase && C.Drill.IsNone() && !C.Crowd &&
        FParse::Param(FCommandLine::Get(),TEXT("VigilPhaseShots")) &&
        (F.Phase==TEXT("boon") || F.Phase==TEXT("choice") || F.Phase==TEXT("over") || F.Phase==TEXT("waiting")))
    {
        C.ShotTimes.Add(ShotClock+.78f+(C.Victory.Showing() && C.Victory.Shot.Boss?.84f:0.f));
        C.ShotTimes.Sort();
    }
    if (C.IsTest && !TickShots && F.DawnSeconds>=0 && !C.DawnCaptured &&
        FParse::Param(FCommandLine::Get(),TEXT("VigilDawnShots")))
    {
        C.DawnCaptured=true;
        for (const float Delay:{.10f,1.70f,2.6f,3.55f,4.9f,5.25f,6.55f})
            C.ShotTimes.Add(ShotClock+Delay);
        C.ShotTimes.Sort();
    }
    if (C.IsTest && C.Active && F.DawnSeconds>=.28f && F.DawnSeconds<5.f)
    {
        float SkipAt=0;
        if (FParse::Value(FCommandLine::Get(),TEXT("VigilSkipDawnAt="),SkipAt) && F.DawnSeconds>=SkipAt)
        {
            const float Before=F.DawnSeconds;
            const bool Skipped=Menu(TEXT("skipdawn"));
            UE_LOG(LogTemp,Display,TEXT("VIGIL_DAWN_SKIP from=%.3f to=%.3f accepted=%d"),Before,F.DawnSeconds,int32(Skipped));
        }
    }
    const bool Capture=C.ShotTimes.IsValidIndex(C.Captures) && ShotClock+.00001f>=C.ShotTimes[C.Captures] &&
        FApp::CanEverRender() && !FScreenshotRequest::IsScreenshotRequested();
    if (C.LastPhase!=F.Phase || C.Seconds>=C.NextLog || Capture)
    {
        C.LastPhase=F.Phase; C.NextLog=C.Seconds+1.f;
        int32 Party=0;
        for (const auto& B:F.Bodies) Party+=B.IsHero();
        const auto* HUD=Cast<AVigilHUD>(GetHUD());
        FString Summary=FString::Printf(
            TEXT("t=%.2f frames=%d tick=%d phase=%s page=%s W=%d wave=%d state=%s party=%d enemies=%d id=%d hero=%s hp=%.1f action=%s pos=%.2f,%.2f hits=%d kills=%d net=%d warnings=%d shots=%d ack=%d"),
            C.Seconds,C.Frames,F.Tick,*F.Phase.ToString(),HUD?*HUD->Page.ToString():TEXT("none"),F.Watch,F.Wave,
            *F.State.ToString(),Party,F.EnemiesLeft,F.LocalId,P?*P->Kind.ToString():TEXT("none"),P?P->Hp:0.f,
            P?*P->Action.ToString():TEXT("none"),P?P->X:0.f,P?P->Z:0.f,C.Contacts,C.Kills,C.SnapshotCount,F.Warnings.Num(),F.Shots.Num(),P?P->LastSeq:0);
        if (C.Victory.Showing()) Summary+=FString::Printf(TEXT(" fall=%.3f fallTick=%d bossFall=%d paid=%d"),
            C.Victory.Seconds,C.Victory.StartTick+FMath::FloorToInt(C.Victory.Seconds*Vigil::Rate),int32(C.Victory.Shot.Boss),int32(C.Paid));
        if (F.DawnSeconds>=0) Summary+=FString::Printf(TEXT(" dawnSeconds=%.3f paid=%d"),F.DawnSeconds,int32(C.Paid));
        if (F.Online) Summary+=FString::Printf(TEXT(" eventseq=%d missed=%d xp=%d coins=%d watch3=%s watch6=%s watch9=%s watch12=%s"),
            F.EventSequence,C.MissedEvents,P?P->Experience:0,P?P->Tesserae:0,F.Bellfounder?TEXT("bellfounder"):TEXT("chain_warden"),
            F.Original?TEXT("chain_warden"):F.Sounding?TEXT("sounder"):TEXT("porphyry_empress"),
            F.Original?TEXT("chain_warden"):F.Hour?TEXT("horologist"):TEXT("quadriga"),
            F.Original?TEXT("none"):F.Keeper?TEXT("keeper"):TEXT("echo"));
        Summary+=F.Original?TEXT(" format=original"):TEXT(" format=expanded");
        if (C.IsTest && P && ExitAtResult)
        {
            Summary+=FString::Printf(TEXT(" earned=%d haul=%d boons=%d oaths=%d drops=%d gear=%s"),
                P->Experience,P->Tesserae,P->Boons.Num(),F.Oaths.Num(),P->Drops.Num(),
                Profile.ComputeStats().WeaponSet.IsNone()?TEXT("base"):*Profile.ComputeStats().WeaponSet.ToString());
            if (F.Boss && F.Phase==TEXT("wave"))
                for (const auto& Body:F.Bodies) if (Vigil::Boss(Body.Kind))
                {
                    Summary+=FString::Printf(TEXT(" boss=%s"),*Body.Kind.ToString());
                    break;
                }
        }
        if (C.bRemote && C.SnapshotCount)
        {
            const auto& G=C.Guest;
            Summary+=FString::Printf(TEXT(" behind=%.2f cursor=%.2f queued=%d starved=%d cuts=%d holds=%d skips=%d restarts=%d snaps=%d"),
                G.Behind,G.Cursor,G.Moves.Num(),G.Starved,G.Cuts,G.Holds,G.Skips,G.Restarts,G.Snaps);
        }
        if (!F.Practice.IsNone())
            Summary+=FString::Printf(TEXT(" practice=%s landed=%d damage=%.3f last=%.3f result=%s"),
                *F.Practice.ToString(),F.PracticeHits,F.PracticeDamage,F.PracticeLast,*F.Result.ToString());
        if (F.Defence && F.Bodies.IsValidIndex(1))
            Summary+=FString::Printf(TEXT(" drill=%s feedback=%s resolved=%d"),
                *F.Bodies[1].Action.ToString(),*F.DefenceResult.ToString(),F.DefenceTick);
        // Replication evidence keyed by actor ID. Repeated classes and
        // mirrors must be distinguishable even if their names coincide.
        for (const auto& B:F.Bodies)
        {
            if (!B.IsHero() && B.Kind!=TEXT("echo")) continue;
            Summary+=FString::Printf(TEXT(" kit%d=%s_%s"),B.Id,*(B.IsHero()?B.Kind:B.EchoOf).ToString(),
                B.Build.WeaponSet.IsNone()?TEXT("base"):*B.Build.WeaponSet.ToString());
        }
        if (C.IsTest && FParse::Param(FCommandLine::Get(),TEXT("VigilFavorSignature")))
        {
            for (const auto& B:F.Bodies)
            {
                if (!B.IsHero()) continue;
                const FName Special=VigilDeck::Signature(B.Kind);
                if (!Special.IsNone() && B.Boons.Contains(Special))
                    Summary+=FString::Printf(TEXT(" sig%d=%s"),B.Id,*Special.ToString());
                if (B.Kind==TEXT("alchemist")) Summary+=FString::Printf(TEXT(" brine%d=%d"),B.Id,int32(B.Combat.bBrine));
                if (B.Kind==TEXT("kandelaptes")) Summary+=FString::Printf(TEXT(" oil%d=%d"),B.Id,B.Combat.OilCharges);
            }
        }
        Summary+=FString::Printf(TEXT(" lock=%d"),F.LockId);
        C.Report+=Summary+TEXT("\n");
        UE_LOG(LogTemp,Display,TEXT("VIGIL_SAMPLE %s"),*Summary);
    }
    if (C.IsTest && C.Auto && F.Online && C.LeaveWatch>0 && F.Watch==C.LeaveWatch &&
        F.Phase==TEXT("wave") && F.Wave==1 && F.Tick-F.WaveStart>=120 && P && P->Experience>=240 && P->Tesserae>=139)
    {
        C.LeaveWatch=0;
        UE_LOG(LogTemp,Display,TEXT("VIGIL_QA_LEAVE watch=%d wave=%d tick=%d"),F.Watch,F.Wave,F.Tick);
        Menu(TEXT("hub"));
        return;
    }
    if (Capture)
    {
        const FString Stem=FString::Printf(TEXT("%02d-%s"),++C.Captures,*F.Phase.ToString());
        const FString Path=ProofRoot(C.Label)/(Stem+TEXT(".png"));
        FScreenshotRequest::RequestScreenshot(Path,false,false);
        C.Report.Appendf(TEXT("%s  camera %s  rotation %s  HFOV %.2f\n"),*Stem,*F.Camera.ToString(),*F.View.ToString(),C.Camera.HorizontalFov);
        for (const auto& B:F.Bodies)
        {
            C.Report.Appendf(TEXT("  %d %s  %s  age %d  %.2f %.2f  health %.1f  yaw %.3f\n"),B.Id,*B.Kind.ToString(),*B.Action.ToString(),F.Tick-B.ActionTick,B.X,B.Z,B.Hp,B.Yaw);
            if (B.Kind==TEXT("keeper"))
            {
                C.Report.Appendf(TEXT("     shutter %04x lamps %03x\n"),B.Variant,F.Lamps);
                for (const TCHAR* Part:{TEXT("handR"),TEXT("handL"),TEXT("face"),TEXT("slit"),
                    TEXT("snuffGrip"),TEXT("snuffSupport"),TEXT("snuffRim"),TEXT("snuffTip")})
                {
                    FVector Point;
                    if (C.Actors.Socket(B.Id,Part,Point)) C.Report.Appendf(TEXT("     %s  %s\n"),Part,*Point.ToString());
                }
                for (const auto& Field:F.Fields)
                    if (Field.Kind==TEXT("lost_name") || Field.Kind==TEXT("carried_name") || Field.Kind==TEXT("keeper_oil"))
                        C.Report.Appendf(TEXT("     %s %d by %d at %.3f %.3f to %.3f %.3f interval %d..%d\n"),
                            *Field.Kind.ToString(),Field.Id,Field.By,Field.X,Field.Z,Field.Tx,Field.Tz,Field.Start,Field.Until);
            }
            if (B.Kind==TEXT("horologist"))
            {
                C.Report.Appendf(TEXT("     latches  %d\n"),B.Variant);
                for (const TCHAR* Part:{TEXT("handR"),TEXT("handL"),TEXT("axis"),TEXT("sun"),TEXT("moon"),
                    TEXT("ratchet"),TEXT("tooth"),TEXT("pivot"),TEXT("heel"),TEXT("needle"),TEXT("lens")})
                {
                    FVector Point;
                    if (C.Actors.Socket(B.Id,Part,Point)) C.Report.Appendf(TEXT("     %s  %s\n"),Part,*Point.ToString());
                }
            }
            if (B.Kind==TEXT("sounder"))
            {
                for (const TCHAR* Part:{TEXT("handR"),TEXT("gripR"),TEXT("handL"),TEXT("gripL"),
                    TEXT("bladeR"),TEXT("lockR"),TEXT("bladeL"),TEXT("lockL"),TEXT("bow"),TEXT("keel")})
                {
                    FVector Point;
                    if (C.Actors.Socket(B.Id,Part,Point)) C.Report.Appendf(TEXT("     %s  %s\n"),Part,*Point.ToString());
                }
            }
            if (F.Defence && B.Kind==TEXT("practice_post"))
            {
                for (const TCHAR* Part:{TEXT("drillAxle"),TEXT("drillTip")})
                {
                    FVector Point;
                    if (C.Actors.Socket(B.Id,Part,Point)) C.Report.Appendf(TEXT("     %s  %s\n"),Part,*Point.ToString());
                }
            }
            if (!B.IsHero() && B.Kind!=TEXT("echo")) continue;
            if (!B.Build.WeaponSet.IsNone())
            {
                C.Report.Appendf(TEXT("     weaponSet  %s\n"),*B.Build.WeaponSet.ToString());
                for (const TCHAR* Part:{TEXT("muzzle"),TEXT("boltNock"),TEXT("pageL"),TEXT("pageR"),TEXT("support"),TEXT("leverGrip"),
                    TEXT("offTip"),TEXT("offBase"),TEXT("rim"),TEXT("shieldFace"),TEXT("cup"),TEXT("chainRoot"),TEXT("chainTip"),TEXT("cupFoot")})
                {
                    FVector Point;
                    if (C.Actors.Socket(B.Id,Part,Point)) C.Report.Appendf(TEXT("     %s  %s\n"),Part,*Point.ToString());
                }
            }
            for (const TCHAR* Part:{TEXT("handR"),TEXT("handL"),TEXT("weaponBase"),TEXT("weaponTip"),TEXT("shield")})
            {
                FVector Point;
                if (C.Actors.Socket(B.Id,Part,Point)) C.Report.Appendf(TEXT("     %s  %s\n"),Part,*Point.ToString());
            }
        }
        WriteProof(C.Label,TEXT("Play.txt"),C.Report);
    }
    if (C.AutoExit>0 && CaptureTime>=C.AutoExit && !Capture && !FScreenshotRequest::IsScreenshotRequested())
    {
        if (!C.FrameTimes.IsEmpty())
        {
            C.FrameTimes.Sort();
            const int32 N=C.FrameTimes.Num();
            const float Median=C.FrameTimes[N/2],P95=C.FrameTimes[FMath::Min(N-1,FMath::FloorToInt(N*.95f))];
            C.Report.Appendf(TEXT("Frame sample  N=%d median=%.2f ms p95=%.2f ms, including captures\n"),N,Median,P95);
        }
        bool GoodAudio=true;
        if (FParse::Param(FCommandLine::Get(),TEXT("VigilAudioProof")))
        {
            FString AudioStats;
            GoodAudio=C.Audio.WriteMix(ProofRoot(C.Label)/TEXT("Gameplay.wav"),AudioStats);
            C.Report.Appendf(TEXT("VIGIL_AUDIO_%s %s\n"),GoodAudio?TEXT("PASS"):TEXT("FAIL"),*AudioStats);
            if (!GoodAudio) { UE_LOG(LogTemp,Error,TEXT("VIGIL_AUDIO_FAIL %s"),*AudioStats); }
            else { UE_LOG(LogTemp,Display,TEXT("VIGIL_AUDIO_PASS %s"),*AudioStats); }
        }
        C.Report.Appendf(TEXT("VIGIL_PROOF_COMPLETE frames=%d captures=%d\n"),C.Frames,C.Captures);
        WriteProof(C.Label,TEXT("Play.txt"),C.Report);
        UE_LOG(LogTemp,Display,TEXT("VIGIL_PROOF_COMPLETE %s"),*C.Label);
        C.AutoExit=0;
        FPlatformMisc::RequestExitWithStatus(false,GoodAudio?0:1);
    }
}
