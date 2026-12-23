namespace VigilFX
{
    void FShow::Fireball(const V& P, float R, const V& F)
    {
        const V X = Unit(V::CrossProduct(F, Up), Right);
        const V Y = Unit(V::CrossProduct(X, F), Up);
        Shine(P, 3.1f * R, Fire, .41f);
        Sheet(Hot(Fire, .38f, Halo), Ground(P), FMath::Min(178.f, R * 7));
        Billboard(Hot(Honey, 1.56f, Bead), P, .44f * R, .37f * R, Time * 3);
        const int32 Count = FMath::RoundToInt(11 * Density);
        for (int32 J = 0; J < Count; ++J)
        {
            const float K = J / float(Count);
            const V D = Rotate(X, Y, J * Turn + 8 * Time);
            const V At = P - F * (K * R * 5.14f) + D * (R * (.64f - .31f * K)) + Up * (K * K * R - R * .73f);
            const float S = R * (1.f - .72f * K);
            Flame(At, 2.17f * S, 2.67f * S, J * .51f, .87f, 2.37f, -F * (S * 2.33f), .43f);
        }
        V Last = P + X * R;
        for (int32 J = 1; J <= 19; ++J)
        {
            const float U = J / 19.f;
            const V A = P + Rotate(X, Y, U * 8.f + Time * 6) * (R * (.94f + .13f * Sin(J)))
                - F * (U * 4.41f * R);
            Beam(Hot(Gold, 1.22f * Sin(U * UE_PI), Stroke), Last, A, .37f * R);
            Last = A;
        }
        if (Chance(84))
            Emit(EFragment::Spark, P + X * Rand() * R, X * Between(-188, 188) + Up * Between(26, 193) - F * 234,
                 Gold, 1.42f, .33f, 298.f);
        Lamp(P, Fire, 1.2f + .09f * R, 144 + 5 * R);
    }

    // Adjacent Shipbreaker discs initially overlap. Share a seam while
    // they touch, breaking apart as soon as a real escape path opens.
    void FShow::BronzeCrest(const FVigilShot& Shot, const V& At, const V& F, float Reach)
    {
        const V Axis = Side(F);
        const float Height = Reach * .82f;
        const int32 N = FMath::Max(8, FMath::RoundToInt(14 * Density));
        const float Flute = Sin(Shot.Id * Turn + Time * 14.6f);
        for (int32 Sign : {-1, 1})
        {
            const V Outward = Axis * Sign;
            V Edge = At + Outward * (.94 * Reach) - F * (.32 * Reach);
            V EdgeDir = Unit(F + Outward * .51);
            float EndHeight = 0, Closest = Reach * 2;
            if (Reach > 61)
                for (const auto& Mate : Frame.Shots)
                {
                    if (Mate.Id == Shot.Id || Mate.By != Shot.By || Mate.Kind != Shot.Kind) continue;
                    const V TravelDir = Unit(V(Mate.Vz, -Mate.Vx, 0));
                    // Adjacent rays differ by 22 degrees. A missing middle
                    // projectile must not connect the two outside rays.
                    const double Dot = V::DotProduct(TravelDir, F);
                    if (Dot < .89 || Dot > .96 || V::DotProduct(TravelDir, Outward) <= 0) continue;
                    const V Other = Ground(Vigil::World(Mate.X, Mate.Z), .65f);
                    const float Gap = float(V::Dist(At, Other));
                    if (Gap > Closest) continue;
                    Closest = Gap;
                    EdgeDir = Unit(F + TravelDir);
                    Edge = (At + Other) * .5;
                    EndHeight = Height * (.86f - .42f * Sq(Gap / (2 * Reach)));
                }

            V Root = At, Fold = At, Lip = At, Back = At, Roll = At, Hill = At, Ridge = At, Wake = At;
            for (int32 J = 0; J <= N; ++J)
            {
                const float U = J / float(N);
                const float Tip = EndHeight > 0 ? 1.f : 1.f - Sq(U);
                const float Fluting = Sin(U * UE_PI) * Sin(8.4f * U + Time * 10.f + Sign * 1.9f + Shot.Id);
                const V Dir = Unit(Along(F, EdgeDir, U));
                const float H = FMath::Max(0.f, Height * (1.f - Sq(U)) + EndHeight * Sq(U)
                              + (4 * Flute * (1 - U) + 8 * Fluting) * Tip);
                const V Foot = Along(At, Edge, U) + F * (U * (1.f - U) * Reach * .21f);
                // A hollow bow wave rolling forward, like a cast bronze
                // ram. Its rear shoulder and weathered keel are the visible
                // faces from Ragna's chase camera. All courses share the
                // same curved section at a neighbouring projectile seam.
                const V Axle = Dir * (Reach * Tip);
                const V Heel = Foot + Axle * .22;
                const V Bend = Foot - Axle * .042 + Up * (H * .39f);
                const V Crest = Foot + Axle * (.24f + .09f * Fluting) + Up * (H * .84f);
                const V Curl = Foot + Axle * .112 + Up * H;
                const V Shoulder = Foot - Axle * .106 + Up * (H * .94f);
                const V Rail = Foot - Axle * (.36f + .035f * Fluting) + Up * (H * .57f);
                const V Swell = Foot - Axle * .51 + Up * (H * .18f);
                const V Tail = Foot - Axle * .79;
                if (J)
                {
                    Patch(Lit(0x643d2d, .73f, .43f, Metal), Root, Heel, Bend, Fold);
                    Patch(Lit(Copper, .76f, .61f, Metal), Fold, Bend, Crest, Lip);
                    Patch(Lit(0xffbc5b, .72f, 1.78f, Metal), Lip, Crest, Curl, Roll);
                    Patch(Lit(0xe9903c, .68f, 1.22f, Metal), Roll, Curl, Shoulder, Hill);
                    Patch(Lit(0xba6e40, .73f, .61f, Metal), Hill, Shoulder, Rail, Ridge);
                    Patch(Lit(0x77513b, .64f, .49f, Metal), Ridge, Rail, Swell, Wake);
                    Patch(Lit(0x37615a, .58f, .41f, Metal), Wake, Swell, Tail, Back);
                    Beam(Hot(Milk, 1.52f, Stroke), Roll + Up * .8, Curl + Up * .8, 6.1f, 5.4f * Tip);
                    Beam(Hot(Honey, 1.72f, Foil), Hill - Dir, Shoulder - Dir, 6.7f, 6.2f * Tip);
                    Beam(Hot(Copper, 1.15f, Stroke), Ridge - Dir, Rail - Dir, 4.8f, 4.8f * Tip);
                    Beam(Hot(0xc49b56, .91f, Stroke), Wake - Dir, Swell - Dir, 3.1f, 3.1f * Tip);
                    Beam(Hot(Copper, 1.33f, Foil), Root, Heel, 12, 11 * Tip, 1, 1, true);
                    if (J % 3 == 1 && H > 16)
                    {
                        // Narrow shears of hot metal peel off the unbroken
                        // lip and tumble back toward the stone chips.
                        const float Phase = Frac(Time * 3.15f + J * .37f + Sign * .43f + Shot.Id * .6f);
                        const V Strip = Along(Roll, Curl, .5f) - Dir * (Phase * 55)
                                      + Up * (Phase * (111 - 143 * Phase));
                        const V Long = Rotate(Dir, Up, Phase * 7.f - .43f);
                        const V Normal = V::CrossProduct(Long, Outward);
                        const float Size = (1 - Phase) * 8;
                        Shard(Lit(Phase < .47f ? Gold : Copper, .73f, 1.38f, Metal), Strip,
                              Long * Size, Outward * (Size * .36f), Normal * (Size * .16f));
                    }
                    if (Chance(51.f / N))
                    {
                        const V Throw = -Dir * Between(67, 253) + Outward * Between(-39, 145) + Up * Between(138, 353);
                        Emit(EFragment::MarbleChip, Foot + Up * 5, Throw,
                             J % 4 ? Marble : 0x7a6457, Between(2.2f, 6.8f), .59f, 985);
                    }
                    if (Chance(26.f / N))
                        Emit(EFragment::Spark, Bend, Up * Between(77, 230) - Dir * 359, Honey, 1.5f, .29f, 632);
                }
                Root = Heel; Fold = Bend; Lip = Crest; Back = Tail;
                Roll = Curl; Hill = Shoulder; Ridge = Rail; Wake = Swell;
            }
        }
        Panel(Glass(0x392116, .58f, .37f, Shadow), At - F * 21, Axis * Reach, F * 71);
        Lamp(At + Up * 27, Copper, 1.84f, 211);
    }

    void FShow::Travel(const FVigilShot& Shot)
    {
        auto& T = State.Flights.FindOrAdd(Shot.Id);
        const V Sim = Vigil::World(Shot.X, Shot.Z, Shot.Y);
        const V Velocity(Shot.Vz, -Shot.Vx, Shot.Vy);
        V F = Unit(Velocity);
        if (T.Born < 0)
        {
            T.Start = Sim;
            T.Born = Time;
        }
        T.Position = Sim;
        if (!T.Offset.IsNearlyZero())
        {
            // Several display frames can share a simulation tick. Ease the
            // muzzle correction by distance so a stationary sample never
            // doubles back. Match the shaft to the tangent of the curve.
            const V Travelled = Sim - (T.Start - T.Offset);
            const float Bridge = float(FMath::Max3(1., 2.25 * T.Offset.Size(), 8.7 * Velocity.Size()));
            const float Progress = Sat(float(Travelled.Size()) / Bridge);
            T.Position += T.Offset * (1 - Ease(Progress));
            if (Progress > 0 && Progress < 1)
            {
                const double Slope = 6 * Progress * (1 - Progress) * V::DotProduct(Unit(Travelled), F) / Bridge;
                F = Unit(F - T.Offset * Slope, F);
            }
        }
        T.Dir = F; T.Kind = Shot.Kind; T.Last = Time; T.Power = Shot.Power;
        const V U = Unit(V::CrossProduct(F, Up), Right);
        const V P = T.Position;
        const float Power = Shot.Power;
        const FName Kind = Shot.Kind;
        if (Kind == TEXT("bolt"))
        {
            const Tint Hue = T.Move == TEXT("quarrel") ? Moon : T.Move == TEXT("pinning_roll") ? Gem : 0x63727d;
            Quarrel(P, F, 38, Hue, Power);
            // Draw a short flutter from each actual flight, bounded by
            // the distance travelled. A long axial tracer reads as gunfire,
            // particularly when several host ticks arrive in one frame.
            const float Tail = FMath::Clamp(float(V::Dist(T.Start, P)) - 38, 0.f, 41.f);
            if (Tail > 2)
                for (int32 Hand : {-1, 1})
                {
                    const V Feather = P - F * 35 + U * (2.6 * Hand);
                    const V End = Feather - F * Tail + U * (Hand * Tail * .05);
                    Beam(Glass(Hand > 0 ? 0xeddfbe : 0xc88073, .59f, .91f, Stroke),
                         Feather, End, 2.6f, .25f, 1, 0);
                }
        }
        else if (Kind == TEXT("glass_script"))
        {
            Script(P, F, T.Move, Power, Shot.Id);
        }
        else if (Kind == TEXT("arrow") || Kind == TEXT("glass_arrow") || Kind == TEXT("cinder_arrow"))
        {
            const bool Enemy = Kind == TEXT("cinder_arrow"), GlassTip = Kind == TEXT("glass_arrow");
            const Tint TintHead = Enemy ? Fire : GlassTip ? Moon : Gem;
            Arrow(P, F, 77, TintHead, GlassTip ? .48f + .52f * Power : .14f, Enemy);
            if (GlassTip && Chance(104))
                Emit(EFragment::Gemstone, P, F * 164 + U * Between(-111, 111), Gem, 2.72f, .26f, 640);
            if (Enemy)
            {
                Lamp(P, Fire, 1.63f, 174.f);
                if (Chance(76)) Sparks(P, -F * .45, 2, .43f);
            }
        }
        else if (Kind == TEXT("ember") || Kind == TEXT("great_fire"))
        {
            const float Size = Kind == TEXT("ember") ? (Shot.Vx * Shot.Vx + Shot.Vz * Shot.Vz >= 529 ? 16.f : 11.f) : 19 + Power * 11;
            Fireball(P, Size, F);
        }
        else if (Kind == TEXT("brine_jet"))
        {
            // Kind belongs to the shot. A later dodge may already have
            // changed the fluid in the barrel while this jet is in flight.
            BrineJet(T.Start, P, Power, Shot.Id);
        }
        else if (Kind == TEXT("fire_jet"))
        {
            const float Force = .8f + Power * .46f;
            const V Stem = T.Start;
            const float D = float(V::Dist(P, Stem));
            const float Stretch = FMath::Min(357.f, D) / FMath::Max(D, 1.f);
            for (int32 I = 0; I < 12; ++I)
            {
                const float Taper = 1.f - I / 12.f;
                const V Q = Along(P, Stem, (1.f - Taper) * Stretch) + U * (7 * Sin(I * 2.f + Time * 34));
                float See = .17f + .83f * ClearView(Q, 17, true);
                if (WarningAt(Q, 27)) See *= .14f;
                Flame(Q - Up * 13, (29 + 26 * Taper) * Force, (39 + 33 * Taper) * Force, I, See, 2.24f, F * 43, .42f);
                if (Chance(1.41f * See))
                    Emit(EFragment::Mist, Q + Up * 19, F * 92 + Up * 94, 0x322120, Between(14, 36), .43f, 28);
            }
            Lamp(P, Fire, 2.6f * Force, 221);
        }
        else if (Kind == TEXT("fire_pot"))
        {
            const V A = Rotate(Up, U, (Time - T.Born) * 13.f);
            Rod(Lit(0xa75a32, .24f, .16f, Stone), P - A * 11, P + A, 7.f, 15.f, 10);
            Rod(Lit(0x925331, .23f, .18f, Stone), P + A, P + A * 9, 15.f, 8.f, 10);
            Rod(Lit(Gold, .64f, .42f, Metal), P + A * 9, P + A * 14, 7, 6, 10);
            Flame(P + A * 14, 34, 51, Shot.Id, .92f, 2.84f, -F * 44, .31f);
            Shine(P + A * 15, 38, Fire, 1.67f);
            Lamp(P, Fire, 2.67f, 251);
            if (Chance(93)) Sparks(P, -F * .68, 3, .63f);
        }
        else if (Kind == TEXT("glass_shard"))
        {
            const Tint C = T.GlassTint(Shot.Id);
            const V X = Rotate(U, Unit(V::CrossProduct(U, F), Up), 9.f * Time);
            Shard(Lit(C, .72f, 1.8f), P, F * 23, X * 7, V::CrossProduct(X, F) * 3, true);
            Shine(P, 24, C, .87f);
            if (T.Seeking)
            {
                // Twin glints bank with the actual curved flight.
                const V Flank = Unit(V::CrossProduct(X, F), Up);
                for (int32 J : {-1, 1})
                {
                    const V Wing = P - F * 10 + Flank * (J * 12);
                    Beam(Hot(Moon, 1.46f, Foil), P + F * 7, Wing, 1.2f, 3.4f);
                    Billboard(Hot(Milk, 2.32f, Star), Wing, 4, 5, Time * 3.47f);
                }
            }
        }
        else if (Kind == TEXT("bronze_wave"))
        {
            BronzeCrest(Shot, Ground(P, .65f), Unit(Flat(F, 0)), T.Move == TEXT("breaker_wave") ? 60.f : 89.f);
        }
        else if (Kind == TEXT("light_furrow"))
        {
            const V At = Ground(P, 5);
            const float R = 53.f;
            const Tint C = Gold;
            for (int32 I = 0; I < 3; ++I)
            {
                const V Pos = At - F * (I * 21);
                Circle(Hot(I == 1 ? Milk : C, 2.1f - I * .46f, Stroke), Pos, R - 9 * I, 23 - 4 * I, 0, UE_PI, U, Up);
            }
            if (Chance(95)) Spray(At, -F * .69, TEXT("marble"), .16f);
            Sheet(Hot(C, .8f, Halo), At, R * 1.3f);
            Lamp(At + Up * 32, C, 2.4f, 212);
        }
    }

    void FShow::PaddedArm(const FVigilBody& B, FTrack& T, const V& Axle, const V& Tip, int32 Age, bool Overhead)
    {
        const int32 Elapsed = Age - B.Windup;
        if (Age < 0 || Elapsed >= B.Active || V::DistSquared(Axle, Tip) < 35 * 35) return;
        const float Ready = Sat(Age / float(FMath::Max(1, B.Windup)));
        const Tint Hue = Overhead ? Danger : Pearl;
        const V D = Unit(Tip - Axle);
        const V X = Unit(V::CrossProduct(D, Up), Side(Direction(B.Yaw)));
        const V Y = Unit(V::CrossProduct(X, D), Up);
        const V C = Tip - D * 13;
        // One pale binding for a parry, a paired red binding for a dodge.
        for (int32 J = 0; J < (Overhead ? 2 : 1); ++J)
        {
            const V At = C - D * (J * 8);
            // Follow the leather's taper, allowing for the overhead sleeve.
            // A cylindrical band stays legible in profile, the thin seam
            // stays visible when the pad points straight at the camera.
            const float R = 15.1f + .6f * (J + int32(Overhead));
            Rod(Glass(0x150d09, .84f * Ready), At - D * 3, At + D * 3, R + .22f, R - .22f, 20);
            Rod(Hot(Hue, 1.66f * Ready), At - D * 1.75, At + D * 1.75, R + .39f, R + .13f, 20);
            Circle(Hot(Hue, 1.37f * Ready), At + D * 1.75, R + .08f, 1.82f, 0, Tau, X, Y, 0, 20);
        }
        if (Elapsed < -3) return;
        Trace(B, T, Axle, Tip, Age);
        T.Tail = .079f;
        T.Colour = Hue;
        T.Width = 18;
    }

    // The tip is sampled every displayed frame. At high frame rates
    // shrink only the most densely sampled part of an unexpired trail.
    // Keep the exact endpoint and any reversal (parry or deflection).
    template<int32 Capacity, typename Samples>
    static void RecordTrail(Samples& Points, const FSample& Tip, float Duration)
    {
        if (Points.Num() >= Capacity)
        {
            int32 Drop = 0;
            if (Tip.Time - Points[1].Time < Duration)
            {
                double Best = 1.e12;
                for (int32 I = 1; I < Capacity - 1; ++I)
                {
                    const FSample& A = Points[I - 1];
                    const FSample& B = Points[I];
                    const FSample& C = Points[I + 1];
                    const float Interval = C.Time - A.Time;
                    const float U = Interval > 0 ? Sat((B.Time - A.Time) / Interval) : .5f;
                    const double Bend = V::DistSquared(Along(A.Tip, C.Tip, U), B.Tip);
                    const double Score = Interval * (1. + Bend * .05);
                    if (Score < Best) { Best = Score; Drop = I; }
                }
            }
            Points.RemoveAt(Drop, 1, EAllowShrinking::No);
        }
        Points.Add(Tip);
    }

    // The long spear can cover 3.5 m between display frames. Preserve the
    // actual sockets, filling skipped marks along the arc through the two
    // measured positions. The unlit physical swing continues into recovery.
    static void SpearSweep(FTrack& T, const FVigilBody& B, const V& Base, const V& Tip,
                           int32 Delta, float Fraction, float Time)
    {
        if (Delta < 0 || B.Active < 2 || T.SweepProgress >= 1) return;
        const bool Wide = B.Kind == TEXT("martim") && B.Build.Talents.Contains(TEXT("wide"));
        const float Half = FMath::DegreesToRadians(Wide ? 97.75f : 85.f);
        const V Centre = B.World(1.05f), F = Direction(B.Yaw);
        const V Axis = Unit(Flat(Tip - Centre, 0), F);
        const float Bearing = FMath::Atan2(float(-V::DotProduct(Axis, Side(F))), float(V::DotProduct(Axis, F)));
        const bool End = Delta >= B.Active - 1;
        const float Progress = End ? 1.f : Sat(.5f + Bearing / (Half * 2));
        if (Progress <= T.SweepProgress) return;
        const float Span = (B.Active - 1) * Vigil::Dt;
        const float Stamp = Time - FMath::Max(0.f, Delta + Fraction - (B.Active - 1)) * Vigil::Dt;
        const V Point = End ? Centre + Direction(B.Yaw + Half) * 270 : Tip;
        const V Root = Base + Point - Tip;
        if (T.SweepProgress < 0 || T.Blade.IsEmpty())
        {
            if (End) return;
            // Two intervening ticks can be missed at 24 fps. A late join
            // or a history exhausted by hit stop must not relight the
            // entire arc from the first contact.
            const bool CatchStart = T.SweepProgress < 0 && Delta <= 2;
            T.Blade.Reset();
            if (!CatchStart || Progress < .0001f)
            {
                T.SweepProgress = Progress;
                T.SweepCentre = Centre;
                RecordTrail<27>(T.Blade, FSample{Root, Point, Stamp}, T.Tail);
                return;
            }
            T.SweepProgress = 0;
            T.SweepCentre = Centre;
            const V First = Centre + Direction(B.Yaw - Half) * 270;
            RecordTrail<27>(T.Blade, FSample{Base + First - Tip, First, Stamp - Span * Progress}, T.Tail);
        }
        const FSample Previous = T.Blade.Last();
        if (V::DistSquared(Centre, T.SweepCentre) > 125 * 125 || Stamp - Previous.Time > .09f)
        {
            T.Blade.Reset();
        }
        else
        {
            const V D = Unit(Flat(Previous.Tip - T.SweepCentre, 0), F);
            const V N = Unit(Flat(Point - Centre, 0), F);
            const float Arc = FMath::Atan2(float(V::DotProduct(N, Side(D))), float(V::DotProduct(N, D)));
            const int32 Parts = FMath::CeilToInt(FMath::Abs(Arc) / FMath::DegreesToRadians(12.f));
            for (int32 I = 1; I < Parts; ++I)
            {
                const float U = I / float(Parts);
                const V P = Along(T.SweepCentre, Centre, U) + Rotate(D, Side(D), Arc * U) * 270;
                const V H = Along(Previous.Base, Root, U);
                RecordTrail<27>(T.Blade, FSample{H, P, FMath::Lerp(Previous.Time, Stamp, U)}, T.Tail);
            }
        }
        T.SweepProgress = Progress;
        T.SweepCentre = Centre;
        RecordTrail<27>(T.Blade, FSample{Root, Point, Stamp}, T.Tail);
    }

    void FShow::Trace(const FVigilBody& B, FTrack& T, const V& WeaponBase, const V& WeaponTip, int32 Age)
    {
        const int32 Delta = Age - B.Windup;
        const FName A = B.Action;
        if (Delta < 0 || A != TEXT("sweep_3")) T.SweepProgress = -1;
        const bool Execution = A == TEXT("execute");
        const bool Heavy = Execution || A == TEXT("heavy") || A == TEXT("axe_heavy") ||
                           A == TEXT("mace_heavy") || A == TEXT("sabre_heavy") || A == TEXT("shipbreaker") ||
                           A == TEXT("sweep_3") || A == TEXT("sabre_3") || A == TEXT("axe_3") || A == TEXT("silk_cut") ||
                           A == TEXT("mattock_3") || A == TEXT("mattock_heavy");
        if (Delta < (Heavy ? -5 : -3) || Delta > B.Active + 2 || B.Active <= 0) return;
        // In the measured mattock pose the adze still turns out in the
        // closing windup (the first cut reverses at 17/60 s). Restrict the
        // trace to the committed stroke so it cannot fold over that corner
        // or follow the beak back through the coat on recovery.
        const bool Adze = A == TEXT("mattock_1") || A == TEXT("mattock_2") || A == TEXT("mattock_3");
        if (Adze && (Delta < 0 || Delta >= B.Active)) return;
        if (B.Kind == TEXT("gilt_hound") || B.Kind == TEXT("quadriga") || B.Kind == TEXT("cinder_archer") || B.Kind == TEXT("sounder")
            || B.Kind == TEXT("horologist") || B.Kind == TEXT("keeper")
            || B.Kind == TEXT("lamp_moth") || B.Kind == TEXT("marble_mourner") || B.Kind == TEXT("porphyry_empress")) return;
        const FName HeroKind = B.Kind == TEXT("echo") ? B.EchoOf : B.Kind;
        if (HeroKind == TEXT("toxotes") && A != TEXT("shove") && A != TEXT("stock_strike") && !Execution) return;
        if (HeroKind == TEXT("kandelaptes") && A != TEXT("staff_sweep") && A != TEXT("folio_check") && !Execution) return;
        if (HeroKind == TEXT("alchemist") && A != TEXT("stock_check") && !Execution) return;
        if (A == TEXT("dodge") || A == TEXT("guard") || A == TEXT("revive") || A == TEXT("flask") ||
            A == TEXT("harvest") || A == TEXT("iron_oath") || A == TEXT("mirror_guard") ||
            A == TEXT("vespers") || A == TEXT("anchor") || A == TEXT("shield_rush") || A == TEXT("shoulder_break")) return;
        // Short checks present a different striking surface. Follow the
        // iron butt shoe, reinforced haft or book clasp through the shove.
        const bool ButtFirst = A == TEXT("stock_strike");
        const V Base = ButtFirst ? WeaponTip : WeaponBase;
        const V Tip = ButtFirst ? WeaponBase :
                      A == TEXT("mattock_check") ? Socket(B.Id, TEXT("check"), Along(Base, WeaponTip, .7f)) :
                      A == TEXT("folio_check") ? Socket(B.Id, TEXT("shield"), WeaponTip) : WeaponTip;
        const float Span = float(V::Dist(Tip, Base));
        if (Span < 5 || Span > 1480) return;
        const bool Spear = A == TEXT("sweep_3") && HeroKind == TEXT("martim");
        if (!Spear && !T.Blade.IsEmpty())
        {
            const FSample& Last = T.Blade.Last();
            const double Motion = V::DistSquared(Last.Tip, Tip);
            if (Motion < .04 && V::DistSquared(Last.Base, Base) < .04) return;
            const float Gap = B.Kind == TEXT("chain_warden") ? 510.f : 183.f;
            if (Time - Last.Time > .09f || Motion > Gap * Gap) T.Blade.Reset();
        }
        T.Colour = Execution ? Gold : B.IsHero() ? HeroColour(B.Kind) :
            B.Kind == TEXT("echo") ? Iris : B.Kind == TEXT("chain_warden") ? Moon : Copper;
        T.Width = Heavy ? 49.f : B.IsHero() ? 17.f : 23.f;
        if (HeroKind == TEXT("spatharios")) T.Width *= .64f;
        T.Tail = Heavy ? .192f : B.IsHero() ? .106f : .125f;
        if (Spear)
        {
            const float Fraction = Frame.Tick < B.FrozenUntil ? 0.f : Frame.PoseFraction;
            // A heavy contact holds this exact pose for six ticks. Keep
            // the ribbon attached through the pause, then resume without
            // mistaking the hold for a missing network sample.
            if (B.FrozenUntil > 0 && Frame.Tick <= B.FrozenUntil && T.SweepProgress >= 0 && !T.Blade.IsEmpty() &&
                FMath::Abs(T.SweepProgress * (B.Active - 1) - Delta) < .01f)
            {
                const float Held = Time - T.Blade.Last().Time - Fraction * Vigil::Dt;
                if (Held > 0 && Held < .09f)
                    for (FSample& Sample : T.Blade) Sample.Time += Held;
            }
            SpearSweep(T, B, Base, Tip, Delta, Fraction, Time);
            return;
        }
        RecordTrail<27>(T.Blade, FSample{Base, Tip, Time}, T.Tail);
    }

    inline V Interpolate(const V& A, const V& B, const V& C, const V& D, float T, float Left, float RightScale)
    {
        const V V0 = (C - A) * Left, V1 = (D - B) * RightScale;
        return B + T * (V0 + T * ((C - B) * 3 - V0 * 2 - V1 + T * ((B - C) * 2 + V0 + V1)));
    }

    void FShow::Trails()
    {
        for (auto It = State.Trails.CreateIterator(); It; ++It)
        {
            FTrack& Track = It.Value();
            if (Time - Track.Last > .41f) { It.RemoveCurrent(); continue; }
            auto& Samples = Track.Blade;
            if (Samples.Num() < 2) continue;
            if (Time - Samples.Last().Time > Track.Tail) { Samples.Reset(); continue; }
            V OldRoot = V::ZeroVector, OldTip = V::ZeroVector;
            float Old = 0;
            bool Started = false;
            for (int32 I = 1; I < Samples.Num(); ++I)
            {
                const FSample& A = Samples[FMath::Max(0, I - 2)];
                const FSample& B = Samples[I - 1];
                const FSample& C = Samples[I];
                const FSample& D = Samples[FMath::Min(Samples.Num() - 1, I + 1)];
                if (Time - C.Time > Track.Tail) continue;
                const double Spacing = V::DistSquared(B.Tip, C.Tip);
                // Neighbouring samples can represent unequal intervals at
                // variable refresh. Use the local fraction of each secant.
                const float Period = C.Time - B.Time;
                const float Left = Period > 0 && B.Time > A.Time ? Period / (C.Time - A.Time) : .5f;
                const float RightScale = Period > 0 && D.Time > C.Time ? Period / (D.Time - B.Time) : .5f;
                const int32 Sub = Spacing > 1800 ? (Density > .68f ? 5 : 3) :
                    Density > .68f && Spacing > 64 ? 3 : 1;
                for (int32 K = Started ? 1 : 0; K <= Sub; ++K)
                {
                    const float U = K / float(Sub);
                    const V Base = Interpolate(A.Base, B.Base, C.Base, D.Base, U, Left, RightScale);
                    const V Tip = Interpolate(A.Tip, B.Tip, C.Tip, D.Tip, U, Left, RightScale);
                    const float W = Sat(1 - (Time - FMath::Lerp(B.Time, C.Time, U)) / Track.Tail);
                    const V Root = Tip + Unit(Base - Tip) * (Track.Width * (.46f + .54f * W));
                    if (Started)
                    {
                        Patch(Hot(Track.Colour, .83f, Stroke), OldTip, Tip, Root, OldRoot, Old, W);
                        Patch(Glass(Track.Colour, .14f * W, 1.03f, Foil), OldTip, Tip, Root, OldRoot);
                        // A thrust can be parallel to its own shaft. Draw a
                        // second, view-facing edge so the trace cannot collapse.
                        Beam(Hot(Track.Colour, 2.42f, Stroke), OldTip, Tip, 4.8f * Old, 4.8f * W, Old, W);
                        Beam(Hot(Milk, 1.68f, Stroke), OldTip, Tip, 1.7f * Old, 1.7f * W, Old, W);
                    }
                    Started = true;
                    OldRoot = Root; OldTip = Tip; Old = W;
                }
            }
        }
        for (auto It = State.Flights.CreateIterator(); It; ++It)
        {
            FFlight& Shot = It.Value();
            const bool Charged = Shot.Kind == TEXT("glass_arrow"), Jet = Shot.Kind == TEXT("fire_jet");
            const bool Brine = Shot.Kind == TEXT("brine_jet");
            const bool FlameShot = Shot.Kind == TEXT("great_fire") || Shot.Kind == TEXT("ember") ||
                                   Shot.Kind == TEXT("fire_pot") || Shot.Kind == TEXT("cinder_arrow") || Jet;
            const float Life = Charged ? .136f : Jet || Brine ? .076f : .101f;
            if (Time - Shot.Last > Life) { It.RemoveCurrent(); continue; }
            if (Shot.Kind == TEXT("bronze_wave") || Shot.Kind == TEXT("bolt")) continue;
            auto& Path = Shot.Path;
            if (Path.IsEmpty()) Path.Add(FSample{Shot.Start, Shot.Start, Shot.Born});
            if (V::DistSquared(Shot.Position, Path.Last().Tip) > .5)
            {
                RecordTrail<19>(Path, FSample{Shot.Start, Shot.Position, Shot.Last}, Life);
            }
            const Tint C = FlameShot ? Fire : Brine ? Mint : Shot.Kind == TEXT("glass_shard") ? Shot.GlassTint(It.Key()) :
                           Shot.Kind == TEXT("glass_script") ? (BurningScript(Shot.Move, Shot.Power) ? Honey : Iris) :
                           Shot.Kind == TEXT("light_furrow") ? Honey : Gem;
            const float Width = Charged ? 17.f : Jet ? 21.f : 8.f;
            for (int32 J = 1; J < Path.Num(); ++J)
            {
                const FSample& A = Path[J - 1];
                const FSample& B = Path[J];
                if (Time - B.Time > Life) continue;
                const float Start = Sat(1 - (Time - A.Time) / Life), End = Sat(1 - (Time - B.Time) / Life);
                Beam(Hot(C, Charged ? 2.86f : 1.74f, Stroke), A.Tip, B.Tip, Width * Start, Width * End, Start, End);
                Beam(Hot(Charged || Brine ? Moon : Gold, 1.55f, Stroke), A.Tip, B.Tip, 2.7f * Start, 2.7f * End, Start, End);
                if (Charged)
                    Beam(Hot(Lapis, .83f, Stroke), Ground(A.Tip), Ground(B.Tip), 18 * Start, 19 * End, Start, End, true);
            }
        }
    }
}
