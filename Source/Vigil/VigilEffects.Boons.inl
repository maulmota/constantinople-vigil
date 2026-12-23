namespace VigilFX
{
    static bool BrineSelected(const FVigilBody& B)
    {
        return B.Combat.bBrine && B.Boons.Contains(TEXT("two_tanks")) &&
            (B.Kind == TEXT("alchemist") || (B.Kind == TEXT("echo") && B.EchoOf == TEXT("alchemist")));
    }

    // A clear high-pressure core and two twisting skins use the exact
    // nozzle and host projectile. At close range the stream collapses to a
    // single bead, without a second fake projectile crossing the victim.
    void FShow::BrineJet(const V& From, const V& To, float Power, int32 Seed)
    {
        const V Delta = To - From;
        const float Length = float(Delta.Size());
        const float Force = .76f + .36f * Sat(Power);
        const V Axis = Unit(Delta, East);
        const V Y = Unit(V::CrossProduct(Axis, Up), Right);
        const V Z = Unit(V::CrossProduct(Y, Axis), Up);
        const float Phase = Seed * Turn + Time * 15.4f;
        const float Visibility = WarningAt(To, 18) ? .43f : 1.f;
        if (Length > .5f)
        {
            const int32 Steps = FMath::Clamp(FMath::CeilToInt(Length / 22.f), 4, 38);
            for (int32 I : {-1, 1})
            {
                V Old = From, Width = Y;
                float Last = 0;
                for (int32 J = 1; J <= Steps; ++J)
                {
                    const float U = J / float(Steps);
                    const float Winding = Phase + U * Length * .019f;
                    const V Roll = Rotate(Y, Z, Winding) * I;
                    const float Size = FMath::Min(1.f, Length / 71.f) * Force;
                    const float Belly = 4 * U * (1 - U);
                    const float Spread = Size * (1.2f + U * 7.6f) * Belly;
                    const V At = Along(From, To, U) + Roll * Spread - Up * (Belly * Size * 3.2f);
                    const float Exposure = WarningAt(At, 19) ? .36f : .21f + .79f * ClearView(At, 14, true);
                    const V Normal = Unit(V::CrossProduct(Axis, Roll), Up);
                    const V Rim = Normal * (Size * (3.1f + 9 * U + 1.5f * Sin(Phase + U * 16)));
                    WetSheet(Old, At, Width, Rim, Last, Exposure, I > 0 ? 0x23a5ba : 0x9adadf, 1.21f);
                    Beam(Hot(I > 0 ? Moon : Mint, 1.61f, Stroke), Old, At, 3.6f, 5.1f, Last, Exposure);
                    if (U > .49f && Chance(2.3f * Exposure))
                        Emit(EFragment::Splash, At, Axis * 128 + Roll * 111 + Up * 103, Moon, 1.61f, .34f, 917);
                    Old = At; Last = Exposure; Width = Rim;
                }
            }
        }
        Shine(To, 23 * Force, Moon, .74f * Visibility);
        Lamp(To, 0x6ad6ea, 1.64f * Force, 142);
    }

    // Visible signatures belong to joints of the equipped weapon. The
    // bottle action replaces it entirely and returns before this pass.
    void FShow::Signature(const FVigilBody& B, FTrack& T, const V& Base, const V& Tip)
    {
        const FName Kind = B.IsHero() ? B.Kind : B.EchoOf;
        const V F = Direction(B.Yaw), X = Side(F);
        if (Kind == TEXT("alchemist") && B.Boons.Contains(TEXT("two_tanks")))
        {
            const bool Brine = BrineSelected(B);
            const Tint Fluid = Brine ? Mint : Honey;
            const float Turned = Sat(1 - (Time - T.TankAt) / .39f);
            V Valve = V::ZeroVector;
            if (Actors && Actors->Socket(B.Id, Brine ? TEXT("tankBrine") : TEXT("tankFire"), Valve) && !Valve.ContainsNaN())
            {
                Shine(Valve, 11 + 9 * Turned, Fluid, .49f + 1.78f * Turned);
                if (Turned > 0)
                {
                    const V Bend = Along(Valve, Tip, .47f) + Up * 6;
                    const V Surge = Along(Along(Valve, Bend, 1 - Turned), Along(Bend, Tip, 1 - Turned), 1 - Turned);
                    Shine(Surge, 14, Fluid, 1.78f * Sin(UE_PI * Turned));
                    Lamp(Valve + Up * 11, Fluid, Turned * 1.13f, 84);
                }
            }
        }
        if (Kind == TEXT("kandelaptes") && B.Boons.Contains(TEXT("spare_oil")))
        {
            // Two hanging drops under the wick or the outer page corners.
            // Refill only the next empty slot in the sequential queue.
            const bool Codex = B.Build.WeaponSet == TEXT("codex");
            const V Shaft = Unit(Tip - Base, Up);
            for (int32 I = 0; I < 2; ++I)
            {
                const int32 S = I ? 1 : -1;
                const V Rest = Codex ? Socket(B.Id, I ? TEXT("pageR") : TEXT("pageL"), Tip + X * (S * 13)) :
                    Tip - Shaft * 21 + X * (S * 7);
                const V Drop = Rest - Up * (6.f + .83f * Sin(Time * 3.22f + I));
                const bool Ready = B.Combat.OilCharges > I;
                const float Filled = Ready ? 1.f : B.Combat.OilCharges == I && B.Combat.OilRecharge > Frame.Tick ?
                    Sat(1 - (B.Combat.OilRecharge - Frame.Tick) / 360.f) : 0.f;
                Beam(Glass(0x422238, .89f, 1.23f), Rest, Drop, 1.2f, 5.4f);
                if (Filled <= .01f) continue;
                const float Glow = Ready ? 1.f : .56f * Filled;
                Beam(Hot(Ready ? Gold : Iris, 1.86f * Glow, Foil), Along(Drop, Rest, Filled), Drop, .81f, 4.7f);
                Billboard(Hot(Ready ? Honey : Iris, 1.76f * Glow, Bead), Drop, 3.06f, 3.4f);
            }
        }
        if (Kind == TEXT("varangian") && B.Combat.PaidUntil > Frame.Tick && B.Boons.Contains(TEXT("paid_back")))
        {
            const float Remaining = Sat((B.Combat.PaidUntil - Frame.Tick) / 180.f);
            const float Strength = Sat(Remaining * 8) * (.79f + .21f * Sin(21 * Time));
            for (int32 I = 0; I < 3; ++I)
            {
                const float Taper = Sat(Remaining * 3 - I);
                const V Band = Along(Tip, Base, .12f + I * .058f);
                if (Taper <= 0) continue;
                const V D = Unit(Tip - Base, F);
                const V Rim = Unit(V::CrossProduct(D, X), Up);
                const V Edge = Unit(V::CrossProduct(Rim, D), X);
                Circle(Hot(Honey, Strength * 2.14f, Foil), Band, 6.7f, 3.75f, 0, Tau * Taper, Rim, Edge, .99f, 12);
            }
        }
        if (Kind == TEXT("spatharios") && B.Combat.BorrowedUntil > Frame.Tick && B.Boons.Contains(TEXT("borrowed_blow")))
        {
            const float Strength = Sat((B.Combat.BorrowedUntil - Frame.Tick) / 24.f);
            const V Boss = Socket(B.Id, TEXT("shield"), B.World(1.24f) - X * 19);
            const V Glint = Along(Base, Tip, Frac(Time * 1.44f));
            Shine(Boss, 24, Moon, .69f * Strength);
            Beam(Hot(0x82dce8, 1.78f * Strength, Foil), Along(Base, Tip, .22f), Tip, 5.7f, 1.49f);
            Shine(Glint, 13, Moon, 1.41f * Strength);
        }
    }

    bool FShow::BoonImpact(const FVigilEvent& E, const FVigilBody* Source, const FVigilBody* Target)
    {
        using S = ESign;
        const FName Move = E.Move;
        const V At = Vigil::World(E.X, E.Z, E.Y);
        const V F = Direction(Source ? Source->Yaw : E.Yaw);
        if (Move == TEXT("hot_wine"))
        {
            const V Lip = Socket(E.By, TEXT("flask"), At + Up * 11);
            Cue(S::Wine, Ground(At, .27f), F, Honey, E.Radius * 100, .58f, E.By);
            Flare(Lip, Fire, 3.74f, .22f, 278);
            Sparks(Lip, Up * .54f + F * .13f, 22, .68f, Honey);
            return true;
        }
        if (Move == TEXT("assay") || Move == TEXT("borrowed_blow"))
        {
            if (E.Amount <= 0) return true;
            const bool Gilt = Move == TEXT("assay");
            const V Face = At + Unit(Flat(Camera - At, 0), -F) * (E.Radius * 72);
            const float Scale = Sat(E.Amount / 30.f);
            Cue(Gilt ? S::Assay : S::Splinter, Face, F, Gilt ? Gold : Mint, 46 + Scale * 31, .37f);
            Spray(Face, -F * .21 + Up * .32, Gilt ? TEXT("gold") : TEXT("glass"), .65f);
            Flare(Face, Gilt ? Honey : Moon, 1.86f, .104f, 163);
            return true;
        }
        if (Move == TEXT("passing_bell"))
        {
            const V Pommel = Socket(E.By, TEXT("handR"), At);
            Cue(S::Charge, Pommel, F, Honey, 38, .32f, E.By);
            Cue(S::Charge, Pommel, F, Milk, 27, .36f, E.By, Tau, .08f);
            Sparks(Pommel, Up * .49, 8, .42f, Gold);
            return true;
        }
        if (Move == TEXT("paid_back") || Move == TEXT("backwash"))
        {
            if (!Source || E.Amount <= 0) return true;
            const bool Bronze = Move == TEXT("paid_back");
            const Tint Colour = Bronze ? Honey : Mint;
            const V Hand = Socket(E.By, TEXT("handR"), At - Up * 31);
            Cue(S::Stream, Hand, F, Colour, Bronze ? 36 : 26, .44f, E.By);
            if (Bronze) Sparks(Hand, Up * .46, 6, .49f, Honey);
            else Spray(Hand, Up * .27, TEXT("water"), .41f);
            Flare(Hand, Colour, 1.62f, .19f, 125);
            return true;
        }
        if (Move == TEXT("open_eye"))
        {
            // The ordinary Marked condition owns the persistent eye. A
            // replayed packet cannot put it back on a cleansed target.
            if (!Target || !(Target->Conditions & VigilCondition::Marked)) return true;
            auto& Track = State.Trails.FindOrAdd(Target->Id);
            Track.MarkAt = Time; Track.Cracked = -1;
            Track.Eye = Target->World(Target->Height + .61f);
            Cue(S::Mark, Target->World(Target->Height), F, Moon, 76, .34f, Target->Id);
            Flare(At, Moon, 1.72f, .13f);
            return true;
        }
        if (Move == TEXT("call_response"))
        {
            if (!Source || E.Amount <= 0) return true;
            auto& Track = State.Trails.FindOrAdd(E.By);
            // Each rung target can advance the same Peal's heal. Render
            // one answer, independent of the batch order of those refunds.
            if (Frame.Tick - Track.LastPeal < 30) return true;
            Track.LastPeal = Frame.Tick;
            const V Bell = Socket(E.By, TEXT("shield"), At);
            Cue(S::Answer, Ground(At, .24f), F, Mint, E.Radius * 100, .63f, E.By);
            Flare(Bell, Mint, 2.13f, .14f, 178);
            for (const auto& Ally : Frame.Bodies)
            {
                if (!Ally.IsHero() || !Ally.Live() || V::DistSquared2D(Ally.World(), At) > Sq(E.Radius * 100)) continue;
                if (VigilArena::Blocked(Frame, E.X, E.Z, Ally.X, Ally.Z)) continue;
                Cue(S::Stream, Ground(Ally.World(), 12), F, Mint, 47, .54f, Ally.Id);
            }
            return true;
        }
        if (Move == TEXT("two_tanks"))
        {
            State.Trails.FindOrAdd(E.By).TankAt = Time;
            const V Valve = Socket(E.By, E.On ? TEXT("tankBrine") : TEXT("tankFire"), Socket(E.By, TEXT("weaponTip"), At));
            const Tint Fluid = E.On ? Mint : Honey;
            Cue(S::Arc, Valve, F, Fluid, 16, .192f);
            if (E.On) Spray(Valve, Up * .18, TEXT("water"), .29f);
            else Sparks(Valve, Up * .27, 8, .31f, Fire);
            Flare(Valve, Fluid, 1.73f, .13f, 104);
            return true;
        }
        return false;
    }

    void FShow::BoonSign(const FSign& S)
    {
        const float T = Sat(S.Age / S.Life), L = 1 - T;
        const V At = S.P;
        if (S.Kind == ESign::Splinter || S.Kind == ESign::Assay)
        {
            const bool GoldLeaf = S.Kind == ESign::Assay;
            const int32 Sides = GoldLeaf ? 7 : 5;
            const float Reach = S.Radius * Out(T * 2.67f);
            const V Eye = Unit(Camera - At, -S.Facing);
            const V X = Unit(V::CrossProduct(Up, Eye), Right);
            const V Y = Unit(V::CrossProduct(Eye, X), Up);
            for (int32 I = 0; I < Sides; ++I)
            {
                const float Angle = Tau * I / Sides + .31f;
                const V D = Rotate(X, Y, Angle), Sideways = Rotate(Y, -X, Angle);
                const V Node = At + D * Reach * .47f + Sideways * (Reach * .095f);
                const V End = At + D * (Reach * (.87f + .11f * Cos(I * 11.8f)));
                if (GoldLeaf)
                {
                    const float Roll = T * 7.1f + I * 3.7f;
                    const V Edge = Rotate(Sideways, Eye, Roll);
                    Shard(Lit(Gold, .73f, 1.53f * L, Metal), End, D * (6.96f * L), Edge * (5.7f * L),
                          V::CrossProduct(D, Edge) * (.84f * L));
                    Beam(Hot(Honey, 1.36f * L, Foil), Node, End, 6, .32f);
                }
                else
                {
                    Beam(Glass(0x16314b, .81f * L), At, Node, 6, 5);
                    Beam(Hot(S.Colour, 1.87f * L, Foil), At, Node, 4.4f, 3.1f);
                    Beam(Hot(Milk, 1.62f * L, Foil), Node, End, 3.1f, .54f);
                    if (I & 1)
                        Tri(Glass(0x6ab5c3, L * .57f, 1.62f, Vein), End, Node, Node + Sideways * (Reach * .23f));
                }
            }
            return;
        }

        const bool HotWine = S.Kind == ESign::Wine;
        const float R = S.Radius * Out(T * (HotWine ? 2.28f : 1.74f));
        if (R < 1) return;
        // A refrain and a shock of wine both stop at cover. Omit entire
        // occluded sectors, retaining the gaps between each short stroke.
        const int32 Count = HotWine ? 36 : 58;
        for (int32 I = 0; I < Count; ++I)
        {
            const V D = TurnXY(Tau * I / Count);
            if (Sight(At, R, D) + .4f < R) continue;
            const V Q = At + D * R;
            const float See = (WarningAt(Q, 41) ? .12f : 1.f) * L;
            const V Wing = Side(D) * (.41f * R * Tau / Count);
            Beam(Hot(S.Colour, 1.46f * See, Ripple), Q - Wing, Q + Wing, 6.2f, 14.4f, .3f, 1, true);
            if (HotWine)
            {
                const float Rise = (26.f + 16.f * Sin(I * 9.1f)) * Sin(UE_PI * T);
                Flame(Q, 31 * L, Rise * 1.44f, I * Turn, See, 2.48f, D * 31, .31f, true);
                if (Chance(5.76f * See))
                    Emit(EFragment::Spark, Q + Up * 11, D * 87 + Up * 154, Gold, 2.06f, .36f, 413);
            }
            else if (!(I % 3))
            {
                const V Crest = Q + Up * (27 * Sin(T * UE_PI));
                Beam(Hot(Gold, See * 1.42f, Foil), Q, Crest, 4, .72f);
                Shine(Crest, 8.1f, Mint, See);
            }
        }
        if (HotWine) Lamp(At + Up * 61, Honey, 2.86f * L, R * .69f + 133);
    }
}
