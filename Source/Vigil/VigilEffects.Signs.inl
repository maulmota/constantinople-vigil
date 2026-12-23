namespace VigilFX
{
    // Flecks of gilded clinker mark allied fire. The gaps and taper keep
    // these distinct from a solid red hostile rim, even in monochrome.
    void FShow::BurningFootprint(const V& P, float R, float Strength)
    {
        const int32 Count = FMath::Clamp(FMath::RoundToInt(R / 9.f), 9, 39);
        for (int32 J = 0; J < Count; ++J)
        {
            const float Angle = J * Tau / Count;
            const V D = TurnXY(Angle), U = Side(D);
            const V A = P + D * (R * (.95f + .04f * Sin(J * 6.79f)));
            const float Width = FMath::Min(18.f, R * .12f) * (.58f + .36f * Cos(J * 2.77f));
            Beam(Hot(Honey, Strength * .71f, Foil), A - U * Width, A + U * Width + D * 3, 5, .52f, 1, 0, true);
        }
    }

    void FShow::Sign(const FSign& S)
    {
        using K = ESign;
        const float T = Sat(S.Age / S.Life), L = 1 - T, Radius = S.Radius;
        const float Ramp = Out(T), Heat = .25f + .75f * Flash;
        const V P = S.P, F = S.Facing, U = Side(F);
        const Tint C = S.Colour;
        const V G = Ground(P, .2f);
        const FVigilBody* Owner = S.By ? Frame.Find(S.By) : nullptr;
        if ((S.Kind == K::Mark || S.Kind == K::Relay) &&
            (!Owner || !(Owner->Conditions & VigilCondition::Marked))) return;
        switch (S.Kind)
        {
        case K::Breakwater:
            WaveContact(S, Owner);
            break;
        case K::Snuff:
        case K::Restore:
        case K::Lost:
        case K::Tamped:
        case K::Spill:
            KeeperSign(S);
            break;
        case K::Wine:
        case K::Answer:
        case K::Splinter:
        case K::Assay:
            BoonSign(S);
            break;
        case K::Quake:
            Quake(S);
            break;
        case K::Toll:
        case K::ReturnToll:
        case K::BellCrush:
            FoundryWave(S);
            break;
        case K::Guard:
        case K::Perfect:
        {
            const bool Perfect = S.Kind == K::Perfect;
            const bool Mage = Owner && Owner->Kind == TEXT("kandelaptes");
            const V Face = Owner ? Direction(Owner->Yaw) : F;
            const V At = Mage ? Owner->World(1.04f) + Face * 67 : Owner ? Brace(*Owner, P) : P;
            const V Eye = Unit(Flat(Camera - At, 0), -Face);
            // Present the seal to the eye at glancing angles while retaining
            // contact with the moving shield and an open centre over its boss.
            const V N = Unit(Eye * .62 + (V::DotProduct(Eye, Face) < 0 ? -Face : Face) * .38);
            const V A = Side(N), B = Up;
            const V O = At + Eye * 8;
            const float Expansion = 1 - FMath::Exp(-13 * T);
            const bool Shield = Owner && Owner->Kind == TEXT("martim") && Owner->Build.WeaponSet != TEXT("mattock");
            const float Minimum = Shield ? (Perfect ? 61.f : 52.f) : 0.f;
            const float R = FMath::Max(Minimum, Radius * (.68f + .23f * Expansion + .09f * T));
            const float E = Sat(L * 1.7f);
            Circle(Hot(C, E * (Perfect ? 2.15f : 1.3f), Stroke), O, R, Perfect ? 8.5f : 4.3f, 0, Tau, A, B);
            if (!Perfect) break;
            Circle(Hot(Milk, E * 1.7f, Stroke), O, R * .84f, 3.9f, 0, Tau, A, B);
            // Keep the centre empty. A camera-facing glow here would cut
            // through the tilted shield as the wrist rolls at impact.
            constexpr Tint Tips[] = {0x317af4, 0x40cbad, 0xf8bc64, 0x876adb};
            for (int32 J = 0; J < 48; ++J)
            {
                const float Phi = Tau * J / 48 + .12f * T;
                const V D = Rotate(A, B, Phi);
                const V H = Rotate(B, -A, Phi);
                const bool Main = J % 4 == 0;
                const float Height = (Main ? 39.f : J % 2 ? 12.f : 23.f) * (.55f + .45f * Expansion) * FMath::Sqrt(L);
                const float W = Main ? 4.f : 2.1f;
                const V Root = O + D * (R + 5 * T * T);
                const V Q = Root + D * Height;
                Patch(Hot(C, E * 2), Root, Root + D * Height * .65 - H * W, Q, Root + D * Height * .65 + H * W);
                Panel(Lit(C, .8f, E * 1.14f, Metal), O + D * (.92 * R), H * (3.1f * E), (D + N * Sin(J + T * 4)) * (2.4f * E));
                if (Main)
                {
                    const Tint Cabochon = Tips[(J / 4) % UE_ARRAY_COUNT(Tips)];
                    const V Stone = Q + D * (4.8f * E);
                    Shard(Lit(Cabochon, .34f, 1.28f * E), Stone, D * (5.6f * E), H * (3.9f * E), N * (2.2f * E));
                    if ((J & 7) == 0) Shine(Stone, 8, Cabochon, .56f * E * Heat);
                }
            }
            break;
        }
        case K::Corona:
        case K::Break:
        case K::Charge:
        case K::Arc:
        {
            const bool Rich = S.Kind == K::Corona, Fracture = S.Kind == K::Break;
            const float R = Radius * (.23f + .77f * Ramp);
            const V A = Rich ? Unit(Right + F * .42, Right) : Unit(U, Right);
            const V B = Rich ? Unit(Vertical + Up * .32, Vertical) : Up;
            Circle(Hot(C, 1.75f * L, Stroke), P, R, .087f * Radius, 0, Tau, A, B);
            if (!Fracture) Circle(Hot(C, 1.2f * L, Stroke), P, R * .81f, .042f * Radius, 0, Tau, A, B);
            if (Rich || Fracture)
            {
                const int32 N = Rich ? 42 : 18;
                for (int32 J = 0; J < N; ++J)
                {
                    const float Phi = J * Tau / N + T * .19f;
                    const V D = Rotate(A, B, Phi);
                    const float Span = (.09f + .32f * Sq(Sin(7.4f * J))) * R * L;
                    const V Start = P + D * (R + Ramp * Cos(12.f * J) * 15);
                    Beam(Hot(J % 3 ? C : Milk, 2.32f * L, Vane), Start, Start + D * Span, Span * .25f, .47f);
                }
            }
            if (Rich)
            {
                Shine(P, Radius * .72f, Honey, 1.7f * L * L * Heat);
                Sheet(Hot(Gold, .64f * Sq(L), Halo), G, R * 1.38f);
            }
            break;
        }
        case K::Flare:
            Billboard(Hot(C, 2 * Sq(L) * Heat, Star), P, Radius * 1.7f, Radius, .37f);
            break;
        case K::Sear:
        {
            const float Seed = float(.053 * P.X + .036 * P.Y);
            const int32 N = Density < .69f ? 4 : 6;
            for (int32 I = 0; I < N; ++I)
            {
                const float Phase = Seed + I * Turn;
                const V D = Rotate(U, Up, Phase);
                const float Reach = Radius * (.6f + .48f * Sq(Cos(Phase)));
                const V At = P + D * (Reach * Ramp) + Up * (Radius * T * T) - F * (12 * Ramp);
                const V Drift = (D - F * .43f) * (Reach * L);
                const float H = Reach * (1.27f + .49f * Cos(Phase)) * (1 - T * T);
                Flame(At - Up * (H * .36f), Reach * .89f, H, Phase, .92f * Sat(L * 2), 2.15f, Drift, .34f);
            }
            break;
        }
        case K::Streaks:
            Beam(Hot(C, 3 * L, Stroke), P, P + F * Radius * Ramp, 7, .81f);
            Beam(Hot(Milk, 2 * L, Stroke), P, P + (F + U) * Radius * Ramp * .8 + Up * 14, 4, .35f);
            break;
        case K::Pressure:
        {
            // A curling sheet torn from the oarsman's shoulder. The rim
            // fragments first, leaving the ballistic beads to carry it away.
            V Lo = P, Hi = P;
            for (int32 I = 1; I <= 21; ++I)
            {
                const float X = I / 21.f;
                const V Q = P + F * (X * Radius * (.23f + Ramp)) +
                            Up * (Radius * (.22f * Sin(X * 2.7f) - .17f * T * T + .027f * Sin(I)));
                const V Rise = (Up + U * .39) * (Radius * (.15f + .047f * Cos(2.61f * I)) * L * Sin(X * UE_PI));
                if (T < .46f + .37f * Sq(Sin(21 * X)))
                {
                    Patch(Glass(C, L * .52f, 1.28f, Ripple), Lo, Q - Rise, Q + Rise, Hi);
                    Beam(Hot(Milk, L * 1.74f, Stroke), Hi, Q + Rise, 2.9f);
                }
                Lo = Q - Rise; Hi = Q + Rise;
            }
            break;
        }
        case K::ReturnWater:
        {
            const float R = Radius * Out(T * 1.8f);
            Circle(Hot(C, 2.12f * L, Ripple), G, R, 16.f);
            Circle(Hot(Milk, 1.44f * L, Stroke), G, R * .83f, 4.5f);
            for (int32 I = 0; I < 16; ++I)
            {
                const V D = TurnXY(Tau * I / 16);
                const V Rim = G + D * R;
                const V Wing = Side(D) * (.16f * R);
                const V Top = Rim + Up * (L * L * (43.f + 23.f * Sin(9 * I))) - D * (22.f * L);
                Tri(Glass(C, .61f * L, 1.38f, Ripple), Rim - Wing, Top, Rim + Wing);
                Beam(Hot(Moon, 1.36f * L, Stroke), Top, Rim + Wing, 2.6f, .9f);
            }
            break;
        }
        case K::Ripple:
        case K::DawnLamp:
        case K::Ignite:
        case K::Ring:
        case K::Dawn:
        case K::Gift:
        {
            const bool Soft = S.Kind == K::Ripple, Reveal = S.Kind == K::Dawn || S.Kind == K::Gift;
            const float R = Radius * (.09f + .91f * Ramp);
            const V Center = S.Kind == K::DawnLamp ? P : G;
            if (C == Fire && Owner && Owner->IsHero())
            {
                BurningFootprint(Center, R, L);
                break;
            }
            Circle(Hot(C, (Soft ? .49f : 1.32f) * L, Soft ? Ripple : Stroke), Center, R, FMath::Clamp(.089f * R, 2.5f, 41.f));
            if (Soft)
            {
                Circle(Glass(Sea, .32f * L, .79f, Ripple), Center, R * .9f, 6.4f);
                break;
            }
            Circle(Hot(C, .89f * L, Stroke), Center + Up * .97, R * .93f, FMath::Min(.041f * R, 12.f));
            if (Reveal)
            {
                for (int32 J = 0; J < 48; ++J)
                {
                    const V Q = Center + TurnXY(Tau * J / 48) * R;
                    Beam(Hot(C, L * .84f * Heat, Foil), Q, Q + Up * (L * (75 + 35 * Cos(J * 7))), 8.f, 1.f, 1, 0);
                }
            }
            else Sheet(Hot(C, Sq(L) * .28f * Heat, Halo), Center, R * 1.24f);
            break;
        }
        case K::Splash:
        case K::Chain:
        {
            const float Height = Radius * 1.52f * Sin(T * UE_PI);
            if (S.Kind == K::Chain)
            {
                for (int32 I = 0; I < 5; ++I)
                {
                    V Top = G + Up * (Height - I * 58) + U * (13 * Sin(2 * T + I * .26f));
                    if (Top.Z < Floor - 45) break;
                    Link(Top, 38, Unit(Up + U * .06), I * UE_HALF_PI + T, 0x967149);
                }
                break;
            }
            const int32 Count = FMath::Max(5, FMath::RoundToInt(8 * Density));
            for (int32 J = 0; J < Count; ++J)
            {
                const float Angle = Tau * J / Count + .21f * Sin(J * 7.35f);
                const V D = TurnXY(Angle);
                const V Across = Side(D);
                const float Run = Radius * (.12f + .81f * Ramp) * (.67f + .21f * Cos(J * 3.7f));
                const float Rise = Height * (.63f + .19f * Sin(J * 11.1f));
                V Old = G, Edge = V::ZeroVector;
                float Last = 0;
                for (int32 I = 1; I <= 11; ++I)
                {
                    const float X = I / 11.f;
                    const float Twist = Sin(X * 10.4f + J * 2.1f - T * 7.f);
                    const float Thin = FMath::Sqrt(Sat(4 * X * (1 - X))) * (1 - .41f * X);
                    const float Lift = Rise * X * (1.66f - .78f * X + .046f * Twist);
                    const V Mid = G + D * (Run * X * (.48f + .52f * X)) + Up * Lift + Across * (X * 11 * Twist);
                    const V Wing = (Across * (.96f + .21f * Twist) - D * .48 + Up * (.11f + .15f * X))
                                   * (Radius * .188f * Thin);
                    const float Alpha = L * Thin * (.33f + .19f * ClearView(Mid, 12, true));
                    WetSheet(Old, Mid, Edge, Wing, Last, Alpha, J % 3 ? Moon : 0x63b5bb);
                    Beam(Hot(Moon, L * .81f, Ripple), Old + Edge * .41, Mid + Wing * .41,
                         float(Edge.Size()) * .42f, float(Wing.Size()) * .42f, Last, Alpha);
                    Old = Mid; Edge = Wing; Last = Alpha;
                }
                if (Chance(15 * L))
                    Emit(EFragment::Splash, Old, D * Between(63, 161) + Up * (201 - 271 * T),
                         Moon, Between(.9f, 2.5f), .49f, 795);
            }
            break;
        }
        case K::Harvest:
        {
            // Source foil.ts times each ear from the instant the moving
            // blade reaches it. Keep the rim at its real hit radius.
            const float Sweep = Sat(S.Age / .22f);
            const float Strength = Sat((.58f - S.Age) / .28f);
            if (Strength <= 0 || Sweep <= 0) break;
            const int32 Cuts = FMath::Max(1, FMath::CeilToInt(212 * Sweep * Density));
            V Old = G, Outside = G;
            for (int32 I = 0; I <= Cuts; ++I)
            {
                const float Angle = Tau * Sweep * I / Cuts;
                const V D = Rotate(F, -U, Angle);
                const float Lift = 32.5f + 5.4f * Sin(3 * Angle) + 2.4f * Cos(11 * Angle + S.Age * 12);
                const float Sparkle = 1 + .11f * Sin(63 * Angle - S.Age * 31) + .13f * Cos(27 * Angle);
                const V Edge = G + D * Radius + Up * Lift;
                const V Flare = D * 9.9 + Up * 6.9;
                if (I)
                {
                    Patch(Hot(0xffaa22, Strength * Sparkle * 1.56f, Stroke),
                          Old + Outside, Edge + Flare, Edge - Flare, Old - Outside);
                    Beam(Hot(Pearl, 2.68f * Strength, Stroke), Old, Edge, 4.21f);
                }
                Old = Edge; Outside = Flare;
            }
            const int32 Ears = Density < .68f ? 96 : 154;
            for (int32 I = 0; I < Ears; ++I)
            {
                const float Age = S.Age - I * .22f / Ears;
                if (Age <= 0 || Age >= .36f) continue;
                const float Rise = Sat(Age * 9), Fade = Sat((.36f - Age) / .22f);
                const float Angle = Tau * (I + .22f * Sin(I * 31.7f)) / Ears;
                const V D = Rotate(F, -U, Angle), Wind = -Side(D);
                const float StartZ = 32.5f + 5.4f * Sin(3 * Angle) + 2.4f * Cos(11 * Angle + S.Age * 12);
                const V Stem = G + D * Radius + Up * StartZ;
                const float H = (37 + 53 * Sq(Sin(I * 81.f)) + 19 * Sq(Sin(I * 7.f))) * Rise;
                const float Lean = (22 + 17 * Cos(I * 83.f) + 10 * Sin(I * 6.05f - Age * 19)) * Rise;
                const float Open = (1 - Sq(1 - Rise)) * Fade;
                V Prev = Stem;
                for (int32 J = 1; J <= 4; ++J)
                {
                    const float Q = J * .25f;
                    const V At = Stem + Wind * ((1 - Sq(1 - Q)) * Lean + Q * 32 * Age)
                               + Up * (H * Q) + D * (7 * Q * Q * Rise);
                    Beam(Hot(Gold, 1.24f * Fade, Stroke), Prev, At, 6.5f - Q * 4, 5.7f - Q * 4);
                    Beam(Hot(Pearl, 1.17f * Fade, Stroke), Prev, At, 1.73f, 1.18f);
                    if (J == 2 || J == 3)
                    {
                        // Opposite leaves emerge at different heights. Fold
                        // the lamina down a central vein so the underside
                        // catches warm reflected light as the culm bows.
                        const V Lateral = Wind * ((J + I) & 1 ? -1 : 1);
                        const V Joint = Along(Prev, At, .71f);
                        const V Apex = Joint + (Up * (12 + 3 * Sin(I * 17 + J)) + Lateral * 11 + D * 4) * Open;
                        const V Rib = Along(Joint, Apex, .53f) + D * (2.37f * Open);
                        const V Fold = (Up * 1.83 - Lateral * 2.88) * Open;
                        Tri(Lit(Honey, .52f, 1.38f * Fade, Metal), Joint, Rib - Fold, Apex);
                        Tri(Lit(Pearl, .34f, 1.29f * Fade, Metal), Joint, Apex, Rib + Fold);
                        Beam(Hot(Gold, 1.8f * Fade, Stroke), Joint, Apex, 2.92f * Open, .33f * Open);
                    }
                    if (J == 4)
                    {
                        const V Rachis = Unit(At - Prev, Up);
                        const V Grain = (Rachis * 6.8 + Wind * 1.54) * Open;
                        Shard(Lit(Milk, .38f, 1.51f * Fade), At + Grain * .67, Grain,
                              Wind * (2.39f * Open), D * (1.85f * Open));
                        Beam(Hot(Milk, 1.87f * Fade, Stroke), At - Grain * .33, At + Grain * 2.54,
                             3.61f * Open, .13f * Open);
                    }
                    Prev = At;
                }
                // The cut throws thin gilded flakes and coloured tesserae.
                const V Chip = G + D * (Radius + 4.5f + Age * (83 + 72 * Sin(I * 17.f)))
                              + Up * (33 + Age * (330 + 210 * Sin(I * 47.f) - 500 * Age));
                const float Size = Fade * (2.7f + 1.2f * Cos(I * 21.f));
                const V Spin = Rotate(Up, Wind, Age * 21 + I) * Size;
                Panel(Lit(I % 3 ? Gold : Jewels[(I / 3) % 6], .69f, 1.46f * Fade, Metal),
                      Chip, Spin, Unit(V::CrossProduct(D, Spin), Up) * (Size * .64f));
            }
            break;
        }
        case K::Stream:
        {
            if (!Owner) break;
            const V Dest = Socket(S.By, TEXT("chest"), Owner->World(1.11f));
            const V Cross = Unit(Side(Dest - P), South);
            for (int32 J = 0; J < 9; ++J)
            {
                const float Q = Sat(T * 1.31f - .035f * J);
                const V A = Along(P, Dest, Q) + (Cross * Radius + Up * 72) * Sin(UE_PI * Q);
                const float Size = (7 - .56f * J) * Sin(UE_PI * Q);
                Billboard(Hot(C, 2.24f, Star), A, Size, Size * 1.34f, Q * 9);
                if (J == 0) Shine(A, Size * 3.7f, C, 1.04f);
            }
            break;
        }
        case K::Undertow:
        {
            const V Center = Owner ? Ground(Owner->World(), 2.f) : G;
            const float R = Radius * (1.f - .88f * Ramp);
            for (int32 J = 0; J < 3; ++J)
            {
                const float Angle = Tau * J / 3 + 1.7f * T;
                const V Tip = TurnXY(Angle + 1.7f);
                const V Curl = Center + Tip * R + Up * (12.f + 18.f * Sin(T * UE_PI));
                Circle(Hot(C, 1.61f * L, Ripple), Center, R, 12, Angle, 1.7f, East, South, .58f, 13);
                Beam(Hot(Mint, 1.25f * L, Foil), Center + Tip * R, Curl, 11, 4);
                if (Owner) Beam(Hot(Milk, .77f * L, Stroke), Curl, Curl + F * (34 * L), 3.3f, .8f);
            }
            break;
        }
        case K::RiverStep:
        case K::Dodge:
        {
            if (!Owner) break;
            const V Follow = Owner->World(.32f);
            const V Across = Unit(Side(Follow - P), U);
            for (int32 I : {-1, 1})
            {
                const V A = Follow + Across * 32 * I;
                const V B = P + Across * 48 * I;
                Beam(Hot(C, .79f * L, Ribbon), A, B, 13.f, 2, 1, 0);
                if (S.Kind == K::RiverStep)
                {
                    // Follow the actual dash, including any collision with
                    // cover, instead of drawing a fixed 4.75 m streak.
                    const V Front = Ground(A, 2);
                    const V Back = Ground(B + Across * (23 * I), 1);
                    const float Tide = S.Span <= 1 ? S.Span : 1.f;
                    const V Mid = Along(Front, Back, .41f) + Up * (26 * L * Tide);
                    Beam(Glass(Sea, .67f * L, 1.08f, Ripple), Front, Back, 18 * Tide, 34 * Tide, 1, 1, true);
                    Beam(Hot(Mint, 1.12f * L, Ripple), Front, Mid, 9 * Tide, 21 * Tide);
                    Beam(Hot(C, .84f * L, Ripple), Mid, Back, 21 * Tide, 3);
                    if (Chance(31 * L * Tide)) Emit(EFragment::Splash, Front, Across * (126 * I) + Up * (143 * Tide), C, 2.03f, .37f);
                }
            }
            break;
        }
        case K::Lance:
        {
            const float D = Radius * Out(T * 2.3f);
            for (int32 J : {-1, 1})
            {
                const V A = G + U * (J * 62), B = A + F * D + U * J * 16;
                Beam(Hot(C, 1.52f * L, Foil), A, B, 28, 11, 1, .66f, true);
                for (int32 I = 1; I <= 18; ++I)
                {
                    const V Q = Along(A, B, I / 18.f);
                    Beam(Hot(Moon, .7f * L, Ripple), Q, Q + Up * (L * (64 + Sin(I * 9) * 38)) + U * J * 29, 18, 2);
                }
            }
            break;
        }
        case K::Erupt:
            Erupt(S);
            break;
        case K::Blast:
        {
            const float R = Radius * Out(T * 3.34f);
            const int32 N = FMath::RoundToInt((Radius > 185 ? 48 : 16) * Density);
            if (Owner && Owner->IsHero()) BurningFootprint(G, R, L * Heat);
            else Circle(Hot(Fire, 2.1f * L * Heat, Stroke), G, R, 12.f + .061f * Radius);
            Sheet(Glass(0xffffff, .59f * L, 1.18f, Crust), G, R * 1.12f);
            for (int32 I = 0; I < N; ++I)
            {
                const V D = TurnXY(I * Turn);
                const float KFactor = FMath::Sqrt((I + .4f) / N);
                const float Life = Sat((T - KFactor * .12f) / (.53f + Sq(Cos(I * 13)) * .46f));
                if (Life <= 0 || Life >= 1) continue;
                const float H = FMath::Min(215.f, Radius * .79f) * (1 - Life) * Sat(Life * 9);
                const V From = Along(P, G, Sat(KFactor + 2 * T)) + D * (R * KFactor);
                // A leaning plume can cross the reflection even when its
                // root misses the viewing line. Test both ends of the arc.
                const float Clear = FMath::Min(ClearView(From, 23, true), ClearView(From + D * (H * .41f), 23, true));
                float See = .08f + .92f * Clear;
                if (WarningAt(From, 24)) See *= .15f;
                const float Lift = H * (.79f + .38f * Sin(I * 4.7f)) * (.61f + .39f * See) * ForegroundFire(From);
                Flame(From, H * .6f, Lift, I * 1.3f, See * .86f, 2.52f, D * (H * .43f), .73f, From.Z < Floor + 6);
            }
            break;
        }
        case K::Brine:
        {
            // The nozzle projects a fan of twisting sheets. At the moving
            // front they fold over into a low, broken white-water lip.
            const V Tip = Owner ? Socket(S.By, TEXT("weaponTip"), Owner->World(1)) : P + Up * 103;
            const int32 N = FMath::Max(8, FMath::RoundToInt(15 * Density));
            const float Reach = Radius * Out(T * 1.63f);
            const float Release = Ease(Sat((T - .36f) / .63f));
            V LastLip = G, LastEdge = V::ZeroVector;
            float LastAlpha = 0;
            for (int32 J = 0; J <= N; ++J)
            {
                const float Across = J / float(N);
                const float SideFade = FMath::Sqrt(Sat(Across * (1 - Across) * 4));
                const float Twist = J * 2.38f + T * 12.41f;
                const V D = Rotate(F, U, S.Span * (Across - .5f));
                const V Wing = Side(D);
                const float Dist = Sight(G, Reach * (.966f + .034f * Sin(Twist)), D);
                const V Foot = G + D * Dist;
                const float Curl = FMath::Min(64.f, Dist * .25f) * (.63f + .24f * Cos(Twist)) * L;
                const V Lip = Foot - D * (Curl * .38) + Up * (Curl * .75 + 7);
                const V Edge = (Up * .85 - D * .78f) * (Curl * .84);
                const float Alpha = SideFade * L * (.38f + .26f * ClearView(Lip, 13, true));
                if (J && (Lip - LastLip).SizeSquared() < Sq(2.1f * Radius * S.Span / N))
                {
                    WetSheet(LastLip, Lip, LastEdge, Edge, LastAlpha, Alpha, 0x6fb5c3);
                    Beam(Hot(Moon, 1.41f, Ripple), LastLip + LastEdge * .42, Lip + Edge * .42,
                         9.f, 11.f, LastAlpha, Alpha);
                    Beam(Hot(Sea, 1.12f, Ripple), Ground(LastLip), Foot, 27.f, 31.f, LastAlpha, Alpha, true);
                }
                LastLip = Lip; LastEdge = Edge; LastAlpha = Alpha;
                if (Dist < 20 || SideFade <= 0) continue;
                V Old = Tip, Half = V::ZeroVector;
                float Fade = 0;
                for (int32 I = 0; I <= 9; ++I)
                {
                    const float X = I / 9.f;
                    const float Step = Release + (1 - Release) * X;
                    const float Rise = 4 * Step * (1 - Step);
                    const float TurnOver = Twist + Step * 5.9f;
                    const V Mid = Along(Tip, Lip, Step) + Up * (Rise * (38 + 21 * Sin(TurnOver)))
                                  + Wing * (Rise * 17 * Cos(TurnOver));
                    const float Splay = FMath::Sqrt(Sat(4 * X * (1 - X)));
                    const float Size = (5 + .049f * Dist * Step) * Splay;
                    const V Bank = (Wing * (.96f + .41f * Cos(TurnOver)) + Up * (.43f + .61f * Sin(TurnOver))) * Size;
                    const float Opacity = L * (.46f + .19f * Sin(Twist)) * Splay * SideFade;
                    if (I)
                    {
                        WetSheet(Old, Mid, Half, Bank, Fade, Opacity, J % 3 ? Moon : 0x62bac5);
                        Beam(Hot(Moon, .83f, Ripple), Old - Half * .24, Mid - Bank * .24,
                             .39f * float(Half.Size()), .39f * float(Bank.Size()), Fade, Opacity);
                    }
                    Old = Mid; Half = Bank; Fade = Opacity;
                }
                if (Chance(31 * L))
                    Emit(EFragment::Splash, Lip + Edge * .51, D * 249 + Up * Between(48, 219), Moon, Between(.71f, 2.83f), .45f, 889);
            }
            break;
        }
        case K::Bell:
        {
            const float A = FMath::Atan2(float(F.Y), float(F.X)) - .5f * S.Span;
            const float R = Radius * Out(T * 1.63f);
            const V Center = G + Up * (14 + 12 * L);
            for (int32 I = 0; I < 3; ++I)
            {
                const float D = R * (1 - .11f * I);
                Circle(Hot(I ? C : Milk, (1.71f - I * .34f) * L, Stroke), Center, D, I ? 17 : 13, A, S.Span);
            }
            const int32 N = 75;
            for (int32 I = 0; I < N; ++I)
            {
                const V D = TurnXY(A + S.Span * (I + .5f) / N);
                const V Q = Center + D * R;
                const float W = (12 + 38 * Sq(Sin(I * 7.3f))) * L;
                Beam(Hot(C, .81f * L, Ripple), Q, Q + Up * W - D * (W * .61), 10, .62f);
            }
            break;
        }
        case K::Bolt:
        case K::Arrow:
        {
            const float Air = Sat(1 - S.Age / .33f);
            const V Tip = P + Up * (S.Span * Out(Air)) - F * (S.Span > 0 ? Air * 58 : 0);
            if (S.Kind == K::Bolt) Quarrel(Tip, F, Radius * Sat(6 * L), C, 0);
            else Arrow(Tip, F, Radius * Sat(6 * L), C, 0, false, false);
            break;
        }
        case K::Spin:
        {
            const float Angle = 2 * Tau * T;
            for (int32 I = 0; I < 3; ++I)
            {
                const V A = Unit(East + Up * (.21 * Cos(Angle * .54f + I)));
                const V B = Unit(South + Up * (.22 * Sin(Angle * .71f + I)));
                const float Arc = Angle + I * 2.094f;
                const float R = Radius * (1 - I * .062f);
                const Tint Silk = I == 0 ? Pearl : I == 1 ? Silver : Lapis;
                Circle(Glass(I == 1 ? 0x183472 : 0x223889, .49f * L, .91f, Foil), P, R, 22,
                       Arc, -4.27f, A, B, .96f);
                Circle(Hot(Silk, (I == 2 ? 2.12f : 1.52f) * L, Ribbon), P, R,
                       27, Arc, -4.27f, A, B, .92f);
                Circle(Hot(Pearl, L * 1.6f, Stroke), P, R + 5, 4.8f, Arc, -3.83f, A, B, .92f);
            }
            break;
        }
        case K::Ghost:
        {
            // Eudokia leaves a figure pieced from blue and purple glass.
            // Scatter individual plates out of a posed hood, arms, pleats,
            // greaves and a bowed stave, keeping depth even at a side view.
            const float Breakup = Sq(Sat((T - .17f) / .83f));
            const float Strength = Sat(L * 4);
            int32 Index = 0;
            const auto Plate = [&](const V& Where, V Long, V Wide, Tint Colour)
            {
                const int32 I = Index++;
                const V D = TurnXY(I * Turn);
                const float Speed = 46 + 112 * Sq(Sin(I * 7.17f));
                const V O = Where + D * (Breakup * Speed) + Up * (Breakup * (64 * Cos(I * 4) - 43));
                if (O.Z < Floor) return;
                const V Major = Rotate(Long, Wide, I * .13f * Breakup) * Strength;
                const V Minor = Rotate(Wide, -Long, I * .13f * Breakup) * Strength;
                const V N = Unit(V::CrossProduct(Major, Minor), F);
                Shard(Glass(Colour, .70f * Strength, 1.68f, Vein + I % 4), O, Major, Minor, N * (4 * Strength), I % 5 == 0);
                if (I % 3 == 1)
                    Beam(Hot(I % 2 ? Gem : Milk, 1.65f * L, Foil), O - Major, O + Major, 2.18f);
            };
            for (int32 J : {-1, 1})
            {
                const V SideDir = U * J;
                for (int32 I = 0; I < 6; ++I)
                {
                    const float Y = I * .2f;
                    Plate(G + SideDir * (31 - Y * 17) + F * (J * (17 - Y * 12)) + Up * (10 + 63 * Y),
                          Up * 14 - SideDir * 4, F * 9 + U * 5, Lapis);
                    Plate(G + SideDir * (27 + Sin(Y * 3.4f) * 9) + F * (Y * (J == 1 ? 23 : 51)) + Up * (137 - Y * 39),
                          Up * 9 - F * 9, U * 9, I == 4 ? Gold : Gem);
                }
                for (int32 I = 0; I < 9; ++I)
                {
                    const float Y = I * .125f;
                    const float Width = 17 + 14 * Sq(1 - Y) + 6 * Sq(Y);
                    const V Center = G + Up * (54 + 84 * Y) + F * (6 * Sin(Y * UE_PI));
                    Plate(Center + SideDir * Width, Up * 14 - SideDir * 3, F * 13, I == 4 ? Honey : Lapis);
                    Plate(Center + SideDir * Width * .54 + F * 9, Up * 14, SideDir * (Width * .61) - F * 5, I == 4 ? Gold : Gem);
                }
                for (int32 I = 0; I < 5; ++I)
                    Plate(G + Up * (143 + 5 * I) + SideDir * (9 - I * .75) + F * 7, Up * 8 - SideDir * 1.3,
                          F * 12 + U * 7, I > 1 ? Garnet : Moon);
                for (int32 I = 0; I < 7; ++I)
                {
                    const float Angle = J * I * .206f;
                    const V D = Rotate(-F, Up, Angle);
                    Plate(G - U * 29 + F * 74 + Up * 101 + D * 61, Rotate(Up, F, Angle) * 10, U * 2.8, Gold);
                }
            }
            Circle(Hot(Moon, L * 1.32f, Stroke), G + Up * (21 + 117 * T), 67 + T * 32, 13);
            Circle(Hot(Gem, L * 1.9f, Stroke), G, 26 + Radius * Ramp, 17);
            Shine(G + Up * 96, 125, Lapis, L * .83f);
            break;
        }
        case K::Relay:
        case K::Wick:
        {
            const bool OilFire = S.Kind == K::Wick;
            const FTrack* To = OilFire ? nullptr : State.Trails.Find(S.By);
            if (!OilFire && !To) break;
            const V End = OilFire ? P + F * Radius : To->Eye;
            const auto TravelPoint = [&](float N)
            {
                const float Roll = N * UE_PI;
                return Along(P, End, N) + Up * ((OilFire ? 31.f : 67.f) * Sin(Roll))
                     + Right * (OilFire ? 7 * Sin(Roll * 3) : 0);
            };
            const float H = Sat(T * 1.43f);
            V Last = TravelPoint(H);
            Shine(Last, OilFire ? 31 : 43, C, 1.93f * Sin(UE_PI * T));
            for (int32 I = 1; I <= 15; ++I)
            {
                const float W = 1 - I / 15.f;
                const V Q = TravelPoint(Sat((T - .020f * I) * 1.43f));
                if (V::DistSquared(Last, Q) > .1)
                {
                    Beam(Hot(C, 1.85f * W, Stroke), Last, Q, 9 * W, 5 * W);
                    if (OilFire && I % 3 == 1) Flame(Q, 25 * W, 54 * W, I, L, 2.16f, F * 19);
                    else if (!OilFire && I % 2) Billboard(Hot(Gold, 1.34f, Star), Q, W * 8, W * 12, I);
                }
                Last = Q;
            }
            break;
        }
        case K::Net:
        {
            const float R = Radius * Out(T * 7);
            const float Fade = Sat(L * 5);
            const V A = G + Up * 3.4;
            for (int32 J = 0; J < 14; ++J)
            {
                const V D = TurnXY(J * Tau / 14);
                Beam(Hot(Lapis, Fade * 1.52f, Foil), A, A + D * R, 3, 6, .23f, 1, true);
                Beam(Hot(Moon, Fade * 1.13f, Foil), A + D * R, A + D * R * .95 + Up * (31 * Fade), 8, 1);
            }
            for (int32 I = 1; I <= 5; ++I)
                Circle(Hot(I == 5 ? Gem : Lapis, Fade * 1.32f, Foil), A, I * R * .2f, 4.4f, 0, Tau, East, South, 0, 14);
            break;
        }
        case K::EchoDome:
            Glasswork(G, East, South, Radius, Radius * L, .75f, L, true);
            break;
        case K::EchoRain:
        {
            for (int32 I = 0; I < 53 * Density; ++I)
            {
                const float Age = T * 1.6f - Sq(Sin(I * 2.7f)) * .62f;
                const V Q = G + TurnXY(I * Turn) * (Radius * FMath::Sqrt((I + .11f) / (53 * Density)));
                if (Age < 0)
                {
                    const V Lift = Up + East * .16;
                    const V At = Q - Lift * (Age * 1920);
                    Beam(Hot(I % 2 ? Iris : Quartz, 2.28f, Foil), At, At + Lift * 255, 13, 2, 1, 0);
                }
                else
                {
                    const float Size = Sat(1 - Age);
                    Shard(Lit(I % 3 ? Lapis : Iris, .55f, 1.02f), Q, (Up + East * .16) * (Size * 91),
                          Right * (8 * Size), F * (9 * Size));
                }
            }
            break;
        }
        case K::Mark:
        {
            const FTrack* Mark = State.Trails.Find(S.By);
            Circle(Hot(C, 1.36f * L, Stroke), Mark ? Mark->Eye : P + Up * 23, Radius * L + 10, 4, 0, Tau, Right, Vertical);
            break;
        }
        case K::Evaporate:
            Circle(Hot(Moon, L, Stroke), G, Radius * Ramp, 10);
            break;
        default:
            break;
        }
    }

    void FShow::UpdateSigns()
    {
        for (int32 I = State.Signs.Num() - 1; I >= 0; --I)
        {
            auto& S = State.Signs[I];
            if (S.Age >= S.Life)
            {
                State.Signs.RemoveAtSwap(I, 1, EAllowShrinking::No);
                continue;
            }
            if (S.Age >= 0) Sign(S);
            S.Age += Dt;
        }
    }
}
