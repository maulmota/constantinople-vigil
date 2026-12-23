namespace VigilFX
{
    void FShow::HourBody(const FVigilBody& B, int32 Age)
    {
        const FName Action = B.Action;
        const V F = Direction(B.Yaw), U = Side(F);
        const V Axis = Socket(B.Id, TEXT("axis"), B.World(3.15f));
        const V Sun = Socket(B.Id, TEXT("sun"), Axis - U * 63 + Up * 41);
        const V Satellite = Socket(B.Id, TEXT("moon"), Axis + U * 63 - Up * 41);
        const V Hub = Socket(B.Id, TEXT("ratchet"), B.World(1.42f));
        const V Tooth = Socket(B.Id, TEXT("tooth"), Hub + F * 98);
        const bool Backwards = B.Phase > 1;
        const bool Eclipse = Action == TEXT("hour_eclipse");
        const bool TurnDial = Action == TEXT("hour_noon") && Age < VigilHour::Release;
        const int32 Elapsed = Age - B.Windup;
        const float Wind = Sat(float(Age) / FMath::Max(1, B.Windup));
        const float Occlusion = Eclipse ? Ease(Sat(1.f - FMath::Abs(Age - 60) / 14.f)) : 0.f;
        const float Respite = Time - State.LastChime;
        if (Action == TEXT("staggered"))
        {
            if (!State.Arrested || Respite < 0 || Respite > .57f) return;
            // One reversed train of broken teeth. It can only begin on the
            // server's hourBroken event, never on an ordinary stagger.
            const float Strength = Sat(1 - Respite / .57f);
            for (int32 I = 0; I < 9; ++I)
            {
                const float T = Sat((Respite * 2.47f - I * .083f));
                if (T <= 0) continue;
                const V D = Rotate(F, U, (Backwards ? -1 : 1) * T * 2.35f);
                const V A = Hub + D * (98 + 25 * T) + Up * (T * (44 - 72 * T));
                Beam(Glass(Gold, Strength, 1.34f), A + D * 8, A - D * 5, 6, 3);
            }
            return;
        }
        const float Bright = (TurnDial ? 1.26f : .43f) * (1 - Occlusion);
        Shine(Sun, TurnDial ? 61 : 47, Honey, Bright);
        Shine(Satellite, 43, Moon, .23f + .49f * Occlusion);
        if (Eclipse)
        {
            const float Closing = Sat(Age / 48.f) * Sat((120 - Age) / 48.f);
            // The moving moon and its physical shutter provide the blackout.
            // Frame the real occluder, leaving its centre deliberately open.
            if (Closing > .001f)
            {
                const float R = 22 + (1 - Occlusion) * 14;
                Circle(Hot(Honey, Closing * (1.5f - Occlusion), Stroke), Sun, R, 5,
                       0, Tau, U, Up, 0, 32);
                Circle(Glass(Moon, Closing * .92f, 1.34f), Satellite, R + 2, 2.14f,
                       0, Tau, U, Up, 0, 32);
                const V Centre = Along(Sun, Satellite, .5f) + F * 6;
                for (int32 I = 0; I < 12; ++I)
                {
                    const V D = Rotate(U, Up, Tau * I / 12.f - Closing * VigilHour::Tooth);
                    Beam(Glass(I < 6 ? Honey : Moon, Closing, 1.17f),
                         Centre + D * 85, Centre + D * (85 + (I % 3 ? 7 : 14)), 3.7f, 1.5f);
                }
                Lamp(Satellite + F * 42, Moon, Occlusion * 1.37f, 166);
            }
            return;
        }

        if (TurnDial)
        {
            const float Pulse = Age < VigilHour::Settle ? 0.f : Sq(Frac((Age - VigilHour::Settle) / 40.f));
            const float Span = VigilHour::Tooth * (Backwards ? 1 : -1) * Sat(float(Age) / VigilHour::Settle);
            // One ratchet index, then three distinct hard catches. The
            // brightness is local to the pallet, away from a guard tell.
            if (Age > 0)
                Circle(Hot(Gold, .97f, Stroke), Hub, 98, 6, 0, Span, F, U, 0, 11);
            Shine(Tooth, 22 + Pulse * 19, Gold, .59f + .53f * Pulse);
            Lamp(Tooth + F * 16, Honey, .68f + Pulse * .79f, 149);
            return;
        }
        const bool Return = Action == TEXT("hour_return");
        const bool SightLine = Action == TEXT("hour_sight");
        if ((!Return && !SightLine && Action != TEXT("hour_sweep")) || Elapsed >= B.Active) return;
        const int32 Sample = FMath::Clamp(Elapsed, 0, VigilHour::SweepTicks - 1);
        const V Pivot = Socket(B.Id, TEXT("pivot"), B.World(VigilHour::BladeHeight));
        const V Heading = SightLine ? F : Direction(B.Yaw + VigilHour::SweepAngle(Return, Sample));
        const V Heel = Socket(B.Id, TEXT("heel"), Pivot + Heading * (100 * VigilHour::BladeInner));
        const V Blade = Socket(B.Id, TEXT("needle"), Pivot + Heading * (100 * VigilHour::BladeOuter));
        const V Lens = Socket(B.Id, TEXT("lens"), Blade);
        if (Elapsed < 0)
        {
            const float Ready = Ease(Sat((Wind - .32f) / .68f));
            if (Ready > .01f)
            {
                const V Edge = Along(Blade, Heel, .21f * Ready);
                Beam(Glass(Pearl, Ready, 1.23f), Blade, Edge, 3.1f, .57f);
                Billboard(Hot(Pearl, Ready * 1.34f, Star), Lens, 17 * Ready, 23 * Ready);
            }
            return;
        }
        if (SightLine)
        {
            // One glint refracted through the articulated glass at release.
            // Its origin and clip distance match the authoritative 13 m ray.
            const V Start = Pivot + F * (100 * VigilHour::BladeInner);
            const float Run = Sight(Start, 1300, F);
            const V End = Start + F * Run;
            const float Strength = Sat(1 - Elapsed / float(FMath::Max(1, B.Active)));
            const float Split = float(V::DotProduct(Lens - Start, F));
            if (Run > Split)
            {
                Beam(Glass(Pearl, .95f * Strength, 1.52f), Lens, End, 7.8f * Strength, 3.25f);
                Beam(Hot(Moon, 1.47f * Strength, Stroke), Lens, End, 21, 11);
                for (int32 Sign : {-1, 1})
                {
                    const V Splay = U * (Sign * 17 * Strength);
                    Beam(Glass(Moon, .62f * Strength, 1.19f), Lens, End + Splay, .73f, 3);
                }
                Shine(Lens, 37, Moon, 1.23f * Strength);
            }
            return;
        }

        // This is a brass hand with a thin cutting edge. Trace only already
        // traversed samples, in reverse order on the answering stroke.
        constexpr float Inner = 100 * VigilHour::BladeInner, Outer = 100 * VigilHour::BladeOuter;
        V A = Heel, C = Blade;
        const V Lip = Side(Heading) * ((Return ? 1 : -1) * (100 * VigilHour::BladeWidth));
        Beam(Glass(Pearl, .94f, 1.31f), A + Lip, C + Lip, 2.1f, 3.4f);
        Shine(Lens, 29, Pearl, .83f);
        for (int32 I = 1; I <= FMath::Min(6, Sample); ++I)
        {
            const V D = Direction(B.Yaw + VigilHour::SweepAngle(Return, Sample - I));
            const float Radius = Sight(Pivot, Outer, D);
            if (Radius <= Inner) break;
            const V Base = Pivot + D * Inner, Tip = Pivot + D * Radius;
            const float Fade = Sq(1 - (I - 1) / 6.f);
            Patch(Glass(Honey, .26f * Fade, 1.14f), A, C, Tip, Base);
            Beam(Hot(Pearl, 1.24f * Fade, Stroke), C, Tip, 7, 4);
            A = Base; C = Tip;
        }
    }

    void FShow::HourEvent(const FVigilEvent& E, const FVigilBody& B)
    {
        const FName Type = E.Type, Move = E.Move;
        const V F = Direction(B.Yaw);
        const V Tooth = Socket(B.Id, TEXT("tooth"), B.World(1.42f) + F * 98);
        const V Axis = Socket(B.Id, TEXT("axis"), B.World(3.15f));
        if (Type == TEXT("spawn"))
        {
            Sparks(Ground(B.World(), 5), Up, 22, .83f, Copper);
            Flare(Axis, Honey, 1.7f, .49f, 268);
            return;
        }
        if (Type == TEXT("bossPhase"))
        {
            Sparks(Tooth, F, 14, .72f, Gold);
            return;
        }
        // The up-to-four invitation records share the same opening click.
        // The turn itself is read directly from the replicated warning age.
        if (Type == TEXT("telegraph")) return;
        if (Type == TEXT("swing"))
        {
            if (Move == TEXT("hour_sweep") || Move == TEXT("hour_return"))
            {
                const V D = Direction(B.Yaw + VigilHour::SweepAngle(Move == TEXT("hour_return"), 0));
                const V Tip = Socket(B.Id, TEXT("needle"), B.World(VigilHour::BladeHeight) +
                                     D * (100 * VigilHour::BladeOuter));
                Cue(ESign::Flare, Tip, D, Pearl, 22, .127f);
            }
            return;
        }
        if (Move == TEXT("hour_noon"))
        {
            if (E.Amount > 0 && Type != TEXT("hourBroken"))
            {
                Sparks(Tooth, F, 8, .54f, Honey);
                Cue(ESign::Flare, Tooth, F, Gold, 17, .14f);
                return;
            }
            State.Arrested = Type == TEXT("hourBroken");
            State.LastChime = Time;
            if (Time - State.LastPlate > .19f) State.LastNoon.Count = 0;
            const V P = State.Arrested ? Tooth : Axis;
            const Tint Colour = State.Arrested ? Copper : Gold;
            if (State.Arrested)
            {
                for (int32 I = 0; I < 11; ++I)
                {
                    const V Aim = Rotate(F, Side(F), (I - 5) * .29f);
                    Emit(EFragment::Flake, P, Aim * Between(93, 216) + Up * Between(76, 227),
                         I % 2 ? Copper : Gold, Between(2.6f, 5.2f), .72f);
                }
            }
            Sparks(P, F, 28, 1.05f, Colour);
            Flare(P, Colour, 2.7f, .29f, 296);
            Cue(ESign::Flare, P, F, Colour, 39, .21f);
            return;
        }
        const bool Eclipse = Move == TEXT("hour_eclipse");
        const bool GlassTip = Move == TEXT("hour_sight");
        const V HitPoint = Eclipse ? Axis : Socket(B.Id, TEXT("needle"), Vigil::World(E.X, E.Z, E.Y));
        const Tint Colour = Eclipse || GlassTip ? Moon : Honey;
        Sparks(HitPoint, Direction(E.Yaw), Eclipse ? 8 : 17, .81f, Colour);
        Flare(HitPoint, Colour, Eclipse ? .71f : 1.69f, .19f, 176);
        if (!Eclipse) Cue(ESign::Flare, HitPoint, Direction(E.Yaw), Pearl, GlassTip ? 35 : 19, .16f);
    }

    // The only countdown over the open footprint is three small cut stars.
    // The rest of the mechanism sits on the paving, under the fighter.
    void FShow::Latch(const VigilNoon::FDial& Dial, float Fade, bool Done)
    {
        const V G = Dial.G, F = Direction(Dial.Final), U = Side(F);
        const FBrush Dark = Glass(0x0a0e18, .93f * Fade, .35f);
        const FBrush Ivory = Glass(Pearl, .98f * Fade, 1.31f);
        const FBrush Brass = Glass(Honey, .97f * Fade, 1.09f);
        // A crescent cut from the ivory plate remains visible during the
        // turn. Its horns point into the future pocket from the first tick.
        for (int32 J = 0; J < 12; ++J)
        {
            const float S = J / 12.f, T = (J + 1) / 12.f;
            const V A = Rotate(F, U, (S - .5f) * 3.85f);
            const V B = Rotate(F, U, (T - .5f) * 3.85f);
            Patch(Ivory, G + A * 74, G + B * 74,
                  G + B * (73 - 12 * Sin(UE_PI * T)), G + A * (73 - 12 * Sin(UE_PI * S)));
        }
        if (Done) return;
        // Fifteen individual sockets match the replicated two-tick notches.
        // Leave a small gap at the clasp even when the lock is full.
        const bool Ready = Dial.Progress == 15;
        const float Arc = (Tau - .33f) / 15;
        for (int32 J = 0; J < 15; ++J)
        {
            const float Start = .165f + J * Arc;
            const V A = Rotate(F, U, Start), B = Rotate(F, U, Start + Arc * .87f);
            const bool Latched = J < Dial.Progress;
            Patch(Dark, G + A * 58, G + B * 58, G + B * 42, G + A * 42);
            const float Radius = Latched ? 45.f : 53.f;
            Patch(Latched ? Ivory : Brass, G + A * 56, G + B * 56, G + B * Radius, G + A * Radius);
        }
        if (Ready)
        {
            const V Tooth = G + F * 51;
            Patch(Ivory, Tooth - F * 12, Tooth - U * 9, Tooth + F * 12, Tooth + U * 9);
            Circle(Hot(Pearl, .78f, Stroke), G, 57, 4, 0, Tau, F, U, 0, 32);
        }
        const V Carrier = Dial.Hint;
        Panel(Dark, Carrier, Right * 22.5, Vertical * 8.4);
        for (int32 Sign : {-1, 1})
        {
            const V SideA = Carrier + Right * (22.5 * Sign);
            Tri(Dark, SideA - Vertical * 8.4, SideA + Vertical * 8.4, SideA + Right * (2.5 * Sign));
        }
        for (int32 J = -1; J <= 1; ++J)
        {
            const V At = Carrier + Right * (14 * J);
            // Viewed from the front, the left shutter closes first.
            if (1 - J >= Dial.Stars) continue;
            const float Clock = Frac((Dial.Age - VigilHour::Settle) / 40.f);
            const float Size = 5.35f + (Dial.Age >= VigilHour::Settle ? 1.15f * Sq(Clock) : 0);
            // Eight ivory petals on black match the three physical 55 mm
            // shutter inlays. Use the same 11 mm half-width at 26.5 mm
            // from the pin so the short diagonals survive a distant view.
            const V X = Right * Size, Y = Vertical * Size;
            for (int32 Ray = 0; Ray < 8; ++Ray)
            {
                const float Angle = Ray * (Tau / 8.f);
                const V D = Rotate(X, Y, Angle), Tangent = Rotate(Y, -X, Angle);
                const V Root = At + D * (13. / 55.);
                const V Shoulder = At + D * (26.5 / 55.);
                Patch(Ivory, Root, Shoulder + Tangent * .2, At + D, Shoulder - Tangent * .2);
            }
            Circle(Ivory, At, Size * (18.f / 55.f), Size * (8.f / 55.f), 0, Tau, Right, Vertical, 0, 12);
            if (Ready) Billboard(Hot(Gold, .67f, Halo), At, Size * 1.29f, Size * 1.29f);
        }
    }

    void FShow::PlateFurniture(const VigilNoon::FLayout& Layout, const FNoonMask& Mask, float Fade, bool Done)
    {
        using Band = FNoonMask::EBand;
        const bool Jammed = Done && State.Arrested;
        const int32 Age = Layout.Dials[0].Age;
        const float LastBeat = Age < VigilHour::Settle ? 0.f : Sq(Frac((Age - VigilHour::Settle) / 40.f));
        const FBrush GlowInlay = Glass(Pearl, .98f * Fade, 1.47f);
        const FBrush Gilt = Glass(Honey, .92f * Fade, 1.23f);
        const FBrush CopperInlay = Glass(Jammed ? Moon : Danger, .96f * Fade, 1.14f + .18f * LastBeat);
        const FBrush Line = Glass(0x0b0912, .96f * Fade, .39f);
        const FBrush Recess = Glass(0x0b1a2b, .86f * Fade, .66f);
        const FBrush LitArea = Glass(Done ? (Jammed ? 0x294965 : 0xffc267) : 0x8d1714,
                                     Fade * (Done ? .88f : .76f), Done ? 1.24f : .82f + LastBeat * .19f);

        Mask.Cells([&](Band Fill, const V& A, const V& B, const V& C, const V& D)
        {
            const auto& Ink = Fill == Band::Shade ? Recess : LitArea;
            if (V::DistSquared(A, D) < 1.e-8) Tri(Ink, A, B, C);
            else if (V::DistSquared(B, C) < 1.e-8) Tri(Ink, A, B, D);
            else Patch(Ink, A, B, C, D);
        });

        // Leave a full brush-width on the lit side of every curved cut.
        // Hatching uses the same merged intervals as the plate itself.
        if (!Done)
        {
            double Low = 0, High = 0;
            for (int32 J = 0; J < Mask.Count; J += 1)
            {
                const auto& C = Mask.Discs[J];
                if (!(C.Bits & 0x55u)) continue;
                Low = FMath::Min(Low, C.X - C.R);
                High = FMath::Max(High, C.X + C.R);
            }
            for (double X = Low + 27; X < High; X += 40)
            {
                Mask.Intervals(X, [&](Band Fill, const FNoonMask::FEdge& A, const FNoonMask::FEdge& B)
                {
                    if (Fill != Band::Light || B.Y - A.Y < 24) return;
                    for (double Y = A.Y + 12; Y + 8 < B.Y; Y += 48)
                    {
                        const V Mid = Mask.At(X, Y), Arm = Mask.YAxis * 8;
                        if (Mask.Region(Mid + Mask.XAxis * 3) != Band::Light ||
                            Mask.Region(Mid - Mask.XAxis * 3) != Band::Light) continue;
                        Beam(Line, Mid - Arm, Mid + Arm, 4.1f, 3.1f, 1, 1, true);
                    }
                });
            }
        }
        // A bright double rim belongs exclusively to a recess. Single
        // crimson outer edges and crossed teeth mark the exposed portion.
        Mask.Boundary([&](const V& Centre, float R, const V& A, const V& B, Band In, Band Outward)
        {
            const bool Shelter = In == Band::Shade || Outward == Band::Shade;
            const float Step = (Shelter ? In == Band::Shade : In == Band::Light) ? -1.f : 1.f;
            const auto BandAt = [&](const FBrush& Ink, float Near, float Far)
            {
                const float Inner = R + Near * Step, Outer = R + Far * Step;
                Patch(Ink, Centre + A * Inner, Centre + B * Inner, Centre + B * Outer, Centre + A * Outer);
            };
            BandAt(Line, 0, Shelter ? 16 : 10);
            BandAt(Shelter ? GlowInlay : CopperInlay, 1.8f, Shelter ? 6.8f : 8.2f);
            if (Shelter) BandAt(GlowInlay, 10.1f, 13.3f);
        });
        for (int32 I = 0; I < Layout.Count; ++I)
        {
            const auto& Dial = Layout.Dials[I];
            const V F = Direction(Dial.Angle), Across = Side(F);
            bool Hidden = false;
            for (int32 J = 0; J < Layout.Count; ++J)
            {
                const auto& Other = Layout.Dials[J];
                if (V::DistSquared2D(Dial.G, Other.G) < 108 * 108 &&
                    (Other.Progress > Dial.Progress || (Other.Progress == Dial.Progress && J < I)))
                    Hidden = true;
            }
            // The gold hand is cut into short blocks, so a crossing shadow
            // interrupts its reflection instead of drawing over the refuge.
            if (!Done)
            {
                for (int32 J = 0; J < 11; ++J)
                {
                    const V P = Dial.D - F * (J * 21 + 17);
                    if (Mask.Region(P) != Band::Light || Mask.Region(P + F * 10) != Band::Light ||
                        Mask.Region(P - F * 10) != Band::Light) continue;
                    Beam(Gilt, P + F * 9, P - F * 9, J % 3 == 0 ? 6.2f : 2.7f, -1, 1, 1, true);
                    if (J == 7)
                    {
                        for (int32 Sign : {-1, 1})
                        {
                            const V Arm = F * 12 + Across * (12 * Sign);
                            if (Mask.Region(P + Arm) != Band::Light || Mask.Region(P - Arm) != Band::Light) continue;
                            Beam(Line, P - Arm, P + Arm, 9, -1, 1, 1, true);
                            Beam(CopperInlay, P - Arm, P + Arm, 4.8f, -1, 1, 1, true);
                        }
                    }
                }
            }
            if (!Hidden) Latch(Dial, Fade, Done);
        }
    }

    void FShow::NoonFloor()
    {
        if (Noon.Count)
        {
            State.LastNoon = Noon;
            State.LastPlate = Time;
            State.LastChime = -10;
            const FNoonMask Mask(Noon);
            PlateFurniture(Noon, Mask, 1, false);
            return;
        }
        // A cancelled cast can never create an afterimage. Retain positions
        // briefly for a terminal event in the next network snapshot.
        const float Since = Time - State.LastChime;
        if (Since >= 0 && Since < .24f && State.LastChime >= State.LastPlate)
        {
            auto& Cached = State.LastNoon;
            for (int32 I = 0; I < Cached.Count; ++I)
            {
                auto& Dial = Cached.Dials[I];
                Dial.D.Z = Dial.G.Z = Dial.Lamp.Z = Floor + .9f;
            }
            const FNoonMask Mask(Cached);
            PlateFurniture(Cached, Mask, Sq(1 - Since / .24f), true);
        }
        else if (Time - State.LastPlate > .19f) State.LastNoon.Count = 0;
    }
}
