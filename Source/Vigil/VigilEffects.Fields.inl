namespace VigilFX
{
    void FShow::Standard(const V& P, float Rise, float Fade, const FVigilBody* Bearer)
    {
        // Labarum. Model the crossbar, ferrule, studs, split fly and stitched
        // ochre border in world space. Cloth trails the top rail in the draft.
        const float Height = (Bearer ? 213 : 266) * Rise;
        if (Height < 10) return;
        V Base = P, Axis = Up, Across = South, Draft = East;
        float Cloth = 1, Speed = 0;
        if (Bearer)
        {
            // Martim still has both hands full. Lash the ferrule to a
            // back sling above the left hip, outside his shield and hair.
            const V F = Direction(Bearer->Yaw), X = Side(F);
            const V Spine = Socket(Bearer->Id, TEXT("chest"), Bearer->World(1.23f));
            const V Pack = Along(Bearer->World(1.16f), Spine, .62f) - F * 20;
            const V Hip = Flat(Pack, FMath::Max(float(Pack.Z) - 39, Floor + 21));
            Base = Hip - X * 24;
            const float Roll = Bearer->Action == TEXT("dodge") ?
                Sin(Sat((Frame.Tick - Bearer->ActionTick) / float(FMath::Max(1, Bearer->Duration()))) * UE_PI) : 0;
            const V Drift(Bearer->Vz, -Bearer->Vx, 0);
            Speed = Sat(float(Drift.Size()) / 6);
            Axis = Unit(Up - X * .32 - F * (.082f + .58f * Roll) - Unit(Drift, F) * (.074f * Speed));
            Across = Unit(V::CrossProduct(Axis, F), X);
            Draft = Unit(V::CrossProduct(Axis, Across), -F);
            Cloth = .77f;
            const auto Strap = Lit(0x552b1e, .17f, .14f, Linen);
            for (int32 I = 0; I < 2; ++I)
            {
                const V Joint = Base + Axis * ((9 + I * 34) * Rise);
                const V Buckle = Along(Hip, Pack, .15f + .75f * I) + F * 9;
                Rod(Strap, Joint, Buckle, 4.7f, 5.9f, 6);
                Rod(Lit(Honey, .74f, .31f, Metal), Joint - Axis * 3, Joint + Axis * 3, 4.65f, 4.65f, 8);
            }
        }
        const V Top = Base + Axis * Height;
        const V U = Across * (48 * Cloth);
        const auto Brass = Lit(Gold, .76f, .54f * Fade, Metal);
        Rod(Lit(0x7a4b23, .23f, .12f, Stone), Base, Top, 3.1f, 2.65f, 8);
        Rod(Brass, Top - U, Top + U, 2.3f, 2.3f);
        Rod(Brass, Top - Axis * 8, Top + Axis * 17, 4, 3, 8);
        Shard(Brass, Top + Axis * 26, Axis * 15, Across * 7, Draft * 5, true);
        Shine(Top + Axis * 27, 51, Gold, 1.2f * Fade);
        const auto Silk = [&](float L, float T)
        {
            const float Fold = Sin(9 * L + Time * 1.9f + .8f * T) + .55f * Sin(19 * L - Time + T * 4);
            const float Wind = (9 + Speed * 5) * T * Fold + (18 + Speed * 31) * T * T * (1.f + .28f * Cos(1.1f * Time));
            const float Tail = T * T * T * (36 * FMath::Abs(L - .5f) * 2.f + Fold * 4);
            return Top + (Across * (80 * L - 40 + T * 4 * Sin(Time)) + Draft * Wind -
                    Axis * (2 + Rise * (T * 103 + Tail))) * Cloth;
        };
        const int32 N = Density < .6f ? 10 : 16;
        for (int32 J = 0; J < N; ++J)
        {
            for (int32 K = 0; K < 8; ++K)
            {
                const float L = J / float(N), R = (J + 1) / float(N), H = K * .125f;
                const V A = Silk(L, H), B = Silk(R, H), C = Silk(R, H + .125f), D = Silk(L, H + .125f);
                const bool Trim = J == 0 || J == N - 1 || K == 0 || K == 7;
                Patch(Trim ? Brass : Lit(0x7c1e37, .07f, .19f * Fade, Linen), A, B, C, D);
            }
        }
        for (int32 J = 0; J < 32; ++J)
        {
            const float A = J * Tau / 32, B = (J + 1) * Tau / 32;
            const auto Motif = [&](float T, float L)
            {
                return Silk(.5f + L * .32f * Cos(T), .43f + L * .224f * Sin(T)) + Draft * 2;
            };
            Beam(Hot(Gold, 1.48f * Fade, Foil), Motif(A, .77f), Motif(B, .77f), 2.94f);
            if (J % 2 == 0) Beam(Hot(Milk, 1.36f * Fade, Stroke), Motif(A, .36f), Motif(A, 1.f), 2.86f, .84f);
        }
        Lamp(P + Up * 157, Gold, 2.7f * Fade, 356);
    }

    void FShow::WaterEcho(const FVigilField& Zone, const V& P, float Radius)
    {
        // Both variants gather water toward a single hanging bead. Its
        // return to the paving marks the exact tick of the second impact.
        const auto* From = Frame.Find(Zone.By);
        const bool Hostile = (From && From->Kind == TEXT("echo")) ||
            Warnings.ContainsByPredicate([&Zone](const FThreat& W)
            {
                return W.By == Zone.By && W.Move == TEXT("undertow_echo");
            });
        const float T = Sat(float(Frame.Tick - Zone.Start) / FMath::Max(1, Zone.Until - Zone.Start));
        const Tint C = Hostile ? Iris : Moon;
        const float Upward = 4.f * T * (1 - T);
        const V Drop = P + Up * (7.f + 72.f * Upward);
        // Leave the hostile outer edge to the simulation's guard warning.
        // Friendly marks use an interrupted cool-water rim.
        if (!Hostile)
        {
            for (int32 J = 0; J < 4; ++J)
            {
                const float Angle = UE_HALF_PI * J + .05f;
                Circle(Glass(Sea, .67f, .79f, Ripple), P, Radius, 8, Angle, 1.47f, East, South, .2f, 17);
                Circle(Hot(C, .87f, Ripple), P, Radius, 4.7f, Angle, 1.47f, East, South, .2f, 17);
            }
        }
        const float Span = Radius * (Hostile ? .74f : .94f);
        const float Front = FMath::Max(6.f, Span * (1 - T * T));
        Circle(Hot(C, 1.29f, Ripple), P, Front, 8.f + 7.f * Upward);
        Circle(Hot(Hostile ? Quartz : Mint, .89f, Stroke), P, Front * .74f, 4.f);
        Sheet(Hot(C, .38f + .38f * T, Halo), P, 74);
        const float Scale = 6.2f + 3.f * Upward;
        const V X = TurnXY(Tau * T + Zone.Id);
        Shard(Lit(C, .27f, .86f, Vein), Drop, Up * (Scale * 1.52), X * Scale, Side(X) * Scale, true);
        Shine(Drop, 21.f + Upward * 13, C, 1.15f);
        for (int32 I = 0; I < (Density < .6f ? 6 : 10); ++I)
        {
            const V D = TurnXY(Turn * I + .62f * T);
            const V A = P + D * Front, B = D * (Front * .69f) + P + Up * (Upward * (24 + 17 * Sin(I * 7)));
            Beam(Hot(C, .81f * Upward, Foil), A, B, 3.7f, 1.16f);
            Billboard(Hot(Milk, 1.6f * Upward, Bead), B, 2.3f, 3.06f);
        }
    }

    void FShow::Field(const FVigilField& Zone)
    {
        const FName Kind = Zone.Kind;
        if (Kind == TEXT("lost_name") || Kind == TEXT("carried_name")) return;
        if (Kind == TEXT("keeper_oil")) { KeeperOil(Zone); return; }
        // The nave owns the active river's light and embers. Its warning is
        // represented in the shared warning list along with ordinary attacks.
        if (Kind == TEXT("burning_river") || WakeMove(Kind)) return;
        const float Age = (Frame.Tick - Zone.Start) * Vigil::Dt;
        const float Remain = (Zone.Until - Frame.Tick) * Vigil::Dt;
        if (Age < 0 || Remain <= 0) return;
        const float Fade = Sat(Remain * 4);
        const float R = Zone.R * 100;
        const FVigilBody* Bearer = Kind == TEXT("standard") && FMath::Abs(R - 400.f) < 1.f ? Frame.Find(Zone.By) : nullptr;
        if (Bearer && !Bearer->Live()) Bearer = nullptr;
        // Final body separation may move the carrier a few centimetres
        // after the field update. The downed banner stays at the last post.
        const V P = Ground(Bearer ? Bearer->World() : Vigil::World(Zone.X, Zone.Z));
        if (Kind == TEXT("illuminate"))
        {
            Inscription(Zone, P, R);
            return;
        }
        if (Kind == TEXT("water_echo"))
        {
            WaterEcho(Zone, P, R);
            return;
        }
        FResidue& Track = State.Fields.FindOrAdd(Zone.Id);
        Track.P = P; Track.Kind = Kind; Track.Radius = R; Track.Last = Time;

        if (Kind == TEXT("column"))
        {
            Column(P, R, 0, Out(Remain * 4), Zone.By);
            return;
        }
        if (Kind == TEXT("tide"))
        {
            const float Half = FMath::Abs(Zone.Z) > 10.f ? 1325.f : 1590.f;
            Panel(Glass(0x124456, .24f * Fade, .71f, Stress), P, South * Half, East * R);
            for (int32 I : {-1, 1})
            {
                V Q = P - South * Half + East * (R * I);
                for (int32 J = 1; J <= 52; ++J)
                {
                    const V B = P + South * (Half * (J / 26.f - 1))
                              + East * (R * I + 9 * Sin(J * .64f + Time * 1.7f) + 6 * Cos(J * 1.7f + Time * 2.2f));
                    Beam(Hot(Moon, Fade * (.32f + .17f * Sin(Time + J)), Ripple), Q, B, 14.f, -1, 1, 1, true);
                    Q = B;
                }
            }
            return;
        }
        if (Kind == TEXT("standard"))
        {
            const float Rise = Out((Age - .19f) / .37f);
            if (Rise <= 0) return;
            if (Track.Pulse < 0)
            {
                Spray(P + Up * 62, Up * .6f, TEXT("gold"), .73f);
                Track.Pulse = 0;
            }
            Border(P, R, Fade * Rise, Gold, 48);
            Standard(P, Rise * Fade, Fade, Bearer);
            if (Chance(21))
                Emit(EFragment::Leaf, P + TurnXY(Tau * Rand()) * (Rand() * R) + Up * 140,
                    V(16, 11, -6), Gold, Between(2, 4), 1.9f, 44);
            return;
        }
        if (Kind == TEXT("dome"))
        {
            Glasswork(P, East, South, R, R, Age + .6f, Fade, true);
            return;
        }
        if (Kind == TEXT("wire"))
        {
            const V B = Ground(Vigil::World(Zone.Tx, Zone.Tz), 16);
            const V A = P + Up * 16;
            Beam(Hot(Gold, Fade * 1.6f, Foil), A, B, 2.8f);
            Beam(Hot(Gem, Fade * 1.1f, Stroke), A, B, 12);
            for (int32 I = 0; I < 6; ++I)
            {
                const float U = Frac(.62f * Time + I / 6.f);
                Shine(Along(A, B, U), 10, Milk, Fade * Sin(U * UE_PI));
            }
            return;
        }
        if (Kind == TEXT("caltrops"))
        {
            Border(P, R, .57f * Fade, Gem);
            for (int32 J = 0; J < 24; ++J)
            {
                const V A = TurnXY(J * Turn + Zone.Id);
                const V C = P + A * (R * FMath::Sqrt((.5f + J) / 24.f));
                Shard(Lit(J % 3 ? Silver : Gem, .82f, .41f), C + Up * 7, Up * (10 * Fade), A * 6, Side(A) * 3);
            }
            return;
        }
        if (Kind == TEXT("great_bell") || Kind == TEXT("vespers"))
        {
            const bool Healing = Kind == TEXT("vespers");
            const float T = Frac(Age);
            const Tint C = Healing ? Mint : Honey;
            Border(P, R, Fade * (Healing ? .86f : .48f), C);
            Circle(Hot(C, (1 - T) * Fade * 1.18f, Stroke), P, R * Out(T), Healing ? 12.f : 28.f);
            if (Healing)
            {
                for (int32 J = 0; J < 12; ++J)
                {
                    const V X = TurnXY(Tau * J / 12);
                    const V A = P + X * (.91f * R);
                    const float Lift = Frac(T + J * .391f);
                    Beam(Hot(Milk, .68f * Fade, Stroke), A, A + Up * (136 * Lift), 4, 1, 1, 0);
                    Shine(A + Up * (136 * Lift), 18, Mint, Sin(Lift * UE_PI) * .87f * Fade);
                }
                Lamp(P + Up * 174, Mint, 1.72f * Fade, 455);
            }
            return;
        }
        if (Kind == TEXT("rain"))
        {
            Border(P, R, .63f * Fade, Gem, 36);
            // Sample every volley from authoritative age. A 30 Hz remote view
            // gets the same ten impacts, including a shot skipped between frames.
            const int32 Beat = FMath::FloorToInt(Age / .3f);
            if (Beat > Track.Pulse)
            {
                Track.Pulse = Beat;
                Flare(P + TurnXY(Beat * Turn) * (R * .4f) + Up * 105, Jewels[Beat % 6], 6, .2f, 335);
            }
            for (int32 Wave = FMath::Max(0, Beat - 1); Wave <= FMath::Min(9, Beat + 2); ++Wave)
            {
                const int32 N = FMath::RoundToInt((Wave == 9 ? 66 : 38) * Density);
                const float Scale = Wave == 9 ? 1.4f : 1;
                for (int32 I = 0; I < N; ++I)
                {
                    const float Seed = float(Wave * 73 + I + Zone.By);
                    const float T = Age - Wave * .3f - Sq(Sin(Seed * 41.7f)) * (Wave == 9 ? .11f : .26f);
                    if (T < -.37f || T > .28f) continue;
                    const Tint C = Jewels[(I + Wave) % 6];
                    const V F = TurnXY(I * Turn + Wave * .71f);
                    const V A = P + F * (R * .98f * FMath::Sqrt((I + .5f) / N));
                    if (T < 0)
                    {
                        const V Slope = Unit(Up + East * .105 + South * .06);
                        const V Tip = A + Slope * (-T * (3275 - 2750 * T));
                        Beam(Hot(C, 2.36f, Stroke), Tip, Tip + Slope * ((192 + Sq(Cos(Seed * 22)) * 225) * Scale),
                             13 * Scale, 3, 1, 0);
                        Beam(Hot(Milk, 1.8f, Stroke), Tip, Tip + Slope * 84, 4, 1);
                        Tri(Glass(C, .92f, 2.31f), Tip, Tip + Slope * 52 + F * 7, Tip + Slope * 60 - F * 6);
                        Sheet(Hot(C, Sat(1 + T * 10), Halo), A, 54);
                    }
                    else
                    {
                        const float Taper = Sat(1 - T / .28f);
                        const V Lift = A + F * (T * 125) + Up * (T * (266 - T * 920));
                        Circle(Hot(C, Sq(Taper) * 2.18f, Stroke), A, Scale * (5 + 38 * (1 - Sq(Taper))), 11, 0, Tau, East, South, 0, 10);
                        Beam(Hot(C, Taper * 2.65f, Foil), Lift, Lift + Up * (15 * Taper) + F * 6, 7, 1);
                    }
                }
            }
            return;
        }
        if (Kind != TEXT("oil") && Kind != TEXT("fire")) return;
        const bool LitPool = Zone.Lit > 0 || Kind == TEXT("fire");
        const float Ignition = Zone.Lit ? (Frame.Tick - Zone.Lit) * Vigil::Dt : Age;
        const float Size = R * FMath::Sqrt(Sat((Age + .014f) / (Kind == TEXT("fire") ? .14f : .38f)));
        // A pool of violet pitch stays distinct from a red attack, even
        // on the warm marble. The irregular amber rim belongs to the oil.
        const auto* Source = Frame.Find(Zone.By);
        const bool FriendlyPitch = Kind == TEXT("oil") && (!Source || Source->IsHero());
        if (FriendlyPitch || !LitPool)
        {
            Sheet(Glass(0x170e2f, .9f * Fade, .74f, Shadow), P, Size * 1.32f);
            Sheet(Glass(0xbfafff, .95f * Fade, 1.04f, Oil), P, Size * 1.14f, .2f * Zone.Id);
            if (LitPool)
            {
                // Light only the hairline fissures in the pitch. A broad
                // red disc would be mistaken for an unguardable attack.
                Sheet(Hot(0xc7ffff, .50f * Fade, Crust), P, Size * 1.14f, .2f * Zone.Id);
            }
            Circle(Glass(0x28153e, Fade * .86f), P, Size, 9.4f);
            Circle(Hot(Iris, .56f * Fade, Foil), P, Size - 3, 5.2f);
            for (int32 K = 0; K < 11; ++K)
            {
                const float Angle = K * Tau / 11 + Zone.Id * .57f;
                const float ArcSpan = .15f + .21f * Sq(Sin(.95f * Time + K * 7));
                Circle(Hot(Honey, 1.49f * Fade, Stroke), P, Size, 5.9f, Angle, ArcSpan, East, South, .9f, 7);
            }
            if (!LitPool) return;
        }
        else Sheet(Glass(0xffffff, .71f * Fade, 1.41f, Crust), P, Size * 1.14f, .2f * Zone.Id);
        if (Kind == TEXT("oil") && Track.Ignition != Zone.Lit)
        {
            // The simulator exposes the ignition tick and pool centre. Recover
            // the nearest heat contact once, including a bolt that landed on
            // the very same tick. A propagated ignition crosses the gap as
            // a short travelling wick and lights the facing edge first.
            Track.Ignition = Zone.Lit;
            Track.HeatSource = P;
            float Best = R + 105;
            const auto TryPoint = [&](const V& Q)
            {
                const float D = float(V::Dist2D(P, Q));
                if (D >= Best) return;
                Best = D;
                Track.HeatSource = Ground(Q);
            };
            for (const auto& E : Frame.Events)
                if (E.Type == TEXT("land") && (E.Element == TEXT("fire") || E.Kind == TEXT("cinder_arrow")))
                    TryPoint(Vigil::World(E.X, E.Z));
            for (const auto& Shot : Frame.Shots)
                if (Shot.Kind == TEXT("ember") || Shot.Kind == TEXT("great_fire") || Shot.Kind == TEXT("fire_jet")
                    || Shot.Kind == TEXT("fire_pot") || Shot.Kind == TEXT("cinder_arrow"))
                    TryPoint(Vigil::World(Shot.X, Shot.Z));
            for (const auto& Actor : Frame.Bodies)
                if (Actor.Conditions & VigilCondition::Burning) TryPoint(Actor.World());
            for (const auto& Other : Frame.Fields)
            {
                if (Other.Kind == TEXT("burning_river") && Other.Start <= Zone.Lit && Other.Until > Zone.Lit)
                    TryPoint(Vigil::World(Zone.X, Other.Z));
                if (Other.Id == Zone.Id || Other.Kind != TEXT("oil") || Other.Lit != Zone.Lit) continue;
                const auto* Previous = State.Fields.Find(Other.Id);
                if (!Previous || Previous->Ignition != Zone.Lit) continue;
                const V From = Ground(Previous->P);
                const float Dist = float(V::Dist2D(P, From));
                if (Dist < 11 || Dist > 800) continue;
                Track.HeatSource = From;
                if (Ignition < .16f) Cue(ESign::Wick, From + Up * 7, Unit(P - From), Honey, Dist, .35f);
                break;
            }
            const V Delta = Track.HeatSource - P;
            if (Delta.SizeSquared() > R * R) Track.HeatSource = P + Unit(Delta) * R;
            if (Ignition < .14f) Sparks(Track.HeatSource + Up * 11, Up * .39, 21, .72f, Fire);
        }
        const FVigilBody* Tether = Frame.Bodies.FindByPredicate([&](const FVigilBody& B)
        {
            const int32 Elapsed = Frame.Tick - B.ActionTick - B.Windup;
            return B.Kind == TEXT("chain_warden") && B.Live() && B.Action == TEXT("anchor") &&
                   Elapsed >= 0 && Elapsed < B.Active;
        });
        const V Root = Tether ? Tether->World() : V::ZeroVector;
        const V Shaft = Tether ? Direction(Tether->Yaw) : East;
        const int32 N = FMath::RoundToInt(FMath::Clamp(R * R * .0011f, 12.f, 106.f) * Density);
        for (int32 I = 0; I < N; ++I)
        {
            const float A = Turn * I + Zone.Id;
            const float D = FMath::Sqrt((I + .17f) / N);
            const V C = P + TurnXY(A) * (Size * D);
            const float Advance = Kind == TEXT("oil") ? float(V::Dist2D(C, Track.HeatSource)) / FMath::Max(1.f, R) : D;
            const float Front = Sat((Ignition * 3.54f - Advance) * 4);
            if (Front <= 0) continue;
            float See = .105f + .895f * ClearView(C, 33, true);
            if (WarningAt(C, 29)) See *= .085f;
            if (Tether)
            {
                // Preserve the pool perimeter. Only part the tall flames
                // immediately above the strikeable length of iron.
                const double At = FMath::Clamp(V::DotProduct(C - Root, Shaft), 0., 400.);
                const float Gap = float(V::Dist2D(C, Root + Shaft * At));
                See *= .075f + .925f * Ease(Sat((Gap - 32.f) / 52.f));
            }
            const float Seed = Sq(Sin(I * 6.41f + Zone.Id));
            const float Base = 39.f + Sq(Seed) * 88 + 13 * Sin(8 * Time + I);
            const float H = FireHeight(C, Base * Front * Fade * (.56f + .44f * See), Seed);
            Flame(C, 61 + 29 * Seed, H, A, .86f * See, 2.18f, East * (13 + 8 * Sin(Time + I)), .81f, true);
            if (H > 19 && See > .35f)
                Sheet(Hot(Fire, .21f * See * Front * Fade, Halo), C + Up, 53 + 18 * Seed);
            if (Chance(.63f * See)) Emit(EFragment::Spark, C + Up * 18, V(26, 4, 164 + Seed * 265), Honey, .9f, .66f, 166);
            if (See > .68f && Chance(.38f))
                Emit(EFragment::Mist, C + Up * (.72f * H), V(27, 6, 133 + 58 * Seed), 0x281f1d, 33 + 29 * Seed, .91f, 9);
        }
        Lamp(P + Up * 76, Fire, (3.3f + .3f * Sin(Time * 7 + Zone.Id)) * Fade, R + 205);
    }

    void FShow::EndFields()
    {
        for (auto It = State.Fields.CreateIterator(); It; ++It)
        {
            auto& Field = It.Value();
            if (Field.Last == Time) continue;
            if (Field.Kind == TEXT("column"))
            {
                Spray(Field.P + Up * 46, Up * .24f, TEXT("marble"), .83f);
                Cue(ESign::Ripple, Field.P, East, Honey, 152, .42f);
            }
            It.RemoveCurrent();
        }
    }
}
