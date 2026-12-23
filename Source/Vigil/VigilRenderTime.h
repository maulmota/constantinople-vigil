#pragma once

#include "VigilArena.h"
#include "VigilTypes.h"

// Keep the most recent action, hit and input on the current tick. Only the
// disposable render copy may advance by part of the next interval. Repeated
// renders of the same tick must always start from the same simulation sample.
namespace VigilRenderTime
{
    inline float Fraction(double Accumulator)
    {
        const double T=Accumulator*60.;
        return FMath::IsFinite(T) && T>.0001 ? float(FMath::Min(T,.999999)) : 0.f;
    }

    inline void Advance(FVigilFrame& Display)
    {
        const float T=Display.PoseFraction;
        if (T<=0 || T>=1 || Display.Paused || !Display.Fighting()) return;
        for (auto& B:Display.Bodies)
        {
            if (!B.Live() || B.bSuspended || B.SpawnTick>=Display.Tick || B.FrozenUntil>Display.Tick) continue;
            // No leading a contact, turn to a target, knockback, phase warp
            // or root-locked attack. Interpolate the bones separately.
            if (B.Action!=TEXT("locomotion") && B.Action!=TEXT("walk") && B.Action!=TEXT("dodge")) continue;
            const float Dx=B.X-B.PrevX,Dz=B.Z-B.PrevZ;
            if (Dx*Dx+Dz*Dz>.3f*.3f) continue;
            const float Turn=FMath::FindDeltaAngleRadians(B.PrevYaw,B.Yaw);
            if (FMath::Abs(Turn)<.11f) B.Yaw=FMath::UnwindRadians(B.Yaw+T*Turn);
            if (Dx==0.f && Dz==0.f) continue;
            float X=B.X+T*Dx,Z=B.Z+T*Dz;
            if (!VigilArena::Place(Display,X,Z,B.Radius))
            {
                B.X=X; B.Z=Z;
            }
        }
        for (auto& Q:Display.Shots)
        {
            // Only continue a straight flight until the nearest known wall,
            // floor or target. A projectile never produces a speculative hit.
            const float Dt=T*Vigil::Dt, X=Q.X+Q.Vx*Dt,Z=Q.Z+Q.Vz*Dt,Y=Q.Y+Q.Vy*Dt;
            if (Y<0 || VigilArena::Clearance(X,Z)<=Q.Combat.Radius ||
                VigilArena::Blocked(Display,Q.X,Q.Z,X,Z)) continue;
            const float Step=FMath::Sqrt(FMath::Square(X-Q.X)+FMath::Square(Z-Q.Z));
            if (Step>1.f || Display.Bodies.ContainsByPredicate([&](const FVigilBody& B){
                return B.Id!=Q.By && B.Live() && Q.Friendly!=B.IsHero() &&
                    FMath::Square(B.X-Q.X)+FMath::Square(B.Z-Q.Z)<=FMath::Square(Step+B.Radius+Q.Combat.Radius);
            })) continue;
            Q.X=X; Q.Y=Y; Q.Z=Z;
        }
    }
}
