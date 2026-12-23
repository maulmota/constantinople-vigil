#pragma once

#include "VigilKeeper.h"

// Optional close views for -Angle keeper_*. Operate on a throwaway copy of
// an offline Keeper rehearsal. The host clock, account and inputs stay out
// of this helper. Normal proof shots should use the actual live encounter.
namespace VigilKeeperStudy
{
    inline bool Frame(FVigilFrame& Scene, FName Angle, int32 ElapsedTicks)
    {
        const bool Pair = Angle == TEXT("keeper_pair"), Smoke = Angle == TEXT("keeper_smoke");
        const bool Marker = Angle == TEXT("keeper_marker");
        const bool Walk = Angle == TEXT("keeper_walk"), Carry = Angle == TEXT("keeper_carry") || Marker;
        const bool Drop = Angle == TEXT("keeper_drop");
        if (!(Pair || Smoke || Walk || Carry || Drop) || Scene.Online ||
            Scene.Practice != TEXT("keeper") || !Scene.Local()) return false;
        const auto* Existing = Scene.Bodies.FindByPredicate([](const FVigilBody& B) { return B.Kind == TEXT("keeper"); });
        if (!Existing || !Scene.Local()->IsHero()) return false;
        FVigilBody Hero = *Scene.Local(), Boss = *Existing;
        const int32 Age = Pair ? 108 + FMath::Clamp(ElapsedTicks, 0, 47)
            : Smoke ? 180 + FMath::Clamp(ElapsedTicks, 0, 74)
            : Walk ? 255 + FMath::Clamp(ElapsedTicks, 0, 120)
            : 306 + FMath::Clamp(ElapsedTicks, 0, 96);
        const int32 Start = Scene.Tick - Age;
        const auto& Primary = VigilKeeper::Lamps[10];
        const float Retreat = FMath::Clamp((Age - VigilKeeper::Retreat) / 96.f, 0.f, 1.f);
        const bool Second = !Marker && Age >= VigilKeeper::Reflection;
        Scene.DawnSeconds = -1;
        Scene.NightId = FString(); Scene.Result = NAME_None;
        Scene.Phase = TEXT("wave"); Scene.LockId = 0; Scene.Lamps = 4095 ^ (1 << 10) ^ (int32(Second) << 11);
        if (Marker) { Scene.Keeper = true; Scene.Watch = 12; }
        Scene.Bodies.Reset(); Scene.Shots.Reset(); Scene.Fields.Reset(); Scene.Warnings.Reset(); Scene.Events.Reset();
        for (auto* B : {&Hero, &Boss})
        {
            B->Hp = B->MaxHp; B->Stagger = 0; B->DownUntil = 0; B->RungOut = B->Out = false;
            B->DeathTick = B->Conditions = B->FrozenUntil = B->Target = 0;
            B->SpawnTick = Start - 180; B->Vx = B->Vz = B->Y = 0; B->Input = FVigilInput();
        }
        Boss.Phase = Marker ? 1 : 2;
        Boss.Variant = 11 | (Marker ? 0 : 12 << 4) | (1 << 8) | (int32(Second) << 9);
        Boss.X = Boss.PrevX = Primary.X; Boss.Yaw = UE_PI;
        Boss.Z = Boss.PrevZ = Primary.Z + VigilKeeper::LowRadius + 4.6f * Retreat;
        if (Age < VigilKeeper::Landing) Boss.Act(Start, TEXT("keeper_snuff"), 108, 1, 119);
        else Boss.Act(Start + VigilKeeper::Landing, TEXT("keeper_draw"), 0, 120);
        Hero.Act(Start, TEXT("locomotion"));
        Hero.X = Hero.PrevX = Carry || Drop ? -10.10f : -6.04f;
        Hero.Z = Hero.PrevZ = Carry || Drop ? -14.40f : -11.36f;
        Hero.Yaw = Marker ? -1.06f : Carry || Drop ? 2.55f : -1.85f;
        Scene.Bodies.Add(Hero); Scene.Bodies.Add(Boss);
        if (Pair) return true;
        auto& Name = Scene.Fields.AddDefaulted_GetRef();
        Name.Id = 228; Name.R = VigilKeeper::Pickup;
        Name.Warn = Start + VigilKeeper::Fall; Name.Start = Start + VigilKeeper::Landing;
        Name.End = Start + VigilKeeper::Walk; Name.Until = Start + VigilKeeper::Lost;
        Name.Kind = TEXT("lost_name"); Name.By = Boss.Id;
        Name.Tx = -10; Name.Tz = -12;
        // The path moves directly towards the planted actor at 1.15 m/s.
        constexpr float DX = 2.5f, DZ = 3.2f;
        const float T = FMath::Max(0, Age - VigilKeeper::Walk) * VigilKeeper::NameSpeed * Vigil::Dt /
            FMath::Sqrt(DX * DX + DZ * DZ);
        Name.X = Name.Tx + T * DX; Name.Z = Name.Tz + T * DZ;
        if (Carry || Drop)
        {
            Name.Start = Start + 294;
            Name.End = Name.Until = Name.Start + VigilKeeper::Carry;
            Name.Kind = TEXT("carried_name"); Name.By = Hero.Id;
            Name.X = Hero.X; Name.Z = Hero.Z;
            Name.Tx = Primary.X; Name.Tz = Primary.Z;
            if (Drop && Age >= 330)
            {
                Name.Kind = TEXT("lost_name"); Name.By = Boss.Id;
                Name.Warn = Name.Start = Name.End = Start + 330;
                Name.X = Name.Tx = Hero.X + .44f; Name.Z = Name.Tz = Hero.Z - .53f;
                auto& Fallen = Scene.Bodies[0];
                Fallen.Hp = Fallen.ReviveProgress = Fallen.Shield = Fallen.Charge = 0;
                Fallen.DeathTick = Start + 330; Fallen.DownUntil = Fallen.DeathTick + 1800;
                Fallen.Act(Fallen.DeathTick, TEXT("down"));
            }
        }
        return true;
    }

    // FOV is horizontal, in degrees. Camera and focus use metres here.
    inline bool Camera(FVigilFrame& Scene, FName Angle, float& HorizontalFov)
    {
        const auto Set = [&](float X, float Z, float Y, float Tx, float Tz, float Ty, float Width)
        {
            Scene.Camera = Vigil::World(X, Z, Y);
            Scene.View = (Vigil::World(Tx, Tz, Ty) - Scene.Camera).Rotation();
            HorizontalFov = Width;
        };
        if (Angle == TEXT("keeper_pair"))  Set(0, -1, 1.70f, 0, -15, 3.96f, 86.78f);
        else if (Angle == TEXT("keeper_smoke")) Set(-2.1f, -5.5f, 1.55f, -7.9f, -14.5f, 3.71f, 77);
        else if (Angle == TEXT("keeper_walk"))  Set(-12.56f, -10.24f, .79f, -9.21f, -11.16f, .65f, 63);
        else if (Angle == TEXT("keeper_carry")) Set(-11.55f, -11.43f, 1.69f, -9.84f, -14.59f, 1.21f, 66);
        else if (Angle == TEXT("keeper_marker")) Set(-8.34f, -15.40f, 1.42f, -10.1f, -14.4f, 1.05f, 90);
        else if (Angle == TEXT("keeper_drop"))  Set(-8.50f, -16.57f, 2.60f, -9.93f, -14.60f, .95f, 80);
        else return false;
        return true;
    }
}
