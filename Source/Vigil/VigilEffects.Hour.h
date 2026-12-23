#pragma once

#include "VigilTypes.h"
#include "VigilHour.h"

// Shared with the HUD. The wire carries a final bearing and a four-place
// latch register. Its nibbles are assigned by warning ID, never array order.
namespace VigilNoon
{
    struct FDial
    {
        int32 Id = 0, By = 0, Age = 0, Progress = 0, Stars = 0;
        FVector D = FVector::ZeroVector, G = FVector::ZeroVector;
        FVector Lamp = FVector::ZeroVector, Hint = FVector::ZeroVector;
        float Angle = 0, Final = 0, HintRadius = 25.f;
    };

    struct FLayout
    {
        FDial Dials[4];
        int32 Count = 0, Best = 0, BestIndex = INDEX_NONE;
    };

    // Pass the rendered water elevation, before any effects-plane offset.
    inline FLayout Describe(const FVigilFrame& Frame, float SurfaceCm)
    {
        FLayout Out;
        const FVigilBody* Keeper = nullptr;
        for (const FVigilWarning& W : Frame.Warnings)
        {
            if (W.Move != TEXT("hour_noon") || Frame.Tick < W.Tick || Frame.Tick >= W.Lands ||
                Out.Count >= 4) continue;
            if (!Keeper) Keeper = Frame.Find(W.By);
            if (!Keeper || Keeper->Id != W.By) continue;
            int32 Slot = Out.Count;
            while (Slot > 0 && Out.Dials[Slot - 1].Id > W.Id)
            {
                Out.Dials[Slot] = Out.Dials[Slot - 1];
                --Slot;
            }
            FDial& Dial = Out.Dials[Slot];
            Dial.Id = W.Id;
            Dial.By = W.By;
            Dial.Age = Frame.Tick - W.Tick;
            Dial.Final = W.Yaw;
            Dial.Angle = VigilHour::Bearing(W.Yaw, Keeper->Phase, Dial.Age);
            Dial.Stars = VigilHour::Stars(Dial.Age);
            Dial.D = Vigil::World(W.X, W.Z);
            Dial.D.Z = SurfaceCm + 2.5f;
            const FVector Aim(FMath::Cos(W.Yaw), -FMath::Sin(W.Yaw), 0);
            const FVector Moving(FMath::Cos(Dial.Angle), -FMath::Sin(Dial.Angle), 0);
            Dial.G = Dial.D + Aim * (100 * VigilHour::StandOffset);
            Dial.Lamp = Dial.D - Moving * (100 * VigilHour::LightOffset);
            // Mount the three stars on the near bank. A fighter can occupy
            // the central footprint without standing on the countdown.
            FVector Near = Frame.Camera - Dial.G;
            Near.Z = 0;
            // A close view would crop a projecting plaque. Ease it toward
            // the viewer at middle distances to clear the fighter's hem
            // and expose the rear notches of the progress ring.
            const float U = FMath::Clamp((float(Near.Size()) - 325.f) / 105.f, 0.f, 1.f);
            const float Bank = 55.f + 15.f * U * U * (3.f - 2.f * U);
            Dial.Hint = Dial.G + Near.GetSafeNormal(1.e-7, Aim) * Bank + FVector(0, 0, 32);
            ++Out.Count;
        }
        for (int32 I = 0; I < Out.Count; ++I)
        {
            FDial& Dial = Out.Dials[I];
            Dial.Progress = Dial.Age >= VigilHour::Settle ? VigilHour::Progress(Keeper->Variant, I) : 0;
            if (Out.BestIndex == INDEX_NONE || Dial.Progress > Out.Best)
            {
                Out.BestIndex = I;
                Out.Best = Dial.Progress;
            }
        }
        return Out;
    }
}
