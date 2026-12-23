namespace VigilFX
{
    // A stunned foe sheds its own material. The origin follows the collapsed
    // pose. Keep the head and the HUD label clear above it.
    void FShow::Stagger(const FVigilBody& B, const V& Chest, const V& Head, int32 Age)
    {
        using K = EFragment;
        const FName Family = Matter(B.Kind);
        const V F = Direction(B.Yaw), X = Side(F);
        const V Eye = Unit(Flat(Camera - Chest, 0), F), Across = Side(Eye);
        const float R = FMath::Clamp(B.Radius * 100, 24.f, 111.f);
        const float Remaining = B.Duration() ? Sat((B.Duration() - Age + 1) / 14.f) : 1.f;
        const float Gain = Remaining * (1 - Sat(Age / 28.f) * .41f);
        if (Gain < .001f) return;

        if (Family == TEXT("bronze") || Family == TEXT("gold"))
        {
            const V Metal = B.Kind == TEXT("bellfounder") ? Socket(B.Id, TEXT("rim"), Chest) :
                            B.Kind == TEXT("horologist") ? Socket(B.Id, TEXT("ratchet"), Chest) : Chest;
            const Tint Colour = Family == TEXT("gold") ? Gold : Honey;
            const V Normal = Unit(Up + F * .23f);
            const V Tilt = Unit(V::CrossProduct(X, Normal));
            for (int32 I = 0; I < 2; ++I)
            {
                const float Step = Age / 47.f - I * .21f;
                if (Step < 0) continue;
                const float T = Frac(Step);
                const float Strength = Gain * Sq(1 - T) * Sat(T * 16);
                const V At = Metal + Up * (5 - 14 * T);
                const float Size = R * (.61f + .89f * Out(T));
                Circle(Hot(Colour, 1.58f * Strength, Stroke), At, Size, 7.9f - T * 5.5f,
                       .14f + I * UE_PI, Tau - .28f, Tilt, X, .27f);
                if (Strength > .14f)
                    Circle(Glass(0x9f5032, .68f * Strength, .94f), At - Up * 2, Size, 2.2f,
                           .14f + I * UE_PI, Tau - .28f, Tilt, X, .41f);
            }
            for (int32 I = 0; I < 3; ++I)
            {
                const V D = TurnXY(B.Id + Turn * I + Age * .022f);
                const V At = Metal + D * (R * .72f);
                if (Chance(13 * Gain))
                    Emit(K::Flake, At, D * Between(27, 113) + Up * Between(17, 72),
                         I == 1 ? Colour : Copper, Between(.97f, 3.27f), .64f, 577);
                if (Chance(5 * Gain))
                    Emit(K::Mist, At, D * 29 + Up * 13, 0xa16d43, Between(13, 26), .48f, 226);
            }
            return;
        }
        if (Family == TEXT("water"))
        {
            // A broken stream pours from the dipped wicker hood. Two
            // narrower streams hang off a larger pilot's wrists instead.
            for (int32 J : {-1, 1})
            {
                const V Source = B.IsBoss() ? Socket(B.Id, J > 0 ? TEXT("handR") : TEXT("handL"),
                                                     Chest + X * (J * R * .63f)) :
                    Head + F * 15 + X * (J * 10) - Up * 9;
                const V Spill = F * 12 + X * (J * 9);
                const float Drop = float(Source.Z) - Floor;
                if (Drop < 6) continue;
                V Old = Source;
                for (int32 Kink = 1; Kink <= 6; ++Kink)
                {
                    const float S = Kink / 6.f;
                    const V End = Source + Spill * S - Up * (Drop * Sq(S))
                                  + X * (2.3f * Sin(Time * 23 + S * 8 + J) * S);
                    const float Body = Gain * (1 - .76f * S);
                    WetSheet(Old, End, Right * (4.8f - S * 3.8f), Right * (4.1f - S * 3.7f),
                             .74f * Body, .6f * Body, Moon, 1.2f);
                    Beam(Hot(Moon, .94f * Body, Stroke), Old, End, 2.1f - S, .7f);
                    Old = End;
                }
                const float Beat = Frac(Age * .052f + J * .22f);
                Circle(Hot(Moon, Gain * (1 - Beat) * .92f, Ripple), Ground(Old, .51f), 4 + Beat * 27, 5);
                if (Chance(28 * Gain))
                    Emit(K::Splash, Source, Spill * 2.8f - Up * Between(19, 115), Pearl, 1.37f, .74f, 964);
            }
            return;
        }
        if (Family == TEXT("marble"))
        {
            // Thin veins divide the stone from the shoulders downwards.
            // Gold is exposed along a fissure before the loose chips fall.
            const float Split = Ease(Sat((Age + 1) * .081f));
            const V Collar = Along(Chest, Head, .39f) + Eye * (.30f * R);
            const V Lower = Along(Ground(Chest), Chest, .29f) + Eye * (.49f * R);
            for (int32 I : {-1, 1})
            {
                V Prev = Collar;
                for (int32 J = 1; J <= 7; ++J)
                {
                    const float S = J / 7.f;
                    const V Node = Along(Collar, Lower, S * Split) + Across *
                        (I * R * Split * (.37f * S + .11f * Sin(J * 13.1f + I)));
                    const float Width = (1 - .58f * S) * Gain;
                    Beam(Glass(0x321533, .96f * Gain), Prev, Node, Width * 8.6f, Width * 5.9f);
                    Beam(Hot(Gold, 2.41f * Gain, Foil), Prev, Node, Width * 5.6f, Width * 3.4f);
                    if ((J & 1) == 0)
                    {
                        const V Spur = Node + Across * (I * 14 * Split) - Up * (13 * Split);
                        Beam(Hot(Milk, Gain * 1.38f, Stroke), Node, Spur, Width * 5, .53f);
                        if (Chance(3.1f * Gain)) Emit(K::MarbleChip, Spur, Eye * 51, Purple, 2.21f, .63f, 786);
                    }
                    Prev = Node;
                }
            }
            Lamp(Chest + Eye * (.82f * R), Gold, .89f * Gain, 119);
            return;
        }
        if (Family == TEXT("ash") || Family == TEXT("wood"))
        {
            const bool Wood = Family == TEXT("wood");
            for (int32 J : {-1, 1})
            {
                const V Edge = Chest + X * (.46f * R * J);
                if (Chance(24 * Gain))
                    Emit(Wood ? K::Straw : K::Cinder, Edge,
                         X * (J * 38) + Up * Between(-16, 88), Wood ? 0xc39752 : Coal, 2.57f, .78f, 388);
                if (Chance(9 * Gain))
                    Emit(K::Mist, Edge, X * (J * 23) + Up * 81, Wood ? 0xad8042 : 0x473534, 21, .54f, 97);
                if (!Wood) Shine(Edge, 17, Fire, .48f * Gain);
            }
            return;
        }
        // An Echo loses splinters from its dark glass. A fighter's
        // stagger instead throws a short shower from the weapon guard.
        if (Family == TEXT("glass"))
        {
            for (int32 I = 0; I < 9; ++I)
            {
                const float S = Frac(I * .326f + Age * .019f);
                const V D = TurnXY(I * Turn);
                const V Q = Chest + D * (R * (.71f + .53f * S)) + Up * (21 - 62 * S * S);
                const float Width = Gain * Sin(UE_PI * S);
                Shard(Lit(0x492a75, .45f, .8f), Q, Up * (Width * 11), D * (Width * 4.7f), Side(D) * (Width * 1.84f));
                Beam(Hot(Silver, Width, Foil), Q - Up * (Width * 11), Q + Up * (Width * 11), 3.1f, .72f);
            }
        }
        else if (Chance(19 * Gain))
            Emit(K::Spark, Socket(B.Id, TEXT("handR"), Chest), F * 69 + Up * 24, Honey, 1.31f, .34f, 478);
    }
}
