namespace VigilFX
{
    inline bool ReflectedOnly(const FVigilFrame& Frame, const FVigilBody& B)
    {
        return !B.IsHero() && B.Action == TEXT("spawn") && Frame.State == TEXT("drowned") &&
               Frame.Tick - B.ActionTick < 48;
    }

    void FShow::SplashAt(const FVigilBody& B, const V& At, const V& Dir, bool Fast)
    {
        if (B.Kind == TEXT("porphyry_empress") && B.Variant != 0) return;
        const V Q = Ground(At);
        Cue(ESign::Ripple, Q, Dir, Moon, B.IsBoss() ? 155 : 78, .64f);
        for (int32 J = 0; J < (Fast ? 14 : 5) * Density; ++J)
        {
            const V U = TurnXY(Turn * J);
            Emit(EFragment::Splash, Q + U * 9, (U - Dir) * Between(47, 116) + Up * Between(92, Fast ? 249 : 144),
                 Moon, Between(.86f, 2.48f), .51f);
        }
    }

    void FShow::PartyMarker()
    {
        // Identical fighters can overlap on the shoulder camera. A broken
        // enamel ring picks out your feet without suggesting a damage radius.
        const FVigilBody* Me = Frame.Local();
        if (!Me || !Me->IsHero() || !Me->Live() || !Frame.Fighting()) return;
        const bool Matching = Frame.Bodies.ContainsByPredicate([Me](const FVigilBody& Ally)
        {
            return Ally.Id != Me->Id && Ally.Kind == Me->Kind && (Ally.Live() || Ally.DownUntil > 0);
        });
        if (!Matching) return;
        const V P = Ground(Me->World(), .27f);
        const V Facing = Unit(Flat(Camera - P, 0), -Direction(Me->Yaw)), Across = Side(Facing);
        const FBrush Dark = Glass(0x0a2027, .84f, .71f), Enamel = Glass(Mint, .79f, 1.11f);
        constexpr float R = 56;
        for (int32 J : {-1, 1})
        {
            const V Y = Across * J;
            Circle(Dark, P, R, 5.9f, .15f, 2.35f, Facing, Y, .45f, 29);
            Circle(Enamel, P, R, 2.7f, .15f, 2.35f, Facing, Y, .54f, 29);
            Circle(Hot(Mint, .43f, Stroke), P, R, 4.1f, .15f, 2.35f, Facing, Y, .54f, 29);
        }
        const V Pin = P + Facing * R;
        Patch(Dark, Pin - Facing * 11, Pin + Across * 7, Pin + Facing * 7, Pin - Across * 7);
        Patch(Enamel, Pin - Facing * 8, Pin + Across * 5, Pin + Facing * 5, Pin - Across * 5);
    }

    void FShow::Contacts(const FVigilBody& B)
    {
        if (B.Out || B.RungOut || ReflectedOnly(Frame, B)) return;
        const float Surface = Floor - 1.6f;
        const V P = B.World(), F = Direction(B.Yaw);
        // The projected gold image lies on the water. Keep it outside the
        // planar capture. The real queen's body still appears in that view.
        if (B.Kind == TEXT("porphyry_empress") && B.Live() && !B.Variant && Frame.Phase != TEXT("hub") &&
            Frame.VictorySeconds < 0.f)
            QueenReflection(B, P, Ground(P), F);
        const bool Alive = B.Live() || B.DownUntil;
        const float Age = Frame.Tick - B.DeathTick + Frame.PoseFraction;
        const float Fade = Alive ? 1 : B.IsHero() ? Sat(1 - Age / 64.f) : 1 - Ease(Sat((Age - 51) / 30.f));
        if (Fade <= .005f) return;
        if (!Alive && !B.IsHero() && Frame.VictorySeconds >= 0.f) FallContacts(B, Age, Fade);
        if (B.Kind == TEXT("sounder"))
        {
            const V Keel = Flat(Socket(B.Id, TEXT("keel"), P), Surface + .41f);
            Panel(Glass(0x121018, .67f * Fade, .39f, Shadow), Keel, Side(F) * 109, F * 168);
            return;
        }
        if (B.Kind == TEXT("practice_post"))
        {
            // A single stone plinth carries both uprights. Do not paint
            // separate shoe impressions or footfall splashes under it.
            const V Plinth = Flat(P, Surface + .43f);
            Sheet(Glass(0x180d0a, .52f, .74f, Halo), Plinth, 68);
            Sheet(Glass(0x150b07, .91f, .48f, Shadow), Plinth, 45);
            return;
        }
        if (!Actors && Frame.DawnSeconds < 0.f && Frame.VictorySeconds < 0.f) return;
        const bool Horse = B.Kind == TEXT("quadriga"), Hound = B.Kind == TEXT("gilt_hound");
        const bool Boss = B.IsBoss() && B.Kind != TEXT("echo");
        const float Shade = Fade * (1 - .45f * Sat(Surface * .1f));
        if (Shade <= .005f) return;
        const auto Mark = [&](const V& At, const V& Axis, float Wide, float Long, float Alpha)
        {
            if (Alpha <= .005f) return;
            Panel(Glass(0x160d08, Alpha * Shade, .81f, Halo), Flat(At, Surface + .43f), Side(Axis) * Wide, Axis * Long);
        };
        const float Radius = Boss ? 225 : Hound ? 75 : 107.5f;
        Mark(P, F, Radius, Radius, .58f * Sat(1 - B.Y));
        if (!Actors) return;
        auto& T = State.Trails.FindOrAdd(B.Id);
        const int32 Last = T.Grounded;
        const V Motion = Flat(P - T.LastPos, 0);
        const bool Near = Time - T.Last < .119f && Motion.SizeSquared() < 90 * 90;
        const bool CanSplash = Frame.DawnSeconds < 0.f && Frame.VictorySeconds < 0.f && Near && Surface > 1 && B.Live() &&
                               B.Action != TEXT("spawn") && Time - T.WakeAt > .091f;
        const int32 Count = Horse ? 6 : Hound ? 4 : 2;
        static const FName Feet[] = {TEXT("footL"), TEXT("footR"), TEXT("hindL"), TEXT("hindR"), TEXT("wheelL"), TEXT("wheelR")};
        static const FName Toes[] = {TEXT("toeL"), TEXT("toeR")};
        T.Grounded = 0;
        for (int32 I = 0; I < Count; ++I)
        {
            V Joint, End = V::ZeroVector;
            if (!Actors->Socket(B.Id, Feet[I], Joint) || Joint.ContainsNaN()) continue;
            const bool Wheel = I > 3;
            const bool Toe = !Horse && !Hound && I < 2 && Actors->Socket(B.Id, Toes[I], End) && !End.ContainsNaN();
            const float Neutral = Horse ? (Wheel ? 123.8f : FMath::CountBits(uint32(B.Variant & 15)) >= 3 ? 29.84f : 37.3f)
                                : Hound ? 5.f : Boss ? 26.f : Toe ? 6.f : 22.f;
            const V Axis = Toe ? Unit(Flat(End - Joint, 0), F) : F;
            const V Center = Toe ? (Joint + End) * .5 : Joint;
            const float Foot = float(Toe ? FMath::Min(End.Z, Joint.Z - 7.5) : Joint.Z) - Neutral;
            const float Lift = FMath::Max(0.f, Foot - Surface);
            const float Width = (Horse ? (Wheel ? 37.f : 49.f) : Hound ? 18.5f : Boss ? 86.f : Toe ? 31.5f : 56.f) + Lift * .28f;
            Mark(Center, Axis, Width, Width * (Wheel ? 2.1f : Toe ? 1.51f : 1.14f), .96f * Sat(1 - Lift * (Boss ? .015f : .036f)));
            // In deep water the shoe never completely clears the surface.
            // Trigger on contact with the paving beneath it, with hysteresis.
            const int32 Bit = 1 << I;
            if (Foot < ((Last & Bit) ? 9 : 4))
            {
                T.Grounded |= Bit;
                if (CanSplash && !(Last & Bit) && !Wheel && Motion.SizeSquared() > .1 && Time > T.WakeAt + .091f)
                {
                    SplashAt(B, Center, Unit(Motion, F), Sq(B.Vx) + Sq(B.Vz) > Sq(6.7f));
                    T.WakeAt = Time; T.Wake = 0;
                }
            }
        }
    }

    void FShow::Conditions(const FVigilBody& B, FTrack& Track, const V& P, const V& Chest, const V& Head, float H)
    {
        using namespace VigilCondition;
        using K = EFragment;
        const int32 Flags = B.Conditions;
        const float R = FMath::Clamp(B.Radius * 83, 22.f, 97.f);
        const float Phase = B.Id * 1.37f;
        const V F = Direction(B.Yaw);
        if (Flags & Burning)
        {
            const int32 N = B.IsBoss() ? 11 : 5;
            const float HeightScale = ForegroundFire(P);
            for (int32 I = 0; I < N; ++I)
            {
                const V D = Rotate(F, Side(F), I * Turn + Phase);
                V Q = Along(P, Chest, .47f + .44f * Sq(Sin(I * 32))) + D * R * (B.IsHero() ? .43 : .68);
                const float Scale = FMath::Min(1.65f, .0071f * H) * (1.f + .26f * Sin(I + Time * 8));
                float Width = 38 * Scale, Height = 56 * Scale * HeightScale, Opacity = B.IsHero() ? .51f : .8f;
                SleeveFire(P, Q, Height, Width, Opacity);
                Flame(Q, Width, Height, Phase + I, Opacity, 2.36f,
                      D * 16 - V(B.Vz, -B.Vx, 0) * 3.7, .26f);
                if (!(I & 1)) Shine(Q + D * 5, 26 * Scale, Fire, .39f);
            }
            Lamp(Chest + Right * R, Fire, 2.3f, 167 + R);
            if (Chance(26)) Emit(K::Spark, Chest + TurnXY(Rand() * Tau) * R, Up * 182, Gold, 1.2f, .49f, 45);
        }
        if (Flags & (Soaked | Oiled | Bleeding))
        {
            if (Chance((Flags & Soaked) ? 26 : 8))
            {
                const V D = TurnXY(Rand() * Tau);
                const bool Wet = (Flags & Soaked) != 0;
                Emit(Wet ? K::Splash : K::Ichor, Along(Chest, Head, Rand() * .46f) + D * R, D * 32 - Up * 61,
                     Wet ? Moon : (Flags & Bleeding) ? Blood : 0x271f38, Between(.94f, 2.55f), .62f);
            }
        }
        if (Flags & (Leafed | Gilded))
        {
            const int32 Count = (Flags & Leafed) ? 17 : 7;
            for (int32 I = 0; I < Count; ++I)
            {
                const float A = Time * 1.17f + I * Turn;
                const V D = TurnXY(A);
                const V Q = Chest + D * (R * 1.14) + Up * (H * .31f * Cos(I * 7.01f + Time * 1.73f));
                const float Size = 1.7f + 2.15f * Sq(Sin(A * 3));
                Panel(Lit(Gold, .75f, .58f, Metal), Q, Side(D) * Size, (Up + D * Cos(Time * 8 + I)) * Size);
                if (I % 3 == 0) Shine(Q, 16, Gold, .48f);
            }
        }
        if (Flags & Rung)
        {
            const float Beat = Frac(Time * 1.3f + Phase);
            Circle(Hot(Honey, 1.38f * (1 - Beat), Stroke), Head + Up * (H * .12f), R * (.62f + Beat), 5.3f);
        }
        if (Flags & Shielded)
        {
            for (int32 J = 0; J < 5; ++J)
            {
                const V D = TurnXY(Tau * J * .2f + Phase - Time * 1.68f);
                const V A = Chest + D * (R * 1.28f);
                Shard(Glass(B.IsHero() ? Gold : Iris, .48f, 1.47f, Vein + J % 4), A, Up * (H * .18f),
                      Side(D) * (R * .29f), D * 5.7, true);
            }
        }
        if ((Flags & VigilCondition::Standard) && Chance(8))
            Emit(K::Leaf, Ground(P, 12) + TurnXY(Rand() * Tau) * R, Up * 122, Gold, 2.1f, .97f, 41);
        if (Flags & Marked)
        {
            // The health bar sits 22 cm above the crown. Raise the lid along
            // the camera plane to keep a readable gap above its status icons.
            const V At = B.World(B.Height + .22f);
            const float Depth = FMath::Max(0.f, float(V::DotProduct(At - Camera, Forward)));
            const float Scale = VigilEffectPlacement::EyeScale(Depth);
            const float Gap = VigilEffectPlacement::EyeGap(Depth);
            const V O = At + Vertical * (Gap + VigilEffectPlacement::EyeBob * Sin(Time * 3));
            Track.Eye = O;
            if (Track.MarkAt < 0)
            {
                Track.MarkAt = Time;
                if (Time - State.TransferTime < .34f && V::DistSquared2D(State.TransferPoint, O) < 1220 * 1220)
                {
                    Cue(ESign::Relay, State.TransferPoint, F, Gem, 47, .31f, B.Id);
                    Track.MarkAt += .14f;
                    State.TransferTime = -1;
                }
            }
            const float Open = Out((Time - Track.MarkAt) * 7);
            const bool Broken = Track.Cracked >= 0;
            const float Crack = Broken ? Out((Time - Track.Cracked) * 7) : 0;
            const float S = Scale * VigilEffectPlacement::EyeHalfWidth * (.83f + Open * .17f) * (1 - Crack * .18f);
            for (int32 J : {-1, 1})
            {
                V A = O - Right * S;
                for (int32 I = 1; I <= 12; ++I)
                {
                    const float T = I / 12.f;
                    const V Q = O + Right * ((2 * T - 1) * S) + Vertical * (J * Sin(T * UE_PI) * S * .46 * Open);
                    Tri(Glass(0x0a1843, .92f), O, A, Q);
                    Beam(Hot(Gold, 2.41f, Stroke), A, Q, 5.4f * Scale);
                    if (I % 2) Panel(Lit(Honey, .61f, 1.83f), Q + Vertical * (J * 3.6f * Scale),
                                     (Right + Vertical * .41) * (1.75f * Scale), Vertical * (1.3f * Scale));
                    A = Q;
                }
            }
            Billboard(Glass(Broken ? Lapis : Gem, Open, 1.9f, Bead), O, .59f * S, .59f * S * Open);
            Billboard(Hot(Milk, Broken ? 1.2f : 2.83f, Star), O, .24f * S, .51f * S * Open);
            if (Broken)
                for (int32 J = 0; J < 3; ++J)
                {
                    const V D = Rotate(Right, Vertical, J * Turn + .2f);
                    const V E = O + D * (.16f * S) + Vertical * 2;
                    Beam(Hot(Moon, 1.67f), O, E, 1.4f);
                    Beam(Hot(Moon, 1.67f), E, O + D * (.39f * S * Crack), 1.f);
                }
            Shine(O, S * 1.4f, Lapis, Open * .67f);
        }
        if (Flags & Pinned)
        {
            for (int32 J : {-1, 1})
            {
                const V D = F * .54 + Side(F) * J;
                Beam(Hot(Gem, 1.34f, Foil), Along(P, Chest, .79f), Ground(P - D * (R * 1.41f)), 4.6f, 2.1f);
            }
        }
    }

    // The twelve irons lying between the Warden's feet and the anchor
    // take damage. The chain rising inside the red disc is a separate hit.
    // Trace the upper edge of each posed link, including pitch and roll.
    static void TautChain(FShow& View, const FVigilBody& B, float Age)
    {
        struct FLinkNames { FName Middle, End, Face; };
        static const FLinkNames Pins[] =
        {
            {TEXT("tipLink0"), TEXT("tipEnd0"), TEXT("tipFace0")},
            {TEXT("tipLink1"), TEXT("tipEnd1"), TEXT("tipFace1")},
            {TEXT("tipLink2"), TEXT("tipEnd2"), TEXT("tipFace2")},
            {TEXT("tipLink3"), TEXT("tipEnd3"), TEXT("tipFace3")},
            {TEXT("tipLink4"), TEXT("tipEnd4"), TEXT("tipFace4")},
            {TEXT("tipLink5"), TEXT("tipEnd5"), TEXT("tipFace5")},
            {TEXT("tipLink6"), TEXT("tipEnd6"), TEXT("tipFace6")},
            {TEXT("tipLink7"), TEXT("tipEnd7"), TEXT("tipFace7")},
            {TEXT("tipLink8"), TEXT("tipEnd8"), TEXT("tipFace8")},
            {TEXT("tipLink9"), TEXT("tipEnd9"), TEXT("tipFace9")},
            {TEXT("tipLink10"), TEXT("tipEnd10"), TEXT("tipFace10")},
            {TEXT("tipLink11"), TEXT("tipEnd11"), TEXT("tipFace11")}
        };
        constexpr Tint Frost = 0x83dfff;
        const V Ground = B.World(), F = Direction(B.Yaw);
        const float Beat = Sq(Sq(.5f + .5f * Cos(Age * 5.36f)));
        V Pulse = V::ZeroVector;
        float Best = -1;
        for (int32 I = 0; I < 12; ++I)
        {
            const auto& Pin = Pins[I];
            const V P = View.Socket(B.Id, Pin.Middle, Ground);
            const V Long = View.Socket(B.Id, Pin.End, P) - P;
            const V Wide = View.Socket(B.Id, Pin.Face, P) - P;
            // Skip hidden or not-yet-streamed links. The end socket is
            // 29.5 cm from the pivot before the longitudinal stretch.
            if (Long.SizeSquared() < 100 || Wide.SizeSquared() < 4) continue;
            const V Axis = Unit(Long, F), Across = Unit(Wide, Side(F));
            const V Normal = Unit(V::CrossProduct(Axis, Across), Up);
            const V Eye = Unit(View.Camera - P, Up);
            const float Wave = Sq(Sat(Cos(I * .77f + Age * 5.36f)));
            const float Gain = 1.15f + .78f * Wave;
            const int32 Count = View.Frame.Quality ? 32 : 16;
            V Previous = V::ZeroVector;
            float Before = 0;
            for (int32 J = 0; J <= Count; ++J)
            {
                // The same centreline and tube diameter as the authored
                // 32-row Warden mesh. The seam closes on row zero.
                const int32 Row = (J * (32 / Count)) & 31;
                const auto* Ring = HarbourIron::Fine + Row * 10;
                const V Pivot = P + Long * ((Ring[0].X + Ring[5].X) / 59000.)
                                  + Across * ((Ring[0].Y + Ring[5].Y) / 2000.);
                const V Radius = Unit(Axis * Ring->NX + Across * Ring->NY, Across);
                const V Toward = Eye + Up * .78;
                const V Top = Unit(Radius * V::DotProduct(Toward, Radius)
                                 + Normal * V::DotProduct(Toward, Normal), Up);
                V Spot = Pivot + Top * 6.83;
                const float Above = Sat(float(Spot.Z - View.Floor + 4.7) * .19f);
                Spot.Z = FMath::Max(Spot.Z, double(View.Floor) + .64);
                const float Shine = Above * (.58f + .42f * Sat(float(Top.Z)));
                if (J && (Before > .01f || Shine > .01f))
                    View.Beam(Hot(Frost, Gain, Stroke), Previous, Spot, 4.92f, -1, Before, Shine);
                if (I == 1 || I == 2)
                {
                    const float Score = float(Spot.Z + V::DotProduct(Eye, Spot - P) * .34) + (I == 1 ? 17 : 0);
                    if (Above > .72f && Score > Best) { Pulse = Spot; Best = Score; }
                }
                Previous = Spot;
                Before = Shine;
            }
        }
        if (Best < 0) return;
        const V Point = Pulse + Up * 1.1;
        View.Shine(Point, 14 + Beat * 19, Frost, .88f + 1.49f * Beat);
        View.Billboard(Hot(Pearl, 1.9f + 2.05f * Beat, Star), Point, 8 + 11 * Beat, 12 + 12 * Beat, .23f);
        View.Lamp(Point + Up * 15, Frost, 1.44f + .76f * Beat, 139);
    }

    void FShow::Creature(const FVigilBody& B, const V& P, const V& Chest, const V& Head, int32 Age)
    {
        const FName Kind = B.Kind, A = B.Action;
        const V F = Direction(B.Yaw), X = Side(F), G = Ground(P);
        const int32 Elapsed = Age - B.Windup;
        const bool Active = Elapsed >= 0 && Elapsed < B.Active;
        const float Wind = Sat(float(Age) / FMath::Max(1, B.Windup));
        const float Act = Sat(float(Elapsed) / FMath::Max(1, B.Active - 1));
        const float Clock = Elapsed * Vigil::Dt;
        if (Kind == TEXT("keeper"))
        {
            KeeperBody(B, Age);
        }
        else if (Kind == TEXT("horologist"))
        {
            HourBody(B, Age);
        }
        else if (Kind == TEXT("sounder"))
        {
            SounderBody(B, Age);
        }
        else if (Kind == TEXT("bellfounder"))
        {
            FoundryBody(B, Age);
        }
        else if (Kind == TEXT("cinder_archer") && A == TEXT("arrow") && Elapsed < 0)
        {
            // This rig carries its own arrow throughout the draw.
            const V ArrowPoint = Socket(B.Id, TEXT("arrowTip"), Socket(B.Id, TEXT("handL"), Chest + F * 56) + F * 25);
            if (auto* Track = State.Trails.Find(B.Id))
            {
                Track->Muzzle = ArrowPoint;
                Track->MuzzleAt = Time;
            }
            Flame(ArrowPoint - Up * 4, 16 + 16 * Wind, 18 + 29 * Wind, B.Id, .92f, 2.99f, V::ZeroVector, .26f);
            Shine(ArrowPoint, 43, Fire, .82f + .5f * Wind);
            Lamp(ArrowPoint, Fire, 1.87f * Wind, 164.f);
        }
        else if (Kind == TEXT("gilt_hound") && A == TEXT("leap"))
        {
            if (Active && Chance(62))
                Emit(EFragment::Leaf, Chest + X * Between(-26, 26), -F * 231 + Up * 58, Honey, 2.63f, .38f, 418);
            if (Elapsed < 0) Shine(Head, Wind * 41, Honey, .73f * Wind);
        }
        else if (Kind == TEXT("chain_warden"))
        {
            if (A == TEXT("anchor"))
            {
                const V End = G + F * 400;
                if (Active)
                {
                    TautChain(*this, B, Clock);
                    for (int32 I = 0; I < 13; ++I)
                    {
                        const V D = TurnXY(I * Turn + B.Id);
                        const float Phase = Frac(.77f * Clock + I * .34f);
                        const float R = 145 + (1 - Phase) * 630;
                        const V Start = G + D * R;
                        Beam(Hot(Moon, .64f * Sin(Phase * UE_PI), Ripple), Start, Start + D * 132, 19, 2,
                             1, 0, true);
                    }
                }
                else if (Elapsed < 0)
                    Beam(Hot(Honey, 1.18f * Wind, Foil), Chest, End, 7, 2);
            }
            if (Active && (A == TEXT("sweep_high") || A == TEXT("sweep_low")))
            {
                const bool Low = A == TEXT("sweep_low");
                const float Angle = (Low ? 1 : -1) * FMath::DegreesToRadians(200.f) * (.5f - Act);
                const V D = Rotate(F, X, Angle);
                const float Span = Sight(P, 680, D);
                const V Q = G + Up * ((Low ? 36 : 158) + 11 * Sin(Act * UE_PI));
                const V Outer = Q + D * Span;
                Beam(Hot(Moon, 1.64f, Foil), Q + D * 105, Outer, 8, 16);
                Beam(Hot(Moon, .56f, Ripple), G + D * 103, Ground(Outer), 4, 32, 1, 1, true);
                if (Low && Chance(63)) Spray(Ground(Outer, 7), Side(D) * -.54, TEXT("water"), .42f);
            }
        }
        else if (Kind == TEXT("bronze_sentinel"))
        {
            if (!B.Trait.IsNone())
            {
                for (int32 J : {-1, 1})
                {
                    const V Q = Chest + X * (J * 51);
                    if (B.Trait == TEXT("oiled"))
                        Flame(Q, 26, 49, B.Id + J, .77f, 1.67f);
                    else if (B.Trait == TEXT("hollow"))
                        Circle(Hot(Honey, .8f, Stroke), Q, 17, 4, 0, Tau, F, Up);
                    else if (B.Trait == TEXT("twinned"))
                        Shard(Glass(Moon, .56f, 1.17f, Vein), Q, Up * 25, F * 12, X * 6, true);
                }
            }
            if (Active && (A == TEXT("chain_1") || A == TEXT("chain_2")))
                Circle(Hot(Copper, 1.78f * (1 - Act), Foil), G + Up * 69, 280 * Out(Act), 18,
                       -B.Yaw - 1.135f, 2.27f);
            if (Active && A == TEXT("chain_3"))
                Beam(Hot(Honey, 1.29f * (1 - Act), Foil), G, G + F * (340 * Out(Act)), 17, 79, 1, 1, true);
        }
        else if (Kind == TEXT("lamp_moth"))
        {
            if (A == TEXT("drink") && Elapsed < 0)
            {
                V SocketLamp = LampSite(0);
                for (int32 I = 1; I < 12; ++I)
                    if (V::DistSquared2D(P, LampSite(I)) < V::DistSquared2D(P, SocketLamp))
                        SocketLamp = LampSite(I);
                for (int32 J = 0; J < 3; ++J)
                {
                    V Prev = SocketLamp;
                    for (int32 I = 1; I <= 28; ++I)
                    {
                        const float U = I / 28.f;
                        const float Roll = 1.71f * Tau * U - 8.f * Time + J * Tau / 3;
                        const V Q = Along(SocketLamp, Chest, U) + TurnXY(Roll) * (34 * Sin(U * UE_PI));
                        Beam(Hot(J ? Gold : Iris, (.44f + Wind) * .76f, Ribbon), Prev, Q, 6);
                        if (I % 6 == 0) Shine(Q, 17, Milk, Wind);
                        Prev = Q;
                    }
                }
                Lamp(Chest, Honey, 2.4f * Wind, 231);
            }
            else if (A == TEXT("enshroud"))
            {
                Shine(Chest, 68, Iris, 1.67f);
                for (const auto& Ally : Frame.Bodies)
                {
                    if (!Ally.Live() || Ally.IsHero() || Ally.Kind == Kind || !(Ally.Conditions & VigilCondition::Shielded)) continue;
                    if (V::DistSquared2D(Ally.World(), P) > 700 * 700) continue;
                    const V Target = Ally.World(Ally.Height * .67f);
                    const float Phase = Frac(Time + Ally.Id * .38f);
                    Beam(Hot(Iris, .79f, Ribbon), Chest, Target, 5.6f, 1.73f);
                    Shine(Along(Chest, Target, Phase), 16, Milk, Sin(Phase * UE_PI));
                }
            }
        }
        else if (Kind == TEXT("marble_mourner") && A != TEXT("spawn"))
        {
            const bool Still = A == TEXT("petrified");
            for (int32 I = 0; I < 24; ++I)
            {
                const float T = Tau * I / 24;
                const V D = TurnXY(T);
                const float R = Sight(P, 380, D);
                if (R < 50) continue;
                const float Mist = Still ? .096f : .18f + .04f * Sin(Time * 1.5f + I);
                const V Q = G + D * (R * .86);
                Panel(Glass(Moon, Mist, 1.09f, 32 + (I & 7)), Q, Side(D) * 68, D * 81);
                if (R > 377) Circle(Hot(Silver, .48f, Ripple), G, R, 11, T, .22f, East, South, .91f, 4);
            }
            if (!Still && Chance(13))
                Emit(EFragment::Mist, G + TurnXY(Rand() * Tau) * 76, V(11, 3, 48), Moon, 35, 1.46f, 16);
        }
        else if (Kind == TEXT("porphyry_empress"))
        {
            if (A == TEXT("sunder") && Elapsed < 0)
                for (int32 J : {-1, 1})
                    Circle(Hot(Iris, Wind * 1.19f, Ribbon), Chest, 174 + 47 * Wind, 16,
                           J * Time * 5, J * 4.62f, X, Up, .91f);
            if (A == TEXT("diadem") && Active)
                Circle(Hot(Gold, 1.46f, Foil), G + Up * 111, 540, 33, -B.Yaw + 1.96f - Act * 3.93f, 1.38f, East, South, .93f);
        }
        else if (Kind == TEXT("quadriga"))
        {
            if (A == TEXT("chariot_charge") && (Elapsed < 0 || Active))
            {
                static const FName Hooves[] = {TEXT("footL"), TEXT("footR"), TEXT("hindL"), TEXT("hindR")};
                for (int32 I = 0; I < 4; ++I)
                {
                    const V Fallback = G + X * (I & 1 ? 86 : -86) + F * (I < 2 ? 97 : -91) + Up * 37;
                    const V Q = Socket(B.Id, Hooves[I], Fallback);
                    if (Q.Z < Floor + 49 && Chance(Active ? 61 : 14 * Wind))
                        Sparks(Ground(Q, 8), -F, Active ? 6 : 3, .68f * Wind, Honey);
                }
                if (Active && FMath::CountBits(uint32(B.Variant & 15)) < 3)
                    for (int32 J : {-1, 1})
                        if (Chance(33))
                        {
                            const V Wheel = Socket(B.Id, J > 0 ? TEXT("wheelR") : TEXT("wheelL"), G - F * 254 + X * (J * 136));
                            Sparks(Ground(Wheel, 9), -F, 7, .79f, Fire);
                        }
            }
            if (A == TEXT("furnace"))
            {
                if (Active) Jet(P, Head + F * 7, F, 1000, 75, .97f, Clock);
                else if (Elapsed < 0)
                {
                    Shine(Head, 123 * Wind, Fire, Wind * 1.47f);
                    Lamp(Head + F * 27, Fire, 3.2f * Wind, 298);
                }
            }
            if (A == TEXT("scream") && Active)
                Circle(Hot(Honey, 1.74f * (1 - Act), Stroke), Head, 710 * Out(Act), 29);
            if (A == TEXT("kick") && Active && Chance(58))
                Spray(G - F * 198 + Up * 8, -F, TEXT("bronze"), .46f);
        }
    }

    void FShow::Body(const FVigilBody& B)
    {
        if (B.Out || B.RungOut || ReflectedOnly(Frame, B)) return;
        const V P = B.World(), F = Direction(B.Yaw);
        if (!B.Live())
        {
            if (B.DownUntil > Frame.Tick && B.IsHero())
            {
                Circle(Glass(0x46222c, .84f, .73f), Ground(P), 74, 12);
                Circle(Hot(Mint, 1.94f, Stroke), Ground(P), 74, 13, -UE_HALF_PI, Tau * Sat(B.ReviveProgress));
                if (B.ReviveProgress > 0) Lamp(P + Up * 63, Mint, 2.4f, 185);
            }
            return;
        }
        const int32 Age = FMath::Max(Frame.Tick, B.FrozenUntil) - B.ActionTick;
        const V Chest = Socket(B.Id, TEXT("chest"), B.World(B.Height * .61f));
        const V Head = Socket(B.Id, TEXT("head"), B.World(B.Height * .91f));
        const V Base = Socket(B.Id, TEXT("weaponBase"), Chest);
        const V Tip = Socket(B.Id, TEXT("weaponTip"), Base);
        auto& T = State.Trails.FindOrAdd(B.Id);
        const bool Play = Frame.Phase != TEXT("hub");
        if (B.IsHero() || B.Kind == TEXT("echo")) Hero(B, T, P, Base, Tip, Age);
        if (Play)
        {
            if (!B.IsHero()) Creature(B, P, Chest, Head, Age);
            if (!(B.Conditions & VigilCondition::Marked)) T.MarkAt = T.Cracked = -1;
            if (B.Conditions) Conditions(B, T, P, Chest, Head, B.Height * 100);
            if (B.Kind == TEXT("practice_post"))
            {
                // This training arm folds into the post after each stroke.
                // Sample its own two joints only while the drill asks for
                // a strike. An interrupted stroke cannot leave a phantom arc.
                const bool Overhead = B.Action == TEXT("post_overhead");
                const bool Moving = Overhead || B.Action == TEXT("post_sweep");
                V Axle = V::ZeroVector, Pad = V::ZeroVector;
                if (Moving && Actors && Actors->Socket(B.Id, TEXT("drillAxle"), Axle) &&
                    Actors->Socket(B.Id, TEXT("drillTip"), Pad) && !Pad.ContainsNaN() && !Axle.ContainsNaN())
                {
                    PaddedArm(B, T, Axle, Pad, Age, Overhead);
                }
                else T.Blade.Reset();
            }
            else if (Age >= 0) Trace(B, T, Base, B.Kind == TEXT("bellfounder") ? Socket(B.Id, TEXT("strike"), Tip) : Tip, Age);
            if (B.Action == TEXT("staggered")) Stagger(B, Chest, Head, Age);
            if ((Frame.State == TEXT("drowned") || Frame.Flood > .01f) && P.Z <= Floor + 13
                && B.Action != TEXT("spawn") && B.Kind != TEXT("lamp_moth") && B.Kind != TEXT("sounder")
                && Time - T.Last < .128f)
            {
                const V Diff = Flat(P - T.LastPos, 0);
                const float Step = float(Diff.Size());
                if (Step < 76)
                {
                    T.Wake += Step;
                    const float Stride = B.IsBoss() ? 91.f : B.IsHero() ? 56.f : 79.f;
                    if (T.Wake >= Stride && Time - T.WakeAt > .095f)
                    {
                        T.WakeAt = Time; T.Wake = FMath::Min(T.Wake - Stride, Stride);
                        const V D = Unit(Diff, F);
                        const V Q = Ground(P) + Side(D) * ((T.Steps++ & 1) ? 14 : -14);
                        SplashAt(B, Q, D, Sq(B.Vx) + Sq(B.Vz) > Sq(6.7f));
                    }
                }
            }
        }
        T.LastPos = P;
        T.Last = Time;
    }
}
