#include "VigilBot.h"

#include "VigilArena.h"
#include "VigilCombat.h"
#include "VigilHour.h"
#include "VigilKeeper.h"
#include "VigilMonsters.h"

namespace VigilBot
{
namespace
{
    namespace Key = VigilButton;
    constexpr float QuarterTurn = UE_PI * .5f;
    constexpr int32 NoImpact = 100000;

    float Distance(float X, float Z) { return FMath::Sqrt(X * X + Z * Z); }
    float Gap(const FVigilBody& A, const FVigilBody& B) { return Distance(A.X - B.X, A.Z - B.Z); }
    float Bearing(const FVigilBody& A, const FVigilBody& B) { return FMath::Atan2(B.X - A.X, B.Z - A.Z); }
    float Side(const FVigilBody& P) { return (P.Id & 1) ? 1.f : -1.f; }

    bool Ready(const FVigilBody& P, int32 Tick, int32 Slot)
    {
        return P.Cooldowns[Slot] <= Tick && P.Fervour >= VigilCombat::Cost(P, Slot);
    }

    // Check both a firing line and the path of a step. The Empress can change
    // either during play, so the fixed arena alone is insufficient.
    bool Obstructed(const FVigilFrame& F, const FVigilBody& P, float X, float Z)
    {
        return VigilArena::Blocked(F, P.X, P.Z, X, Z);
    }

    // The arrow has width even when the reticle peeks past an arcade column.
    // Keep the heavy arrow (.24 m) or the offset crossbow bolt (.18 + .083 m)
    // clear of both permanent stone and newly fallen cover.
    bool BowLane(const FVigilFrame& F, float X, float Z, const FVigilBody& B)
    {
        const float Scale = .3f / FMath::Max(.01f, Distance(B.X-X, B.Z-Z));
        const float DX = (B.Z-Z) * Scale, DZ = (X-B.X) * Scale;
        return !VigilArena::Blocked(F, X, Z, B.X, B.Z)
            && !VigilArena::Blocked(F, X+DX, Z+DZ, B.X+DX, B.Z+DZ)
            && !VigilArena::Blocked(F, X-DX, Z-DZ, B.X-DX, B.Z-DZ);
    }

    float Exposure(const FVigilFrame& F, float X, float Z)
    {
        float Cost = 0;
        for (const FVigilField& Field : F.Fields)
        {
            if (Field.Kind == TEXT("burning_river") && Field.Start <= F.Tick + 36)
                Cost += FMath::Max(0.f, Field.R + 1.f - FMath::Abs(Z - Field.Z));
            if (Field.Kind == TEXT("fire"))
            {
                const FVigilBody* Source = F.Find(Field.By);
                if (!Source || !Source->IsHero())
                    Cost += FMath::Max(0.f, Field.R + .6f - Distance(X - Field.X, Z - Field.Z));
            }
        }
        return Cost;
    }

    void Move(const FVigilFrame& F, const FVigilBody& P, FVigilInput& C, float Direction, float LookAhead = 1.7f)
    {
        // Deterministic left/right preference keeps party members from all
        // steering around a pillar on the same side. Try a shorter step if boxed in.
        constexpr int32 Deviations[] = {0,1,-1,2,-2,3,-3,4,-4,5,-5,6};
        float Best = MAX_flt;
        for (float Step : {LookAhead, .65f})
        {
            for (int32 Turn : Deviations)
            {
                const float Yaw = Direction + Turn * (UE_PI / 6.f) * Side(P);
                const float DX = FMath::Sin(Yaw), DZ = FMath::Cos(Yaw);
                float X = P.X + DX * Step, Z = P.Z + DZ * Step;
                if (VigilArena::Place(F, X, Z, P.Radius) || Obstructed(F, P, X, Z)) continue;
                const float Midpoint = Exposure(F, (P.X + X) * .5f, (P.Z + Z) * .5f);
                const float Cost = FMath::Abs(Turn) + (Exposure(F, X, Z) + .6f * Midpoint) * 8.f;
                if (Cost >= Best) continue;
                C.Mx = DX;
                C.Mz = DZ;
                Best = Cost;
                if (Cost < 1.f) return;
            }
            if (Best < MAX_flt) return;
        }
    }

    bool SafeRush(const FVigilFrame& F, const FVigilBody& P, const FVigilBody& B, float Metres)
    {
        // Both the crossing and the landing point must be clear. Dashing
        // into a patch of oil for a single light foe is rarely worth it.
        const float Scale = Metres / FMath::Max(.1f, Gap(P, B));
        const float DX = (B.X - P.X) * Scale, DZ = (B.Z - P.Z) * Scale;
        float X = P.X + DX, Z = P.Z + DZ;
        return !VigilArena::Place(F, X, Z, P.Radius) && !Obstructed(F, P, X, Z) &&
            Exposure(F, X, Z) == 0 && Exposure(F, P.X + DX * .5f, P.Z + DZ * .5f) == 0;
    }

    struct FThreat
    {
        int32 Ticks = NoImpact;
        float Facing = 0, Escape = 0;
        bool Red = false;
        int32 Crest = NoImpact;
        float Course = 0, Shift = 0;

        void Consider(int32 Due, float Face, float Leave, bool bRed)
        {
            if (Due < 0 || Due > Ticks || (Due == Ticks && !bRed)) return;
            Ticks = Due;
            Facing = Face;
            Escape = Leave;
            Red = bRed;
        }
    };

    bool ClockSweep(FName Move)
    {
        return Move == TEXT("hour_sweep") || Move == TEXT("hour_return");
    }

    void ReadBlade(const FVigilFrame& F, const FVigilBody& P, const FVigilBody& B, FThreat& Danger)
    {
        const float R = P.Radius + VigilHour::BladeWidth;
        const float D = Gap(P, B);
        if (D > VigilHour::BladeOuter + R || D < VigilHour::BladeInner - R || Obstructed(F, P, B.X, B.Z)) return;
        const float Sign = B.Action == TEXT("hour_return") ? -1.f : 1.f;
        const float Angle = FMath::UnwindRadians(Bearing(B, P) - B.Yaw) * Sign;
        const float Pad = FMath::Asin(FMath::Min(1.f, R / D));
        const float Half = FMath::DegreesToRadians(.5f * VigilHour::SweepDegrees);
        if (FMath::Abs(Angle) > Half + Pad) return;
        const float Fraction = FMath::Clamp((Angle - Pad + Half) / (2.f * Half), 0.f, 1.f);
        const int32 First = FMath::CeilToInt(Fraction * (VigilHour::SweepTicks - 1));
        const int32 Due = B.ActionTick + B.Windup + First - F.Tick;
        const float Face = Bearing(P, B);
        Danger.Consider(Due, Face, Face + Sign * QuarterTurn, false);
    }

    // Read the fixed destination notch on the dial. While braking, leave
    // enough room on its far side for the last few steps to settle.
    bool TakeShade(const FVigilFrame& F, const FVigilBody& P, FVigilInput& C)
    {
        float Best = MAX_flt, Heading = 0, Remaining = 0;
        bool Safe = false, Inside = false;
        int32 Due = NoImpact;
        for (const auto& W : F.Warnings)
        {
            if (W.Move != TEXT("hour_noon") || F.Tick < W.Tick + 12 || F.Tick >= W.Lands) continue;
            Due = FMath::Min(Due, W.Lands - F.Tick);
            const float DX = P.X - W.X, DZ = P.Z - W.Z;
            Inside |= VigilHour::OnDial(DX, DZ);
            Safe |= VigilHour::Shadow(DX, DZ, W.Yaw);
            const float X = W.X + VigilHour::StandOffset * FMath::Sin(W.Yaw);
            const float Z = W.Z + VigilHour::StandOffset * FMath::Cos(W.Yaw);
            const float D = Distance(X - P.X, Z - P.Z);
            if (D > 5.f || Obstructed(F, P, X, Z)) continue;
            float Cost = D + Exposure(F, X, Z) * 10.f;
            for (const auto& Ally : F.Bodies)
                if (Ally.IsHero() && Ally.Id != P.Id && Ally.Live() && Distance(Ally.X - X, Ally.Z - Z) < 1.f)
                    Cost += 4.f;
            if (Cost >= Best) continue;
            Best = Cost; Heading = FMath::Atan2(X - P.X, Z - P.Z); Remaining = D;
        }
        if (Due == NoImpact || (!Inside && Best == MAX_flt)) return false;
        if (Safe && Exposure(F, P.X, P.Z) == 0.f && (Remaining < .52f || Due <= VigilHour::Hold + 8 ||
            Distance(P.Vx, P.Vz) < .45f)) return true;
        if (!Safe && Inside && Due <= 6)
        {
            C.Buttons = Key::Dodge;
            Move(F, P, C, Best == MAX_flt ? C.Aim + UE_PI : Heading, 3.f);
            return true;
        }
        if (Best == MAX_flt)
        {
            Move(F, P, C, C.Aim + UE_PI);
            return true;
        }
        if (Remaining > .18f)
        {
            Move(F, P, C, Heading, FMath::Min(1.5f, Remaining));
            const float Speed = FMath::Min(1.f, Remaining * 1.6f);
            C.Mx *= Speed; C.Mz *= Speed;
        }
        return true;
    }

    // Follow the published flame and the receiving lamps. The closest
    // eligible runner goes first, leaving the others to occupy the escort.
    bool CarryName(const FVigilFrame& F, const FVigilBody& P, FVigilInput& C)
    {
        const FVigilField* V = VigilKeeper::NameField(F);
        if (!V || P.bSuspended || F.Tick < V->Warn + 12) return false;
        const bool Carry = V->Kind == TEXT("carried_name");
        float X = V->X, Z = V->Z, Best = MAX_flt;
        if (Carry)
        {
            if (V->By != P.Id) return false;
            const int32 Mask = VigilKeeper::LockedLamps(F);
            for (int32 I = 0; I < 12; ++I)
            {
                if (!(Mask & (1 << I))) continue;
                const auto& L = VigilKeeper::Lamps[I];
                const float Cost = Distance(P.X - L.X, P.Z - L.Z) + 20.f * Exposure(F, L.X, L.Z)
                    + (Obstructed(F, P, L.X, L.Z) ? 8.f : 0.f);
                if (Cost < Best) { X = L.X; Z = L.Z; Best = Cost; }
            }
            if (Best == MAX_flt) return false;
        }
        else
        {
            int32 First = 0;
            for (const auto& H : F.Bodies)
            {
                if (!H.IsHero() || !H.Live() || H.bSuspended) continue;
                const float Cost = Distance(H.X - X, H.Z - Z) + (Obstructed(F, H, X, Z) ? 6.f : 0.f);
                if (Cost < Best || (Cost == Best && H.Id < First)) { First = H.Id; Best = Cost; }
            }
            if (First != P.Id) return false;
        }
        const float D = Distance(X - P.X, Z - P.Z);
        C.LockId = 0;
        if (D < .24f) return true;
        C.Aim = FMath::Atan2(X - P.X, Z - P.Z);
        Move(F, P, C, C.Aim, FMath::Min(D, 1.25f));
        return true;
    }

    void ReadSnuffer(const FVigilFrame& F, const FVigilBody& P, const FVigilBody& B, FThreat& Danger)
    {
        const float D = Gap(P, B);
        if (D > 3.75f + P.Radius || D < .26f || Obstructed(F, P, B.X, B.Z)) return;
        const float R = P.Radius + (D > 2.65f ? .24f : .06f);
        const float Pad = FMath::Asin(FMath::Min(1.f, R / D));
        const float Angle = FMath::UnwindRadians(Bearing(B, P) - B.Yaw - FMath::Asin(VigilKeeper::Offset / D));
        const float Half = FMath::DegreesToRadians(VigilKeeper::SweepSpan * .5f);
        if (FMath::Abs(Angle) > Half + Pad) return;
        const float U = FMath::Clamp((Angle - Pad + Half) / (2 * Half), 0.f, 1.f);
        const int32 Tick = FMath::CeilToInt(U * (VigilKeeper::SweepTicks - 1));
        Danger.Consider(B.ActionTick + B.Windup + Tick - F.Tick, Bearing(P, B), Bearing(P, B) + QuarterTurn, false);
    }

    bool IsWake(FName Move)
    {
        return Move == TEXT("sounder_port") || Move == TEXT("sounder_starboard") || Move == TEXT("sounder_breaker");
    }

    // Read the actual strip at the fighter's depth. A wake crosses fourteen
    // metres over eighty-four ticks and keeps its bearing if the pilot turns.
    void ReadWake(const FVigilFrame& F, const FVigilBody& P, FThreat& Danger,
        FName MoveId, float X, float Z, float Yaw, int32 Release)
    {
        const float U = FMath::Sin(Yaw), V = FMath::Cos(Yaw);
        const float Along = (P.X - X) * U + (P.Z - Z) * V;
        const float Across = (P.X - X) * V - (P.Z - Z) * U;
        const bool Red = MoveId == TEXT("sounder_breaker");
        const float Radius = Red ? 1.6f : 4.2f;
        if (Along < 0 || Along > 14 || FMath::Abs(Across) > Radius + .5f) return;
        const int32 Arrival = Release + FMath::Max(0, FMath::CeilToInt((Along - .15f) * 6.f) - 1);
        const int32 Due = Arrival - F.Tick;
        if (Due <= 0 || Due > Danger.Crest ||
            VigilArena::Blocked(F, X + Across * V, Z - Across * U, P.X, P.Z)) return;
        const float Port = MoveId == TEXT("sounder_starboard") ? -1.f : 1.f;
        const float Lane = Across * Port;
        const bool InPath = FMath::Abs(Across) <= Radius && (Red || Lane <= .3f || Lane >= 2.5f);
        const float Out = (Across < -.01f ? -1.f : Across > .01f ? 1.f : Side(P)) * (Radius + .5f);
        const float GapX = Port * 1.4f;
        const float Goal = Red || FMath::Abs(Out - Across) < FMath::Abs(GapX - Across) ? Out : GapX;
        Danger.Crest = Due;
        Danger.Shift = Goal - Across;
        Danger.Course = Yaw + (Danger.Shift < 0 ? -QuarterTurn : QuarterTurn);
        if (InPath) Danger.Consider(Due, FMath::Atan2(X - .85f * U - P.X, Z - .85f * V - P.Z), Danger.Course, Red);
    }

    void ReadScull(const FVigilFrame& F, const FVigilBody& P, const FVigilBody& B,
        FThreat& Danger, int32 Release, float Reach)
    {
        const float U = FMath::Sin(B.Yaw), V = FMath::Cos(B.Yaw);
        for (float Sign : {-1.f, 1.f})
        {
            const float X = B.X + .18f * U + Sign * .825f * V, Z = B.Z + .18f * V - Sign * .825f * U;
            const float DX = P.X - X, DZ = P.Z - Z;
            if (Distance(DX, DZ) > Reach || VigilArena::Blocked(F, X, Z, P.X, P.Z)) continue;
            const float Angle = FMath::Atan2(Sign * (DX * V - DZ * U), DX * U + DZ * V);
            const float Sweep = (Angle - FMath::DegreesToRadians(15.f)) / FMath::DegreesToRadians(135.f);
            if (Sweep < 0 || Sweep > 1) continue;
            const int32 Due = Release + FMath::Max(0, FMath::CeilToInt(Sweep * B.Active) - 1) - F.Tick;
            if (Due > 0) Danger.Consider(Due, Bearing(P, B), B.Yaw + (Sweep < .5f ? 0.f : UE_PI), false);
        }
    }

    // Arrival at this fighter can be well after the start of the active
    // window (the Warden's travelling sweep, a leap or a charging chariot).
    void ReadAttack(const FVigilBody& P, const FVigilBody* Source, FThreat& Danger,
        const FVigilWarning& W, int32 Tick, const VigilMonsters::FMove* MoveSpec)
    {
        if (W.Move == TEXT("burning_river")) return;
        // Leave enough time to recover before an archer's shot arrives.
        // Once launched, the visible projectile replaces this prediction.
        const bool Bolt = W.Move == TEXT("bolt_1") || W.Move == TEXT("pinning_roll");
        const bool Script = W.Move == TEXT("glyph_1");
        const bool Projectile = Bolt || Script || W.Move == TEXT("arrow") || W.Move == TEXT("shot_1") || W.Move == TEXT("ember_1");
        if (Projectile && Tick >= W.Lands) return;
        const float DX = P.X - W.X, DZ = P.Z - W.Z;
        const float Face = FMath::Atan2(-DX, -DZ);
        const float R = P.Radius + .15f;
        int32 Due = W.Lands - Tick;
        float Escape = Face + UE_PI;
        if (W.Shape == TEXT("line"))
        {
            const float Along = DX * FMath::Sin(W.Yaw) + DZ * FMath::Cos(W.Yaw);
            const float Across = DX * FMath::Cos(W.Yaw) - DZ * FMath::Sin(W.Yaw);
            if (Along < -R || Along > W.Length + R || FMath::Abs(Across) > R + W.Width * .5f) return;
            Escape = W.Yaw + QuarterTurn * (Across < -.01f ? -1.f : Across > .01f ? 1.f : Side(P));
            if (Projectile)
            {
                const float Speed = Bolt ? 27.f : Script ? 18.f : W.Move == TEXT("arrow") ? 19.f : W.Move == TEXT("shot_1") ? 21.f : 16.f;
                const float Muzzle = Bolt ? .90f : Script ? .62f : .5f;
                const float Roll = W.Move == TEXT("pinning_roll") && MoveSpec ? FMath::Max(0.f, W.Length - MoveSpec->Reach) : 0.f;
                Due += FMath::Max(0, FMath::CeilToInt((Along - R - Muzzle - Roll) * Vigil::Rate / Speed));
            }
            else if (Source && MoveSpec && MoveSpec->Dash > 0 && Tick < W.Lands)
            {
                const float Fraction = (Along - MoveSpec->Reach - R) / MoveSpec->Dash;
                Due += FMath::Max(0, FMath::CeilToInt(Fraction * Source->Active) - 1);
            }
        }
        else
        {
            if (Distance(DX, DZ) > W.Radius + R) return;
            if (W.Shape == TEXT("arc") && W.Angle > 0)
            {
                const float Span = FMath::DegreesToRadians(W.Angle);
                const float Angle = FMath::UnwindRadians(FMath::Atan2(DX, DZ) - W.Yaw);
                if (FMath::Abs(Angle) > Span * .5f + .14f) return;
                if (MoveSpec && MoveSpec->Travel && Source)
                    Due += FMath::Max(0, FMath::FloorToInt((.5f + MoveSpec->Travel * Angle / Span) * Source->Active));
                // Leave across the nearer edge of a sustained cone. A
                // fixed strafing side can roll straight through Wildfire.
                if (W.Red && Span <= UE_PI)
                    Escape = W.Yaw + (Angle < -.01f ? -1.f : Angle > .01f ? 1.f : Side(P)) * (QuarterTurn + .5f * Span);
                else Escape = Face + Side(P) * QuarterTurn;
            }
        }
        Danger.Consider(Due, Face, Escape, W.Red);
    }

    const VigilMonsters::FMove* Attack(const FVigilBody& B)
    {
        const auto Moves = B.Kind == TEXT("echo") ? VigilMonsters::Reflection(B.EchoOf, B.Build.WeaponSet) : VigilMonsters::Find(B.Kind).Moves;
        for (const auto& M : Moves) if (M.Id == B.Action) return &M;
        return nullptr;
    }

    FThreat Threats(const FVigilFrame& F, const FVigilBody& P)
    {
        FThreat Danger;
        for (const FVigilWarning& W : F.Warnings)
        {
            const FVigilBody* B = F.Find(W.By);
            if (B && (!B->Live() || B->IsHero())) continue;
            if (W.Move == TEXT("hour_noon")) continue;
            if (B && W.Move == TEXT("keeper_sweep"))
            {
                ReadSnuffer(F, P, *B, Danger);
                continue;
            }
            if (B && W.Move == TEXT("keeper_oil"))
            {
                if (Distance(P.X - W.X, P.Z - W.Z) <= W.Radius)
                    Danger.Consider(W.Lands - F.Tick, Bearing(P, *B), FMath::Atan2(P.X - W.X, P.Z - W.Z), false);
                continue;
            }
            if (B && ClockSweep(W.Move))
            {
                ReadBlade(F, P, *B, Danger);
                continue;
            }
            if (IsWake(W.Move))
            {
                // The broad and narrow warnings are offset from the same
                // planted axis. Recover that axis from either visible strip.
                const float Offset = W.Red ? 0.f : (W.Move == TEXT("sounder_port") ? 1.f : -1.f) *
                    (W.Width > 3.f ? -1.95f : 3.35f);
                ReadWake(F, P, Danger, W.Move, W.X - FMath::Cos(W.Yaw) * Offset,
                    W.Z + FMath::Sin(W.Yaw) * Offset, W.Yaw, W.Lands);
                continue;
            }
            if (B && W.Move == TEXT("sounder_scull"))
            {
                ReadScull(F, P, *B, Danger, W.Lands, W.Radius);
                continue;
            }
            if (W.Move == TEXT("wildfire") && F.Tick >= W.Lands) continue;
            ReadAttack(P, B, Danger, W, F.Tick, B && W.Move == B->Action ? Attack(*B) : nullptr);
        }
        for (const auto& Field : F.Fields)
        {
            if (!IsWake(Field.Kind) || F.Tick < Field.Start || F.Tick >= Field.Until) continue;
            const auto* B = F.Find(Field.By);
            if (!B || !B->Live()) continue;
            ReadWake(F, P, Danger, Field.Kind, Field.X, Field.Z,
                FMath::Atan2(Field.Tx - Field.X, Field.Tz - Field.Z), Field.Start);
        }
        // Telegraphs can disappear at first contact. Keep following the
        // visible weapon, including late contact at the far side of an arc.
        for (const FVigilBody& B : F.Bodies)
        {
            if (!B.Live() || B.IsHero() || !B.Active) continue;
            const int32 Age = F.Tick - B.ActionTick - B.Windup;
            if (Age < 0 || Age >= B.Active) continue;
            const auto* M = Attack(B);
            if (!M) continue;
            if (M->Id == TEXT("hour_noon")) continue;
            if (M->Id == TEXT("keeper_tamp")) continue;
            if (M->Id == TEXT("keeper_sweep"))
            {
                ReadSnuffer(F, P, B, Danger);
                continue;
            }
            if (ClockSweep(M->Id))
            {
                ReadBlade(F, P, B, Danger);
                continue;
            }
            if (M->Id == TEXT("sounder_scull"))
            {
                ReadScull(F, P, B, Danger, B.ActionTick + B.Windup, M->Reach);
                continue;
            }
            const bool Persistent = M->bRed && (M->Shape == TEXT("arc") ||
                (M->Shape == TEXT("ring") && M->Id != TEXT("rain") && M->Id != TEXT("raise_dome") && M->Id != TEXT("column") && M->Id != TEXT("illuminate")));
            if (!M->Travel && !M->Dash && !Persistent) continue;
            FVigilWarning W;
            W.X = B.X; W.Z = B.Z; W.Yaw = B.Yaw; W.Move = B.Action;
            // His planted mallet travels from -105 to +15 degrees.
            if (M->Id == TEXT("foundry_sweep")) W.Yaw -= UE_PI * .25f;
            W.Lands = B.ActionTick + B.Windup; W.Red = M->bRed; W.Shape = M->Shape;
            W.Angle = W.Width = M->Span; W.Length = W.Radius = M->Reach;
            if (Persistent && !M->Travel) W.Lands = F.Tick;
            if (M->Id == TEXT("wildfire"))
            {
                // The current snapshot already contains this tick's pulse.
                // Strafe between pulses, then dodge the next one if needed.
                const int32 Next = (Age / 12 + 1) * 12;
                if (Next >= B.Active) continue;
                W.Lands = F.Tick + Next - Age;
                if (B.Build.Talents.Contains(TEXT("sun_fountain"))) W.Angle = 64.f;
            }
            if (M->Dash > 0)
            {
                W.Length += M->Dash * (B.Active - Age) / B.Active;
                const float D = Gap(P, B) - P.Radius - M->Reach;
                W.Lands = F.Tick + FMath::Max(0, FMath::CeilToInt(D * B.Active / M->Dash) - 1);
            }
            ReadAttack(P, &B, Danger, W, F.Tick, M->Travel ? M : nullptr);
        }
        for (const FVigilShot& Shot : F.Shots)
        {
            if (Shot.Friendly) continue;
            const float DX = P.X - Shot.X, DZ = P.Z - Shot.Z;
            const float Speed = Distance(Shot.Vx, Shot.Vz);
            if (Speed < .01f) continue;
            const float Along = (DX * Shot.Vx + DZ * Shot.Vz) / Speed;
            const float Miss = (DX * Shot.Vz - DZ * Shot.Vx) / Speed;
            const float R = P.Radius + .35f;
            if (Along < 0 || FMath::Abs(Miss) > R) continue;
            const float Arrival = Along - FMath::Sqrt(FMath::Max(0.f, R * R - Miss * Miss));
            const float Face = FMath::Atan2(-DX, -DZ);
            Danger.Consider(FMath::Max(0, FMath::CeilToInt(Arrival * Vigil::Rate / Speed)),
                Face, Face + Side(P) * QuarterTurn, false);
        }
        return Danger;
    }

    struct FSituation
    {
        const FVigilBody* Target = nullptr;
        const FVigilBody* Down = nullptr;
        const FVigilBody* Wounded = nullptr;
        float Nearest = MAX_flt;
        int32 Close = 0, Party = 0;
        int32 Cluster = 0;
        int32 Primed = 0;
        bool Blocked = false, NeedsBell = false;
    };

    FSituation Observe(const FVigilFrame& F, const FVigilBody& P, bool bCommitted)
    {
        FSituation View;
        float Best = MAX_flt, Rescue = MAX_flt;
        const int32 Lock = P.Input.LockId ? P.Input.LockId : (P.Id == F.LocalId ? F.LockId : 0);
        for (const FVigilBody& B : F.Bodies)
        {
            const float D = Gap(P, B);
            if (B.IsHero())
            {
                if (B.Out || B.RungOut) continue;
                ++View.Party;
                if (D <= 3.8f && (B.DownUntil || (B.Live() && B.Hp < .73f * B.MaxHp))) View.NeedsBell = true;
                if (B.DownUntil && !B.Out && !B.RungOut && B.Id != P.Id)
                {
                    const float Urgency = D + .002f * (B.DownUntil - F.Tick) - 4 * B.ReviveProgress;
                    if (Urgency < Rescue) { Rescue = Urgency; View.Down = &B; }
                }
                if (B.Live() && D < 18 && B.Shield <= 0 && B.Hp < .73f * B.MaxHp
                    && (!View.Wounded || B.Hp * View.Wounded->MaxHp < View.Wounded->Hp * B.MaxHp)
                    && !Obstructed(F, P, B.X, B.Z)) View.Wounded = &B;
                continue;
            }
            if (!B.Live() || B.Action == TEXT("executed")) continue;
            const bool bRising = B.Action == TEXT("spawn");
            if (!bRising)
            {
                View.Nearest = FMath::Min(View.Nearest, D);
                if (D <= 5.f) ++View.Close;
                if (D < 12 && (B.Conditions & (VigilCondition::Soaked | VigilCondition::Burning))) ++View.Primed;
            }
            const bool bBlocked = Obstructed(F, P, B.X, B.Z);
            float Score = D + (bRising ? 12.f : 0.f) + (bBlocked ? 16.f : 0.f);
            if (B.Kind == TEXT("lamp_moth")) Score -= 2.5f;
            if (B.Kind == TEXT("echo"))
            {
                // Coordinate on an exposed reflection. Cutting the number
                // of overlapping ultimates matters more than spreading damage.
                Score -= 6.f * (1.f - B.Hp / FMath::Max(B.MaxHp, 1.f));
                if (B.EchoOf == TEXT("alchemist")) Score -= 4.f;
            }
            if (B.Kind == TEXT("porphyry_empress") && B.Variant != 0) Score += 30.f;
            if (B.Action == TEXT("staggered") && D < 4) Score -= 3.f;
            if (B.Id == Lock) Score -= bCommitted ? 100.f : .65f;
            if (Score < Best) { Best = Score; View.Target = &B; View.Blocked = bBlocked; }
        }
        if (View.Target)
        {
            for (const FVigilBody& B : F.Bodies)
                if (!B.IsHero() && B.Live() && Gap(B, *View.Target) <= 3.5f) ++View.Cluster;
        }
        return View;
    }

    // Leave one player on the rescue. A nearby ally who's already holding
    // interact keeps the job even if someone else runs past them.
    bool Rescue(const FVigilFrame& F, const FVigilBody& P, const FSituation& View, FVigilInput& C)
    {
        if (!View.Down) return false;
        const FVigilBody& Ally = *View.Down;
        const float D = Gap(P, Ally);
        const bool bBell = P.Kind == TEXT("melodos") && Ready(P, F.Tick, 1);
        if (P.Action != TEXT("revive"))
        {
            for (const FVigilBody& B : F.Bodies)
            {
                if (!B.IsHero() || !B.Live() || B.Id == P.Id) continue;
                const float Other = Gap(B, Ally);
                if (Other <= 2 && (B.Action == TEXT("revive") || (B.Input.Buttons & Key::Interact))) return false;
                if (bBell || D < 2.f) continue;
                const float Approach = B.Vx * (Ally.X - B.X) + B.Vz * (Ally.Z - B.Z);
                if ((Approach > 0 || (B.Input.Buttons & Key::Interact)) &&
                    (Other < D - .05f || (FMath::Abs(Other - D) <= .05f && B.Id < P.Id))) return false;
            }
        }
        if (bBell && D < 3.5f && View.Nearest < 7 && P.Action != TEXT("revive"))
        {
            C.Buttons = Key::SkillE;
            return true;
        }
        if (D > 2 && View.Nearest < 2.2f && Ally.DownUntil - F.Tick > 300) return false;
        C.Aim = Bearing(P, Ally);
        C.LockId = 0;
        if (D <= 1.9f || (D <= 2 && P.Action == TEXT("revive"))) C.Buttons = Key::Interact;
        else
        {
            Move(F, P, C, C.Aim);
            if (D > 5 && P.Stamina > 48) C.Buttons = Key::Sprint;
        }
        return true;
    }

    int32 Skill(const FVigilFrame& F, const FVigilBody& P, const FSituation& V, float D, int32 Threat, FVigilInput& C)
    {
        const FVigilBody& B = *V.Target;
        const bool Q = Ready(P, F.Tick, 0), E = Ready(P, F.Tick, 1), R = Ready(P, F.Tick, 2);
        const bool Heavy = B.IsBoss() || B.MaxHp >= 130;
        const bool Group = B.IsBoss() || V.Cluster >= 2;
        // When close to an ultimate, save the remaining fervour unless a
        // defensive cast or finishing blow is more valuable right now.
        const bool Caster = P.Kind == TEXT("alchemist") || P.Kind == TEXT("kandelaptes");
        const bool Saving = P.Fervour >= (Caster && B.IsBoss() ? 32 : 53) && P.Cooldowns[2] <= F.Tick + 120 && Group;
        if (P.Kind == TEXT("martim"))
        {
            if (R && D < 5.3f && (V.Close >= 2 || Heavy || P.Hp < .5f * P.MaxHp)) return Key::SkillR;
            if (E && D < 6 && (V.Close >= 3 || (V.Wounded && Heavy)) && !Saving) return Key::SkillE;
            const bool Pick = P.Build.WeaponSet == TEXT("mattock");
            if (Q && D > (Pick ? 2.f : 3.f) && D < (Pick ? 4.4f : 6.6f) && !Saving &&
                SafeRush(F, P, B, Pick ? 3.5f : 6.5f)) return Key::SkillQ;
        }
        else if (P.Kind == TEXT("toxotes"))
        {
            if (R && D < 19 && Group) return Key::SkillR;
            if (Q && (V.Nearest < 4.2f || (P.Build.WeaponSet == TEXT("crossbow") && !Heavy &&
                V.Nearest < 6.5f && P.Stamina < 40))) return Key::SkillQ;
            if (E && Heavy && D < 24 && !(B.Conditions & VigilCondition::Marked) && !Saving) return Key::SkillE;
        }
        else if (P.Kind == TEXT("kandelaptes"))
        {
            if (R && (V.Close >= 2 || (Heavy && D < 8) || (V.Wounded && V.Nearest < 6))) return Key::SkillR;
            if (E && V.Wounded)
            {
                C.LockId = V.Wounded->Id;
                if (V.Wounded->Id != P.Id) C.Aim = Bearing(P, *V.Wounded);
                return Key::SkillE;
            }
            if (Q && !Saving && D < 11.8f && (P.Build.WeaponSet == TEXT("codex") || !(B.Conditions & VigilCondition::Oiled)))
                return Key::SkillQ;
        }
        else if (P.Kind == TEXT("varangian"))
        {
            if (R && Group && D < 9) return Key::SkillR;
            if (E && D < 5 && (Heavy || V.Close >= 2 || V.Wounded) && !Saving) return Key::SkillE;
            if (Q && D > 2.3f && D < 5 && !Saving && SafeRush(F, P, B, 4.f)) return Key::SkillQ;
        }
        else if (P.Kind == TEXT("spatharios"))
        {
            if (R && D < 3.1f && (Group || Heavy)) return Key::SkillR;
            if (E && D < 3.2f && Threat >= 7 && Threat <= 25) return Key::SkillE;
            if (Q && D > 2 && D < 5.2f && !Saving && SafeRush(F, P, B, 4.f)) return Key::SkillQ;
        }
        else if (P.Kind == TEXT("melodos"))
        {
            // Keep Vespers available for a rescue or a wounded teammate.
            if (V.Party > 1 && P.Cooldowns[1] <= F.Tick + 300 &&
                P.Fervour < VigilCombat::Cost(P, 1) + VigilCombat::Cost(P, 0)) return 0;
            if (R && D < 5.2f && (V.Close >= 2 || Heavy)) return Key::SkillR;
            if (Q && D < 7 && !Saving) return Key::SkillQ;
        }
        else if (P.Kind == TEXT("alchemist"))
        {
            if (R && Group && D < 8) return Key::SkillR;
            if (E && V.Primed && !Saving) return Key::SkillE;
            if (Q && D < 7 && !Saving && !(B.Conditions & VigilCondition::Soaked)) return Key::SkillQ;
        }
        return 0;
    }
}

FVigilInput Command(const FVigilFrame& Frame, int32 Id)
{
    FVigilInput C;
    const FVigilBody* Player = Frame.Find(Id);
    if (!Player || !Player->IsHero()) return C;
    const FVigilBody& P = *Player;
    C.Seq = FMath::Max(Frame.Tick, P.LastSeq) + 1;
    C.Aim = P.Yaw;
    if (!P.Live() || !Frame.Fighting() || Frame.Paused) return C;

    const bool Bow = P.Kind == TEXT("toxotes");
    const bool Crossbow = Bow && P.Build.WeaponSet == TEXT("crossbow");
    const bool Pick = P.Kind == TEXT("martim") && P.Build.WeaponSet == TEXT("mattock");
    const bool Staff = P.Kind == TEXT("kandelaptes");
    const bool Siphon = P.Kind == TEXT("alchemist");
    // Let automation practise the two responses and walk back after a roll.
    if (Frame.Defence && Frame.Practice == TEXT("practice_post") && Frame.Bodies.Num() == 2)
    {
        const auto& Post = Frame.Bodies[1];
        C.LockId = Post.Id;
        C.Aim = Bearing(P, Post);
        if (Gap(P, Post) > 1.8f) Move(Frame, P, C, C.Aim);
        const bool Sweep = Post.Action == TEXT("post_sweep");
        const int32 Due = Post.ActionTick + Post.Windup - Frame.Tick;
        if (Sweep && !Bow && !Siphon)
        {
            if (Due <= 3 && Due > -Post.Active) C.Buttons = Key::Guard;
        }
        else if ((Sweep || Post.Action == TEXT("post_overhead")) && Due > 0 && Due <= 6 && P.Action != TEXT("dodge"))
        {
            C.Buttons = Key::Dodge;
            Move(Frame, P, C, C.Aim + QuarterTurn, 3.8f);
        }
        return C;
    }
    const bool Ranged = Bow || Staff || Siphon;
    const bool Charging = P.Action == TEXT("charge");
    const int32 Age = Frame.Tick - P.ActionTick;
    const bool Committed = Charging || (P.Active > 0 && Age < P.Windup);
    const bool Free = Frame.Tick >= P.FrozenUntil && Age >= P.Duration();
    const FSituation V = Observe(Frame, P, Committed);
    const FThreat Danger = Threats(Frame, P);
    if (Frame.Keeper && Danger.Ticks > 5 && CarryName(Frame, P, C)) return C;

    if (V.Target)
    {
        C.LockId = V.Target->Id;
        C.Aim = Bearing(P, *V.Target);
    }

    // Commit to a side of the planted kick. Avoid returning to the rear arc
    // the instant the first warning is clear.
    const bool Chariot = V.Target && V.Target->Kind == TEXT("quadriga") && !Ranged;
    if (Chariot && V.Target->Action == TEXT("kick") && !Committed && Free && Danger.Ticks > 8 && Danger.Ticks < 41)
    {
        C.Aim = Bearing(P, *V.Target);
        C.LockId = 0;
        const float Relative = FMath::UnwindRadians(Bearing(*V.Target, P) - V.Target->Yaw);
        Move(Frame, P, C, C.Aim + (Relative < 0 ? -1.f : 1.f) * (QuarterTurn - .28f), 1.6f);
        return C;
    }

    if (Frame.Hour && TakeShade(Frame, P, C)) return C;
    // Lock the release through wind-up. A dodge can still cut recovery
    // short; the combat module decides whether a cancel is actually legal.
    if (Danger.Ticks <= 5 && !(P.Conditions & VigilCondition::Invulnerable))
    {
        const bool Evade = Danger.Red || Bow || Siphon || Charging || !Free;
        if (Evade)
        {
            C.Buttons = Key::Dodge;
            Move(Frame, P, C, Danger.Escape, 3.8f);
        }
        else
        {
            C.LockId = 0;
            C.Aim = Danger.Facing;
            C.Buttons = Key::Guard;
        }
        return C;
    }
    // Walk into the opening and brake before the far edge. A second
    // telegraph can already be visible while the first wake is crossing.
    if (Danger.Crest <= 46 && Danger.Crest <= Danger.Ticks && !Committed && Free && P.Action != TEXT("revive"))
    {
        const float Shift = FMath::Abs(Danger.Shift);
        if (Shift > .24f)
        {
            Move(Frame, P, C, Danger.Course, FMath::Min(1.5f, Shift));
            const float Speed = FMath::Min(1.f, Shift * 1.25f);
            C.Mx *= Speed; C.Mz *= Speed;
        }
        return C;
    }
    if (Danger.Red && Danger.Ticks < 46 && !Committed && Free)
    {
        Move(Frame, P, C, Danger.Escape, 2.5f);
        if (P.Stamina > 55) C.Buttons = Key::Sprint;
        return C;
    }
    // Do not start a flask, a rescue or a cast while standing in fire.
    const bool InFire = Exposure(Frame, P.X, P.Z) > 0;
    if (InFire && Free && !Committed && P.Action != TEXT("revive"))
    {
        Move(Frame, P, C, Danger.Red ? Danger.Escape : C.Aim + Side(P) * QuarterTurn);
        if (P.Stamina > 55) C.Buttons = Key::Sprint;
        return C;
    }
    // Vespers is centred on its caster. A more badly wounded ally across
    // the nave must not hide someone standing inside the healing circle.
    if (P.Kind == TEXT("melodos") && V.NeedsBell && !Committed && Free && P.Action != TEXT("revive") &&
        Ready(P, Frame.Tick, 1) && Danger.Ticks > 25)
    {
        C.Buttons = Key::SkillE;
        return C;
    }
    if (!Committed && (Free || P.Action == TEXT("revive")) && Rescue(Frame, P, V, C)) return C;
    if (Free && !Charging && P.Flasks > 0 && P.Hp < .56f * P.MaxHp &&
        (Frame.Phase == TEXT("breath") || (Danger.Ticks > 63 && (V.Nearest > 4 || P.Hp < .23f * P.MaxHp))))
    {
        C.Buttons = Key::Flask;
        return C;
    }
    if (!V.Target) return C;

    const FVigilBody& B = *V.Target;
    const float D = Gap(P, B);
    const float Reach = Pick ? 2.f : P.Kind == TEXT("martim") ? 2.7f : P.Kind == TEXT("varangian") ? 2.05f :
        P.Kind == TEXT("spatharios") ? 1.65f : 1.55f;
    const bool Staggered = B.Action == TEXT("staggered");
    const bool Execute = Staggered && D < 2.4f;
    const bool Rising = B.Action == TEXT("spawn");
    const float MaxRange = Crossbow ? 25.f : Bow ? 22.f : Staff ? 17.f : 7.8f;
    if (!Committed && (V.Blocked || (Bow && !Execute && D <= MaxRange && !BowLane(Frame, P.X, P.Z, B))))
    {
        // Step around the obstruction before firing again.
        const float Inward = FMath::Atan2(-P.X, -P.Z);
        const float Turn = FMath::UnwindRadians(Inward - C.Aim);
        Move(Frame, P, C, C.Aim + (Turn < 0 ? -1.f : 1.f) * 1.22f, 2.3f);
        return C;
    }

    if (Danger.Red && Danger.Ticks < 46)
        Move(Frame, P, C, Danger.Escape, 2.5f);
    else if (Ranged && !Execute)
    {
        const float Range = Bow ? 10.5f : Staff ? 8.f : 5.8f;
        const float Offset = FMath::Clamp((Range - D) * .42f, -QuarterTurn, 1.23f);
        Move(Frame, P, C, C.Aim + Side(P) * (QuarterTurn + Offset), 2.8f);
        // During a draw the orbit can close the firing lane again. Plant
        // the feet when a short continuation would lose that opening.
        if (Bow && (Committed || (Free && !Rising && D <= MaxRange && P.Stamina >= 32)) && !InFire &&
            !BowLane(Frame, P.X + C.Mx * 1.5f, P.Z + C.Mz * 1.5f, B))
            C.Mx = C.Mz = 0.f;
    }
    else if (D > Reach + B.Radius * .65f || InFire)
        Move(Frame, P, C, InFire ? C.Aim + Side(P) * QuarterTurn : C.Aim);
    else if (Danger.Ticks < 25 && !Charging)
        Move(Frame, P, C, C.Aim + Side(P) * QuarterTurn);

    // Keep circling a visible Furnace or charge after crossing its first
    // boundary. The head can turn after the initial step out of the warning.
    if (Chariot && !Committed && Free && Danger.Ticks > 10 &&
        (B.Action == TEXT("furnace") || B.Action == TEXT("chariot_charge")) && Frame.Tick - B.ActionTick < B.Windup + B.Active)
    {
        const float Relative = FMath::UnwindRadians(Bearing(B, P) - B.Yaw);
        Move(Frame, P, C, C.Aim + (Relative < 0 ? 1.f : -1.f) * (QuarterTurn - .16f), 2.2f);
        if (P.Stamina > 60) C.Buttons = Key::Sprint;
        return C;
    }
    if (Charging)
    {
        // Releasing HeavyHold is the strike. A short release claims a nearby
        // stagger before it expires; distant shots and clear lanes get a full draw.
        // A held attack can be dodged out of immediately. Releasing into
        // an incoming blow would lock us in the swing until its cancel point.
        if (Danger.Ticks <= 29 || (P.Charge < .999f && !Execute && Age < 57)) C.Buttons = Key::HeavyHold;
        else if (Bow) C.Buttons = Key::Guard;
        return C;
    }
    // Aim is read when the projectile leaves the weapon. Hold it across
    // windup without sending a second light-attack press.
    if (Committed && (Bow || Siphon) && (P.Input.Buttons & Key::Guard)) C.Buttons = Key::Guard;
    if (!Free || Rising) return C;
    if (Execute && P.Stamina >= 28 && Danger.Ticks > 28)
    {
        C.Buttons = Key::HeavyHold;
        return C;
    }
    if (Danger.Ticks > 42 || (P.Kind == TEXT("spatharios") && !Danger.Red && Danger.Ticks >= 7 && Danger.Ticks <= 25))
    {
        C.Buttons = Skill(Frame, P, V, D, Danger.Ticks, C);
        if (C.Buttons) return C;
    }

    const int32 Commit = Pick ? 36 : Crossbow ? 34 : P.Kind == TEXT("varangian") ? 38 : P.Kind == TEXT("spatharios") ? 19 : 27;
    if (Danger.Ticks <= Commit || (InFire && !Ranged) || (Danger.Red && Danger.Ticks < 46)) return C;
    const bool Armoured = B.Kind == TEXT("bronze_sentinel") || B.Kind == TEXT("marble_mourner");
    const bool Power = Staggered || B.Action == TEXT("anchor") || Armoured ||
        (Ranged && D > 5 && (B.Hp >= 65 || (V.Cluster >= 2 && !Bow))) ||
        (!Ranged && B.IsBoss() && B.Action != TEXT("locomotion") && Danger.Ticks > 62) ||
        (Siphon && D > MaxRange && D < 13);
    // The axe's short step needs room for a Sentinel to back away during
    // the draw. Charging from the tip can miss on every stomp cycle.
    const float HeavyReach = Reach + B.Radius + (P.Kind == TEXT("varangian") ? 0.f : .4f);
    if (Power && (!Chariot || Staggered) && D < (Ranged ? (Siphon ? 14.f : MaxRange) : HeavyReach)
        && P.Stamina >= 35 && (P.Combo == 0 || Staggered) && Danger.Ticks > 43)
    {
        C.Buttons = Key::HeavyHold;
        return C;
    }
    if (D > (Ranged ? MaxRange : Reach + B.Radius + .1f))
    {
        if (!Ranged && D > 7 && P.Stamina > .65f * P.MaxStamina) C.Buttons = Key::Sprint;
        return C;
    }
    if (P.Stamina < (Ranged ? 15.f : 18.f) + (Bow || Siphon ? 17.f : 0.f))
    {
        if (!Ranged) Move(Frame, P, C, C.Aim + Side(P) * 2.05f);
        return C;
    }
    C.Buttons = Key::Light;
    if ((Ranged && D < 1.85f) || (Bow && D >= 7) || (Siphon && D >= 5)) C.Buttons |= Key::Guard;
    return C;
}
}
