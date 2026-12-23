namespace VigilFX
{
    void FShow::Launch(const FVigilBody& B, FName Move, const V& P, const V& Tip, const V& F, float RadiusM)
    {
        using S = ESign;
        if (Move == TEXT("harvest"))
        {
            Cue(S::Harvest, P, F, Gold, B.IsHero() ? 550 : 520, .61f, B.Id);
            Flare(P + Up * 107, Honey, 5.f, .27f, 422);
        }
        else if (Move == TEXT("brine"))
        {
            Cue(S::Brine, P, F, Moon, RadiusM > 0 ? RadiusM * 100 : 700, .53f, B.Id, FMath::DegreesToRadians(85.f));
            Spray(Tip, F, TEXT("water"), .76f);
            Flare(Tip, Moon, 2.42f, .18f);
        }
        else if (Move == TEXT("shipbreaker"))
        {
            Sparks(Ground(Tip, 14), Up, 66, 1.38f, Honey);
            Flare(Ground(Tip, 62), Honey, 6.37f, .23f, 293);
            Spray(Ground(Tip, 15), F * .52, TEXT("marble"), 1.24f);
        }
        else if (Move == TEXT("shield_rush") || Move == TEXT("keel_splitter") || Move == TEXT("needle_step"))
        {
            const V At = Move == TEXT("shield_rush") ? Socket(B.Id, TEXT("shield"), Tip) : Tip;
            const Tint Colour = HeroColour(B.Kind);
            Cue(S::Dodge, P + Up * 29, F, Colour, 414, .49f, B.Id);
            Cue(S::Streaks, At, F, Colour, 98, .165f);
            Sparks(At, -F, 14, .64f, Colour);
        }
        else if (Move == TEXT("mirror_guard"))
            Cue(S::Charge, Socket(B.Id, TEXT("shield"), Tip), F, Silver, 62, .24f, B.Id);
        else
        {
            const bool Peal = Move == TEXT("peal");
            const bool Check = Move == TEXT("bell_check");
            const bool Heavy = Move == TEXT("mace_heavy");
            const V At = Peal || Check ? Socket(B.Id, TEXT("shield"), Tip) : Tip;
            const float Range = Peal ? (RadiusM > 0 ? RadiusM * 100 : 700.f) : Check ? 157.f : Heavy ? 240.f : 215.f;
            const float Spread = Peal ? UE_HALF_PI : Heavy ? Tau : FMath::DegreesToRadians(150.f);
            Cue(S::Bell, P, F, Peal || Heavy ? Honey : Mint, Range, Peal ? .51f : .36f, B.Id, Spread);
            Cue(S::Charge, At, F, Mint, Peal ? 72 : 39, .21f);
            Flare(At, Mint, Peal ? 4.57f : 2.37f, .15f);
        }
    }

    // The cone shares the collision origin and range used by the simulation.
    // Its roots converge on the moving nozzle. Burning fronts leave clear paths
    // to the party and punch through around every incoming attack.
    void FShow::Jet(const V& Base, const V& Nozzle, const V& F, float Range, float Spread, float Pressure, float Age)
    {
        const float Span = FMath::DegreesToRadians(Spread);
        const float Length = Range * Sat(.18f + Age * 5.8f);
        const int32 Rays = FMath::Max(5, FMath::RoundToInt((6.f + Spread * .10f) * Density));
        const V Across = Side(F);
        for (int32 K = 0; K < Rays; ++K)
        {
            const float T = K / float(Rays - 1);
            const float S = (T - .5f) * Span;
            const V D = Rotate(F, Across, S);
            const float Dist = Sight(Base, Length, D);
            if (Dist < 43.f) continue;
            // A continuous, irregular lip at the end of the projected fuel.
            // The outer tongues finish early. The hottest roots still reach
            // the simulation's centreline limit without passing through cover.
            const float Bite = Sat((Dist - 145.f) / 240.f) *
                (8 + 30 * Sq(2 * T - 1) + 44 * Sq(Sin(K * Turn + Time * 4.7f)) + 12 * Sin(Time * 9 + K * 4.81f));
            const V End = Ground(Base + D * (Dist - FMath::Max(0.f, Bite)), 41);
            V Mount = Nozzle;
            if (V::DotProduct(Nozzle - Base, D) > Dist) Mount = Along(Base + Up * 78, End, .52f);
            // Track each tongue as it moves between the twelve stations.
            // The faster core shears past the slower edges. A tongue keeps
            // its phase, atlas cycle and motion when the index wraps.
            const float Flow = Time * (24.5f - 5.2f * FMath::Abs(2 * T - 1) + 1.75f * Cos(K * Turn)) + K * .634f;
            const int32 Cycle = FMath::FloorToInt(Flow);
            const float Offset = Flow - Cycle;
            for (int32 I = 0; I < 12; ++I)
            {
                const float Tongue = float((I - Cycle) & 127);
                const float U = (I + Offset) / 12.f;
                const float Flicker = .82f + .18f * Sin(4 * K + 1.2f * Tongue + Time * 18.f);
                const float H = (54 + U * 103) * Flicker;
                const V At = Along(Mount, End, U) + Up * (U * (1 - U) * 54 + 11 * Sin(K * 7 + Tongue + Time * 14))
                           + Across * (14 * U * Cos(Tongue + K * 2 + Time * 19));
                // Pressure decays unevenly as the jet strikes the floor.
                // Advect each curl with its tongue and vary the spread of
                // the root, leaving the faster core tight at the muzzle.
                const float Swell = Sin(6.4f * Time + 2.37f * K + 1.83f * Tongue + 4.81f * U);
                const float Turnover = Sin(9.8f * Time + Turn * Tongue - 1.9f * K);
                const float Disturbance = Sat((U - .13f) * 1.67f);
                const float Curl = (.39f * Swell + .19f * Turnover) * Disturbance;
                const float Travel = (63.f + 42.f * U) * (1.f - Disturbance * (.29f + .28f * Turnover));
                const float DriftLength = FMath::Min(Travel, FMath::Max(0.f, Dist - float(V::DotProduct(At - Base, D))));
                const V Drift = D * DriftLength;
                const float Clear = FMath::Min(ClearView(At, 27, true), ClearView(At + Drift * .41, 27, true));
                float See = Pressure * (.116f + .884f * Clear) * Sat((1 - U) * 8) * Sat(U * 31);
                if (WarningAt(At, 61)) See *= .068f;
                const V Foot = At - Up * (H * .39f);
                const bool Grounded = Foot.Z <= Floor + 8;
                const float Bed = .33f + .12f * Sin(K + Tongue * 1.5f) + (.14f + .086f * Swell) * Disturbance;
                Flame(Grounded ? Ground(Foot) : Foot, H * .89f, H, Tongue + K * 12.71f,
                      See, 2.61f - .23f * Disturbance, Drift, Bed, Grounded, Curl);
                if (U < .59f)
                    Shine(At, H * .61f, Fire, .26f * See);
                else if (Chance(.45f * See))
                    Emit(EFragment::Mist, At + Up * 36, D * 137 + Up * 123, 0x302628, Between(21, 57), .89f, 11);
            }
            if (Chance(6 * Pressure))
                Emit(EFragment::Spark, Along(Mount, End, Rand()), D * Between(410, 650) + Up * Between(58, 208),
                     Honey, Between(1.3f, 2.3f), .45f, 334);
        }
        const float Reach = Sight(Base, Length, F);
        Lamp(Nozzle + F * 21, Fire, Pressure * 3.35f, 247);
        // Warm spill along the exposed barrel catches the cuff and hands.
        const float SideLight = V::DotProduct(Nozzle - Base, Across) < 0 ? -1.f : 1.f;
        const V Collar = Along(Base + Up * 121, Nozzle, .65f) + Across * (SideLight * 39);
        Lamp(Collar, 0xff8b39, Pressure * (5.47f + .41f * Sin(Time * 18.43f)), 249, true);
        Lamp(Base + F * (Reach * .64f) + Up * 85, Fire, Pressure * (4.5f + .33f * Sin(Time * 11)), 377);
    }

    void FShow::Hero(const FVigilBody& B, FTrack& T, const V& P, const V& Base, const V& Tip, int32 Age)
    {
        const FName HeroId = B.IsHero() ? B.Kind : B.EchoOf, A = B.Action;
        const V F = Direction(B.Yaw), X = Side(F);
        const bool Preview = Frame.Phase == TEXT("hub");
        const float Charge = Sat(B.Charge);
        const int32 Elapsed = Age - B.Windup;
        const float Cast = Sat(float(Age) / FMath::Max(1, B.Windup));
        const bool Winding = Elapsed < 0, Active = Elapsed >= 0 && Elapsed < B.Active;
        const bool Guard = A == TEXT("guard") || A == TEXT("guard_hit") || A == TEXT("perfect_guard");
        const bool Loading = A == TEXT("charge") || (Winding && Charge > 0);
        const Tint C = B.IsHero() ? HeroColour(HeroId) : Iris;
        const V Shield = Socket(B.Id, TEXT("shield"), P + Up * 102 + F * 43 - X * 21);
        V Focus = Tip;

        if (A == TEXT("flask"))
        {
            // The weapon leaves the hand during the drink. Glint on the
            // bottle's own lip and avoid a floating pilot light at the chest.
            const V Hand = Socket(B.Id, TEXT("handR"), P + Up * 123);
            const V Lip = Socket(B.Id, TEXT("flask"), Hand + Up * 6.6);
            const V Bulb = Socket(B.Id, TEXT("flaskBase"), Hand);
            const float Lift = Sin(UE_PI * Cast);
            Shine(Bulb, 24, Mint, .54f * Lift);
            Billboard(Hot(Milk, 1.31f * Lift, Star), Lip, 7.4f, 4.5f, Time);
            if (Lift > .62f && Chance(12)) Emit(EFragment::GlowFly, Lip, Up * 37, Mint, 1.6f, .31f, 32);
            T.Charge = T.Full = 0;
            return;
        }
        if (A == TEXT("revive"))
        {
            const V Hand = Socket(B.Id, TEXT("handR"), P + Up * 54 + F * 32);
            for (const auto& Ally : Frame.Bodies)
            {
                if (!Ally.IsHero() || Ally.DownUntil <= Frame.Tick || V::DistSquared2D(Ally.World(), P) > 205 * 205) continue;
                if (Ally.ReviveProgress <= 0) continue;
                const V To = Socket(Ally.Id, TEXT("chest"), Ally.World(.43f));
                for (int32 I = 0; I < 9; ++I)
                {
                    const float U = Frac(Time * 1.6f + I * .1111f);
                    const V D = Rotate(Up, X, U * 1.4f * Tau + Time);
                    const V O = Along(Hand, To, U) + D * (10 * Sin(UE_PI * U));
                    Shine(O, 12, Mint, .86f * Sin(UE_PI * U));
                }
                Lamp(Hand, Mint, 1.28f * Ally.ReviveProgress, 162);
                break;
            }
        }
        const bool Crossbow = B.Build.WeaponSet == TEXT("crossbow");
        const bool Codex = B.Build.WeaponSet == TEXT("codex");
        if (!B.Build.WeaponSet.IsNone()) Focus = Armament(B, T, Base, Tip, Age);
        if (!Preview && !B.Boons.IsEmpty()) Signature(B, T, Base, Tip);
        if (HeroId == TEXT("toxotes") && !Crossbow)
        {
            const bool Roll = A == TEXT("roll_shot");
            const bool Volley = A == TEXT("rain");
            // The rig owns the nock window. Its socket disappears on the
            // release frame, including shots interrupted by a stagger.
            V Nock;
            if (Actors && Actors->Socket(B.Id, TEXT("arrowNock"), Nock) && !Nock.ContainsNaN())
            {
                const V Rest = Socket(B.Id, TEXT("arrowRest"), Socket(B.Id, TEXT("handL"), P + Up * 138 + F * 53));
                const V Axis = Unit(Rest - Nock, F);
                const V Splay = Unit(V::CrossProduct(Up, Axis), X);
                const int32 Count = Roll ? 3 : A == TEXT("shot_3") ? 2 : 1;
                Focus = Nock + Axis * 77;
                T.Muzzle = Focus; T.MuzzleAt = Time;
                for (int32 J = 0; J < Count; ++J)
                {
                    const float Fan = (J - .5f * (Count - 1)) * (Roll ? .12f : .053f);
                    const V Dir = Rotate(Axis, Splay, Fan);
                    Arrow(Nock + Dir * 77, Dir, 77, Volley ? Milk : C, Volley ? Cast : Charge, false);
                }
                if (Loading || Volley)
                {
                    const float Power = Volley ? Cast : Charge;
                    for (int32 I = 0; I < 6; ++I)
                    {
                        const float L = Frac(Time * 2.4f + I / 6.f);
                        const V D = Rotate(Splay, Unit(V::CrossProduct(Splay, Axis), Up), I * Turn + Time * 4);
                        const V Q = Along(Nock, Focus, L) + D * (10 * (1 - L));
                        Beam(Hot(Jewels[I], 2.06f * Power, Foil), Q, Q + Axis * 16, 4, .6f);
                    }
                }
            }
        }
        else if (HeroId == TEXT("kandelaptes"))
        {
            const bool Small = A == TEXT("ember_1") || A == TEXT("ember_2");
            const bool CastFire = Small || A == TEXT("ember_3") || A == TEXT("great_fire");
            const float Wick = Preview ? .72f : 1.f;
            if (!Codex)
            {
                Flame(Tip - Up * 2, 22 * Wick, (33 + 4 * Sin(Time * 8)) * Wick, B.Id, .97f, 2.95f, V::ZeroVector, .48f);
                Shine(Tip + Up * 4, 32 * Wick, Gold, .61f);
                Lamp(Tip, Fire, 1.4f * Wick, 160);
            }
            if (Guard) Glasswork(P + Up * 103 + F * 67, X, Up * 1.16, 66, 12,
                                 A == TEXT("guard") ? Age * Vigil::Dt : .17f, 1, false);
            if (Winding && A == TEXT("raise_dome") && B.IsHero())
                Glasswork(Ground(P), East, South, 500, 500, Age * Vigil::Dt, 1, true);
            if (Winding && A == TEXT("gold_leaf"))
                for (int32 J = 0; J < 10; ++J)
                {
                    const float L = Frac(Time * 1.7f + J * .1f);
                    const V Q = Along(Base, Tip, L) + TurnXY(Time * 8 + J * Turn) * (15 * (1 - L));
                    Shard(Lit(Gold, .82f, .83f), Q, Up * 5, Right * 3.2, F);
                }
            if (!Codex && ((CastFire && Winding) || Loading))
            {
                Focus = Small ? Socket(B.Id, TEXT("handL"), P + Up * 96 - X * 31) : Tip;
                T.Muzzle = Focus; T.MuzzleAt = Time;
                const float Size = Loading ? 7 + 17 * Charge : (Small ? 11 : 18) * Out(Cast);
                if (Size > 1)
                {
                    // A lit staff feeds rising tongues into the cup. Keep
                    // the bronze lip and the spaces between the flames open.
                    const float Fuel = Sat(Size / 24.f);
                    if (!Small)
                    {
                        const V Pole = Unit(Tip - Base, Up);
                        const V Tangent = Unit(V::CrossProduct(Pole, Forward), Right);
                        const V Normal = Unit(V::CrossProduct(Tangent, Pole), F);
                        const int32 Rows = Density < .69f ? 8 : 12;
                        for (int32 I = 0; I < Rows; ++I)
                        {
                            const float S = (I + .4f) / Rows;
                            if (FMath::Abs(S - .629f) < .071f) continue; // Bare grip.
                            const float Flow = Frac(Time * 1.74f - S + .47f * B.Id);
                            const float Weight = Sat((S - 1.f + Fuel) * 6.f) * (.63f + .37f * Sq(Sin(Flow * UE_PI)));
                            const V Away = Rotate(Tangent, Normal, I * Turn + Time * 3.f);
                            const V WickPoint = Along(Base, Tip, S) + Away * 2;
                            const V Drift = Away * (6 + 4 * Weight) + Pole * (14 * Weight);
                            Flame(WickPoint, 15.f + 9.f * Weight, 17.f + Weight * 13, I * 3.7f + B.Id, Weight, 2.05f, Drift, .26f);
                        }
                        Lamp(Along(Base, Tip, .29f), Fire, Fuel * 1.23f, 131);
                    }
                    const int32 Count = Density < .69f ? 5 : 7;
                    for (int32 I = 0; I < Count; ++I)
                    {
                        const float Phase = I * Turn + B.Id * 2.7f;
                        const V D = TurnXY(Tau * I / Count + Time * 2.45f + B.Id);
                        const float Pulse = Sq(Sin(Phase + Time * 4.6f));
                        const V Root = Focus + D * (Size * .48f) - Up * (Size * .27f);
                        const V Drift = D * (Size * (.54f + .42f * Pulse)) + Side(D) * (.42f * Size);
                        Flame(Root, Size * (1.08f + .52f * Pulse), Size * (1.48f + Pulse), Phase,
                              .91f, 2.07f, Drift, .34f);
                    }
                    Shine(Focus + Up * 4, 1.89f * Size, Fire, .26f);
                    if (Chance(25 * Fuel))
                        Emit(EFragment::Spark, Focus + TurnXY(Tau * Rand()) * Size * .55,
                             Up * Between(102, 239) + F * 28, Fire, 1.23f, .48f, 176);
                    Lamp(Focus + Up * 24, Fire, 1.07f + Fuel * 2.31f, 163 + Size * 4);
                }
            }
            if (A == TEXT("spill_oil") && (Winding || Elapsed < 4))
            {
                const float Front = Sat(Cast * 1.07f);
                V Last = Tip;
                for (int32 J = 1; J <= 21; ++J)
                {
                    const float U = Front * J / 21.f;
                    const V Q = Along(Tip, T.Target, U) + Up * (U * (1 - U) * 537) + X * (8 * Sin(U * 8 + Time * 3));
                    const float D = Sin(U * 4.7f + Time * 19);
                    if (U >= Sat(1 + Elapsed / 6.f))
                    {
                        Beam(Glass(0x241824, .83f, 1.38f, Ribbon), Last, Q, 15 + 4 * D);
                        Beam(Hot(Iris, .84f, Ripple), Last + Right * 4, Q + Right * 4, 3.7f);
                        if (Chance(1.43f)) Emit(EFragment::Ichor, Q, Unit(Q - Last) * 269, 0x251b2c, 2.3f, .42f);
                    }
                    Last = Q;
                }
            }
        }
        else if (HeroId == TEXT("alchemist"))
        {
            const bool Pressurised = Time < T.Ready;
            const bool Jetting = A == TEXT("wildfire");
            // The two reservoirs feed the ordinary trigger. The heavy pot
            // and the two dedicated skills keep their own ingredients.
            const bool Wet = BrineSelected(B);
            const bool Water = A == TEXT("brine") ||
                (Wet && !Jetting && A != TEXT("fire_pot") && A != TEXT("charge"));
            const float Pilot = Pressurised ? 1.21f : .73f;
            const Tint Heat = Water ? Moon : Fire;
            const V Bore = Unit(Tip - Base, F);
            const float Gain = Pilot + (Winding ? Cast : 0) + Charge;
            Shine(Tip, 16.f * Gain, Heat, .67f * Gain);
            if (!Water) Flame(Tip - Up * 2, 9 * Gain, 13 * Gain, B.Id, .91f, 2.39f, Bore * 12, .47f);
            else
            {
                const V BeadAt = Tip + Bore * 3 - Up * (2.1f + 1.21f * Sin(Time * 7.2f));
                Beam(Glass(0x44bed1, .76f, 1.36f, Ripple), Tip, BeadAt, 4 * Gain, 6.1f * Gain);
                Shine(BeadAt, 6.4f * Gain, Moon, 1.37f);
                if (Chance(2.91f * Gain)) Emit(EFragment::Splash, BeadAt, Bore * 19, Mint, 1.71f, .51f);
            }
            if (Pressurised || Winding)
            {
                Lamp(Tip, Heat, 1.1f * Gain, 141);
                if (Chance(24))
                {
                    if (Water) Emit(EFragment::Splash, Tip, Bore * 89 + Up * 27, Moon, 1.44f, .26f);
                    else Sparks(Tip, Bore * .4, 1, .24f, Heat);
                }
            }
            if (!B.IsHero() && A == TEXT("jet_1") && Active)
            {
                if (Wet)
                {
                    const V End = Ground(P, float(Tip.Z) - Floor) + F * Sight(P, 800, F);
                    if (V::DotProduct(End - Tip, F) > 0) BrineJet(Tip, End, 1, B.Id);
                }
                else Jet(P, Tip, F, 800, 6, 1, .3f);
            }
            if (Jetting && Active)
                Jet(P, Tip, F, 900, B.Build.Talents.Contains(TEXT("sun_fountain")) ? 64 : 40,
                    .91f + .09f * Cos(Elapsed * Tau / 12), Elapsed * Vigil::Dt);
        }
        else if (HeroId == TEXT("martim"))
        {
            const bool Rush = A == TEXT("shield_rush"), Harvest = A == TEXT("harvest");
            if (Winding && (Rush || Harvest || A == TEXT("plant_standard")))
            {
                const V Q = Rush ? Shield : Tip;
                Shine(Q, 36 + Cast * 33, Gold, Cast * 1.37f);
                if (Chance(44))
                    Emit(EFragment::Leaf, Q + X * Between(-31, 31) - Up * 42, F * 31 + Up * 193, Gold, 3, .49f, 112);
            }
            if (Rush && Active)
            {
                for (int32 J : {-1, 1})
                {
                    const V Q = Shield + X * (J * 38);
                    Beam(Hot(Gold, 1.67f, Ribbon), Q, Q - F * 163 + X * J * 21, 26, 3, 1, 0);
                }
                if (Chance(55)) Sparks(Ground(Shield, 12), -F, 5, .54f);
            }
        }
        else if (HeroId == TEXT("varangian"))
        {
            if ((A == TEXT("iron_oath") && Winding) || Time < T.Iron)
            {
                const float Strength = Time < T.Iron ? Sat((T.Iron - Time) * 2) : Cast;
                for (int32 J : {-1, 1})
                {
                    const V Palm = Socket(B.Id, J > 0 ? TEXT("handR") : TEXT("handL"), P + Up * 95 + X * J * 35);
                    Circle(Hot(Honey, Strength * 1.81f, Foil), Palm, 14, 4.8f, Time * J, 5.48f, X, Up);
                    Shine(Palm, 27, Copper, Strength * .71f);
                }
                if (Chance(23)) Emit(EFragment::Spark, Tip, Up * 147 - F * 38, Honey, 1.14f, .61f, 226);
            }
            if (A == TEXT("keel_splitter") && Active && Chance(61))
                Sparks(Ground(Tip, 14), -F, 6, .71f, Copper);
            if (A == TEXT("shipbreaker") && Winding)
                Shine(Tip, 73 * Cast, Honey, 1.93f * Cast);
        }
        else if (HeroId == TEXT("spatharios"))
        {
            if (A == TEXT("mirror_guard") && (Active || Winding))
            {
                const float Life = Cast * Sat((B.Active - Elapsed) / 5.f);
                for (int32 J = 0; J < 10; ++J)
                {
                    const V D = TurnXY(J * Tau * .1f + Time * 2.3f);
                    const V Q = P + D * (83 * Cast) + Up * (100 + 16 * Sin(J * 7 + Time * 5));
                    // Silver the cut perimeter only. The four clear central
                    // facets are single-sided sheets, so ten moving mirrors
                    // leave the fighter's hands and the incoming blade visible.
                    const V Cut = Side(D) * 14;
                    const V Corners[] = { Q + Up * 47, Q + Cut - Up * 6, Q - Up * 47, Q - Cut + Up * 7 };
                    const V Peak = Q + D * 6;
                    const float Glint = Sq(Sat(float(V::DotProduct(D, Unit(Camera - Q))) * .9f + .14f));
                    for (int32 K = 0; K < 4; ++K)
                    {
                        const V From = Corners[K], To = Corners[(K + 1) % 4];
                        const bool LitSide = K == 0 || K == 3;
                        Tri(Glass(LitSide ? Silver : 0x354c72, Life * (LitSide ? .102f : .074f), 1.05f),
                            From, To, Peak);
                        Beam(Glass(0x263d65, Life * .72f, .84f), From, To, 1.91f, 1.22f);
                        Beam(Hot(LitSide ? Moon : Silver, Life * (1.29f + .76f * Glint), Stroke), From, To,
                             LitSide ? 2.55f : 1.66f, 1.23f);
                    }
                    if (Glint > .52f)
                        Billboard(Hot(Milk, Life * Glint * 1.81f, Star), Corners[0], 4.6f, 7.7f, Time * .51f);
                }
                Circle(Hot(Silver, Life * 1.26f, Stroke), Shield, 22, 3.f, Time * 3, 5.61f, X, Up);
            }
            if (A == TEXT("silk_cut") && (Winding || Active || (Elapsed >= 0 && Elapsed < B.Active + 7)))
            {
                // Catch the real moving edge and preserve the sabre profile
                // as the much larger silk ribbons run out to their victims.
                const V Hand = Socket(B.Id, TEXT("handR"), Along(Base, Tip, .21f));
                const V Start = Along(Hand, Tip, .12f), Curve = Along(Start, Tip, .68f) + Up * 2;
                const float Gleam = Winding ? Cast : Sat((B.Active + 7 - Elapsed) / 7.f);
                Beam(Glass(Lapis, .81f * Gleam, 1.24f), Start, Curve, 6, 5.4f);
                Beam(Glass(Lapis, .81f * Gleam, 1.24f), Curve, Tip, 5.4f, 1.6f);
                Beam(Hot(Pearl, 2.5f * Gleam, Stroke), Start, Curve, 7.2f, 6.4f);
                Beam(Hot(Pearl, 2.5f * Gleam, Stroke), Curve, Tip, 6.4f, 2.1f);
                Shine(Tip, 17, Silver, 1.21f * Gleam);
            }
            if (A == TEXT("needle_step") && Active)
                Beam(Hot(Moon, 1.43f, Ribbon), Tip, Tip - F * 255, 9, .8f, 1, 0);
        }
        else if (HeroId == TEXT("melodos"))
        {
            const bool Chant = A == TEXT("vespers") || A == TEXT("great_bell") || A == TEXT("peal");
            if (Chant && Winding)
            {
                const Tint GlowColour = A == TEXT("vespers") ? Mint : Honey;
                const float R = (1 - Cast) * 62 + 7;
                Circle(Hot(GlowColour, 1.38f, Stroke), Shield, R, 5.5f);
                Circle(Hot(Milk, 1.3f, Stroke), Shield, R * .73f, 2.5f, 0, Tau, X, Up);
                Beam(Hot(GlowColour, Cast * 1.47f, Foil), Tip, Shield, Cast * 7);
                Lamp(Shield, GlowColour, Cast * 2.24f, 168);
            }
        }
        if (Charge >= 1 && T.Charge < 1)
        {
            T.Full = Time;
            Cue(ESign::Charge, Focus, F, C, 61, .26f);
            Flare(Focus, C, 3.2f, .14f);
            Sparks(Focus, Up * .31, 18, .59f, C);
        }
        if (Loading && Charge > 0)
        {
            const bool ChargingStaff = HeroId == TEXT("kandelaptes");
            if (!ChargingStaff) Shine(Focus, 21 + Charge * 34, C, .85f * Charge);
            if (Charge >= 1)
            {
                T.Full = Time;
                if (!ChargingStaff) Billboard(Hot(Milk, 2.16f, Star), Focus, 21, 13, Time * .9f);
            }
            if (!ChargingStaff && Chance(44 * Charge))
            {
                const V D = Rotate(Right, Up, Rand() * Tau);
                Emit(EFragment::GlowFly, Focus + D * 32, D * -183, C, 2.73f, .18f, 0);
            }
        }
        T.Charge = Charge;
    }
}
