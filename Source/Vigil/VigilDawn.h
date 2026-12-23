#pragma once

#include "VigilTypes.h"

// Local, optional end scene. Neither the authoritative over event nor the
// result HUD uses this crew's positions, ticks or freshly reset poses.
namespace VigilDawn
{
    inline bool Survivor(const FVigilFrame& F,const FVigilBody& B)
    {
        // The last unanimous vote marks every survivor as already paid.
        // A fighter who left on a previous Watch keeps that earlier ending.
        return B.IsHero() && !B.Out && B.Hp>0 && !B.DownUntil && (!B.RungOut || B.RungWatch==F.Watch);
    }

    inline bool Eligible(const FVigilFrame& F)
    {
        const auto* Me=F.Local();
        return F.Phase==TEXT("over") && F.Result==TEXT("dawn") && F.Watch>=9 && F.Watch<=(F.Original?9:12) &&
            F.Practice.IsNone() && Me && Survivor(F,*Me);
    }

    inline float Time(float Previous,float Dt,bool Show,bool Settle)
    {
        if (!Show) return -1.f;
        if (Settle) return 5.f;
        return Previous<0 ? 0.f : FMath::Min(5.f,Previous+FMath::Max(0.f,Dt));
    }

    inline bool CanSkip(const FVigilFrame& F,float Clock)
    {
        return Clock>=.28f && Clock<5.f && Eligible(F);
    }

    inline void Camera(FVigilFrame& F,float Aspect,float& Horizontal)
    {
        const float U=FMath::Clamp(F.DawnSeconds/3.5f,0.f,1.f);
        const float Q=U*U*(3.f-2.f*U);
        F.Camera=Vigil::World(-3.48f+.28f*Q,10.45f-.60f*Q,1.35f+.08f*Q);
        F.View=(Vigil::World(4,-14,6)-F.Camera).Rotation();
        Horizontal=FMath::RadiansToDegrees(2.f*FMath::Atan(FMath::Tan(FMath::DegreesToRadians(29.f))*FMath::Max(1.57f,Aspect)));
    }

    // Work only on a render copy, retaining the original membership, gear
    // and character identity. Never hide a remote result or alter its purse.
    inline void PlaceCrew(FVigilFrame& F)
    {
        F.Bodies.RemoveAll([&](const FVigilBody& B){return !Survivor(F,B);});
        const int32 Index=F.Bodies.IndexOfByPredicate([&](const auto& B){return B.Id==F.LocalId;});
        if (Index>0) F.Bodies.Swap(0,Index);
        if (F.Bodies.Num()>4) F.Bodies.SetNum(4);
        F.Fields.Reset(); F.Shots.Reset(); F.Warnings.Reset(); F.Events.Reset();
        F.LockId=F.EnemiesLeft=0; F.HeroPreview=F.Paused=false;
        struct FMark { float X,Z,Facing; };
        static constexpr FMark Marks[]={{-4.52f,3.91f,1.80f},{-3.51f,1.76f,2.88f},{-1.88f,.57f,3.06f},{.12f,-.99f,-3.f}};
        // Hold the long spear on the outside of the group. Turning toward
        // the apse keeps its full length clear of the next survivor.
        static constexpr FMark PartyFront={-5.15f,3.15f,2.92f};
        const int32 Start=F.Tick;
        F.Tick+=FMath::RoundToInt(60.f*F.DawnSeconds);
        for (int32 I=0;I<F.Bodies.Num();++I)
        {
            const auto& M=I==0 && F.Bodies.Num()>=3 ? PartyFront :
                Marks[F.Bodies.Num()==2 ? I*2 : (F.Bodies.Num()==3 && I==2 ? 3:I)];
            auto& B=F.Bodies[I];
            B.RungOut=false;
            B.SpawnTick=Start;
            B.Act(Start,TEXT("locomotion"));
            B.X=B.PrevX=M.X; B.Z=B.PrevZ=M.Z; B.Yaw=M.Facing;
            B.Vx=B.Vz=B.Y=B.Charge=B.Stagger=0.f;
            B.FrozenUntil=B.Conditions=B.Target=B.DeathTick=0;
            B.Input={};
            const bool Brine=B.Combat.bBrine;
            const int32 Charges=B.Combat.OilCharges;
            B.Combat={};
            B.Combat.OilCharges=Charges;
            B.Combat.bBrine=Brine;
        }
    }
}
