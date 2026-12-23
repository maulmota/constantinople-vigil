namespace VigilFX
{
    // The nave inlay advances one V every .45 m. These are the dimensions
    // of the original world-space shader in centimetres, independent of LOD.
    constexpr float PitchCm = 45.f, TipCm = 24.5f, DoubleCm = 8.8f;
    constexpr float WingCm = PitchCm * .37f, HeelCm = TipCm - 36.f * .37f;

    float FShow::Sight(const V& P, float Length, const V& Dir) const
    {
        // Ask the exact collision function used by the host. Clip the warning
        // behind solid cover, including columns dropped after the wind-up.
        const auto Hidden = [&](float D)
        {
            const V Q = P + Dir * D;
            return VigilArena::Blocked(Frame, float(-P.Y * .01), float(P.X * .01), float(-Q.Y * .01), float(Q.X * .01));
        };
        if (!Hidden(Length)) return Length;
        float Low = 0, High = Length;
        for (int32 I = 0; I < 10; ++I)
        {
            const float Mid = (Low + High) * .5f;
            if (Hidden(Mid)) High = Mid; else Low = Mid;
        }
        return Low;
    }

    float FShow::ClearView(const V& P, float Margin, bool IncludeBosses) const
    {
        // One optical corridor per party member keeps oil, persistent fire
        // and stained-glass highlights out of the column between eye and face.
        float Alpha = 1;
        for (const FVigilBody& B : Frame.Bodies)
        {
            if (B.Out || B.RungOut) continue;
            const bool Boss = IncludeBosses && B.IsBoss() && B.Live();
            if (!B.IsHero() && !Boss) continue;
            const V Ray = Flat(B.World(), 0) - Flat(Camera, 0);
            const V Diff = Flat(P - Camera, 0);
            const float T = Sat(float(V::DotProduct(Diff, Ray) / FMath::Max(1., Ray.SizeSquared())));
            const float D = float((Diff - Ray * T).Size());
            // Treat every Empress identically, including the doubles. Keep
            // the split clue, clapper and raised hands clear through a blast.
            const float Clearance = Boss ? Margin + FMath::Clamp(B.Radius * 48.f, 21.f, 62.f) : Margin;
            Alpha = FMath::Min(Alpha, Ease(Sat((D - Clearance) / 52.f)));
        }
        return Alpha;
    }

    void FShow::Warning(const FThreat& W)
    {
        if (W.Length <= 0 || (!W.Line && W.Sweep <= 0)) return;
        const bool Red = W.Red;
        const bool VeinAttack = W.Move == TEXT("vein");
        const bool Twin = W.Move == TEXT("reflection");
        const bool River = W.Move == TEXT("burning_river");
        const bool WideChain = !Red && !W.Line &&
            (W.Move == TEXT("sweep_high") || W.Move == TEXT("sweep_low"));
        const float P = W.Progress;
        const V Pos = W.P;
        const Tint Edge = Red ? Danger : Twin ? Moon : Milk;
        const Tint LineColour = Red ? 0xcb1114 : Twin ? 0x4978a1 : 0xb49569;
        const float Bright = (Red ? 1.2f : .72f) + Sq(P) * (Red ? 1.47f : 1.f);
        const float Thickness = WideChain ? 5.62f + P * 1.31f : !Red && W.Line ? 2.25f + P * .39f :
                                (River ? 6.5f : Red ? 4.1f : 2.6f) + P * 1.45f;
        // Pale silk spreads from the attacker to the strike distance.
        // A continuous wash remains visible between the incised chevrons,
        // even against reflected windows on the pale marble.
        const bool GuardLane = W.Line && !Red;
        const bool WaterLane = GuardLane && Frame.State == TEXT("drowned");
        const bool DarkGround = GuardLane || (!Red &&
            (W.Move == TEXT("keeper_sweep") || W.Move == TEXT("keeper_oil")));
        // Leave the guardable ivory carvings intact on both floors.
        // A pale wash on pale marble disappears against window reflections,
        // while the same opaque ochre on water suggests a solid walkway.
        const auto Inlay = WideChain ? Glass(0xac9263, .034f + .025f * P, .87f) :
            WaterLane ? Glass(0x1d7694, .29f + .13f * P, .86f) :
            DarkGround ? Glass(0x18162c, .44f + .22f * P, .68f) :
            Glass(LineColour, W.ActiveRiver ? .43f : Red ? .37f + .19f * P : .16f + .09f * P,
                                 Red ? .78f : .93f, Red ? Stress : Plain);
        const auto Fill = WideChain ? Glass(Milk, .021f + .076f * Ease(P), .93f) :
            WaterLane ? Glass(0x55bcce, .13f + .17f * Ease(P), .95f) :
            DarkGround ? Glass(Twin ? 0x1e385e : 0x2b233b, .19f + .25f * Ease(P), .63f) :
            Red ? Glass(Edge, .25f * P, .85f + .25f * P, Stress) :
            Glass(Edge, .10f + .26f * Ease(P), .94f + .17f * P);
        const auto Luminous = Hot(Edge, W.ActiveRiver ? 1.21f : Bright, Stroke);
        const auto Outline = Glass(0x1a100c, W.ActiveRiver || !Red ? .98f : .74f, .3f);
        const auto Ink = Glass(Edge, Red ? .95f : .81f, .69f + .38f * P);
        const auto Mark = Glass(Edge, W.ActiveRiver || !Red ? .96f : .79f, (Red ? .65f : 1.04f) + .32f * P);
        const auto Chevron = [&](const V& A, const V& Apex, const V& B)
        {
            // Directly underprint each cut. Bright marble reflections can
            // otherwise erase an ivory guardable sweep at glancing angles.
            if (!Red)
            {
                Beam(Outline, A, Apex, 8.1f, 10.2f, 1, 1, true);
                Beam(Outline, B, Apex, 8.1f, 10.2f, 1, 1, true);
            }
            const float Weight = WideChain ? 5.04f : 3.4f;
            Beam(Mark, A, Apex, Weight, Weight + 1.4f, 1, 1, true);
            Beam(Mark, B, Apex, Weight, Weight + 1.4f, 1, 1, true);
        };
        const auto Frieze = [&](const V& Base, const V& Axis, const V& In, float Span, float Inside)
        {
            if (Red && Inside > DoubleCm && Span > 2 * DoubleCm)
                Beam(Mark, Base + In * DoubleCm + Axis * DoubleCm, Base + In * DoubleCm + Axis * (Span - DoubleCm),
                     3.2f, -1, 1, 1, true);
            if (Inside < TipCm + 2) return;
            for (float U = PitchCm * .5f; U + WingCm < Span; U += PitchCm)
            {
                const V Mid = Base + Axis * U;
                Chevron(Mid - Axis * WingCm + In * HeelCm, Mid + In * TipCm, Mid + Axis * WingCm + In * HeelCm);
            }
        };
        const auto StrokeLine = [&](const V& A, const V& B)
        {
            if (!Red && W.Line)
            {
                // No centre highlight or halo on a flat ivory strip.
                Beam(Glass(0x201910, .72f, .66f), A, B, Thickness + 2.8f, -1, 1, 1, true);
                Beam(Mark, A, B, Thickness, -1, 1, 1, true);
                return;
            }
            Beam(Outline, A, B, Thickness + (W.ActiveRiver ? 9.f : Red ? 3.5f : 7.5f), -1, 1, 1, true);
            Beam(Ink, A, B, Thickness, -1, 1, 1, true);
            Beam(Luminous, A, B, Thickness * 2.4f, -1, 1, 1, true);
        };
        const auto Notch = [&](const V& C, const V& F, float S)
        {
            const V U = F * S, J = Side(U);
            if (Red)
            {
                // Crossed incisions make a forbidden guard legible in greyscale.
                if (River)
                {
                    const float Weight = W.ActiveRiver ? 12.9f : 8.6f;
                    Beam(Outline, C - U - J * .72, C + U + J * .72, Weight, -1, 1, 1, true);
                    Beam(Outline, C + U - J * .72, C - U + J * .72, Weight, -1, 1, 1, true);
                }
                const float Weight = W.ActiveRiver ? 6.1f : River ? 4.9f : 3.2f;
                Beam(Ink, C - U - J * .72, C + U + J * .72, Weight, -1, 1, 1, true);
                Beam(Ink, C + U - J * .72, C - U + J * .72, Weight, -1, 1, 1, true);
            }
            else
            {
                Patch(Ink, C - U, C - J * .55, C + U, C + J * .55);
            }
        };

        if (W.Line)
        {
            const V F = W.Facing, Y = Side(F);
            const float H = W.Width;
            if (H <= .1f) return;
            // The shape and value of the ivory guard marks never change.
            // Repeat the active reservoir just inside the attacker's end.
            if (W.Move == TEXT("jet_1") && !Red)
                if (const auto* Owner = Frame.Find(W.By); Owner && BrineSelected(*Owner))
                {
                    const float Reach = Sight(Pos, FMath::Min(W.Length, 172.f), F);
                    if (Reach > 72)
                    {
                        const V At = Pos + F * (Reach - 29);
                        const float Size = FMath::Min(H * .34f, 14.f);
                        Patch(Glass(0x124264, .93f, .94f), At - F * 24, At + Y * Size, At + F * 11, At - Y * Size);
                        Beam(Hot(Mint, .94f + P, Ripple), At - F * 18, At + F * 7, 1, Size, 1, 1, true);
                        Beam(Glass(Moon, .86f, 1.13f), At - F * 14 - Y * 3, At - Y * 7, 1, 2.8f, 1, 1, true);
                    }
                }
            const int32 N = W.By ? FMath::Clamp(FMath::CeilToInt(2 * H / 19), 2, 24) : 1;
            V Prev = Pos - Y * H;
            float Before = W.By ? Sight(Prev, W.Length, F) : W.Length;
            float Center = W.Length;
            for (int32 I = 1; I <= N; ++I)
            {
                const V At = Pos + Y * (2 * H * I / N - H);
                const float Next = W.By ? Sight(At, W.Length, F) : W.Length;
                if (I == (N + 1) / 2) Center = Next;
                Patch(Inlay, Prev, Prev + F * Before, At + F * Next, At);
                const float L = FMath::Min(Before, P * W.Length);
                const float R = FMath::Min(Next, P * W.Length);
                if (!W.ActiveRiver) Patch(Fill, Prev, Prev + F * L, At + F * R, At);
                const V CapA = Prev + F * Before, CapB = At + F * Next;
                StrokeLine(CapA, CapB);
                if (Red && FMath::Min(Before, Next) > DoubleCm)
                    Beam(Mark, CapA - F * DoubleCm, CapB - F * DoubleCm, 3.2f, -1, 1, 1, true);
                if (P * W.Length < FMath::Min(Before, Next))
                    Beam(Luminous, Prev + F * L, At + F * R, 11.f, -1, 1, 1, true);
                if (I == 1)
                {
                    StrokeLine(Prev, CapA);
                    Frieze(Prev, F, Y, Before, H);
                }
                if (I == N)
                {
                    StrokeLine(At, CapB);
                    Frieze(At, F, -Y, Next, H);
                }
                Prev = At; Before = Next;
            }
            StrokeLine(Pos - Y * H, Pos + Y * H);
            if (H > 39)
            {
                Frieze(Pos - Y * H, Y, F, 2 * H, Center);
                for (float U = PitchCm * .5f; U + WingCm < H; U += PitchCm)
                    for (int32 Sign : {-1, 1})
                    {
                        const V Row = Pos + Y * (Sign * U);
                        const float Reach = W.By ? Sight(Row, W.Length, F) : W.Length;
                        if (Reach > TipCm + 2)
                            Chevron(Row + F * (Reach - HeelCm) - Y * WingCm, Row + F * (Reach - TipCm),
                                    Row + F * (Reach - HeelCm) + Y * WingCm);
                    }
            }
            if (WaterLane && H > 37.f) Shoal(W);
            if (WakeMove(W.Move) && !Red) GateRail(W);
            const float Step = FMath::Clamp(H, 54.f, 110.f);
            for (float D = Step * .5f; D + 12 < Center; D += Step)
            {
                const V C = Pos + F * D;
                const float Size = FMath::Min(W.ActiveRiver ? 18.f : River ? 15.f : 10.f, H * .29f);
                if (Red || H <= TipCm + 2) Notch(C, F, Size);
                if (VeinAttack)
                {
                    const V B = C + Y * (H * .22 * Sin(.14f * D));
                    Beam(Hot(Gold, 2.7f, Foil), C - F * (Step * .5f), B, 4, 2, 1, 1, true);
                    Beam(Hot(Gold, 2.7f, Foil), B, C + F * (Step * .5f), 2, 4, 1, 1, true);
                    if (Chance(3)) Emit(EFragment::Leaf, B, Up * 62, Gold, 3, .5f, 34);
                }
            }
            if (Red && P > .48f)
            {
                const float Here = Frame.Local() ? float(V::DotProduct(Frame.Local()->World() - Pos, F)) : Center * .5f;
                if (W.ActiveRiver && Frame.Local())
                {
                    const V Body = Frame.Local()->World();
                    const float SideOffset = float(V::DotProduct(Body - Pos, Y));
                    const float ViewSide = V::DotProduct(Camera - Body, F) > 0 ? 1.f : -1.f;
                    const V FlameBase = Pos + F * FMath::Clamp(Here + ViewSide * 78, 0.f, Center)
                                     + Y * FMath::Clamp(SideOffset, -H * .73f, H * .73f);
                    const float NearBank = Sat(1 - (FMath::Abs(SideOffset) - H - 26) / 230.f);
                    const float Pulse = 1 + .068f * Sin(Time * 11.51f) + .032f * Sin(Time * 20.97f);
                    if (NearBank > 0)
                        Lamp(FlameBase + Up * 89, 0xff8735, NearBank * Pulse * 7.1f, 319, true);
                }
                else Lamp(Pos + F * FMath::Clamp(Here, 0.f, Center) + Up * 42, Danger, 2 * P * Flash, 204);
            }
        }
        else
        {
            const float Angle = W.Angle - .5f * W.Sweep;
            const int32 N = Segments(W.Length, W.Sweep);
            const bool Occluded = W.By && W.Move != TEXT("column") && W.Move != TEXT("anchor") && W.Move != TEXT("rain");
            V A = TurnXY(Angle);
            float Before = Occluded ? Sight(Pos, W.Length, A) : W.Length;
            const float Run = W.Length * W.Sweep;
            float MarkAt = PitchCm * .5f;
            int32 Ordinal = 0;
            for (int32 I = 1; I <= N; ++I)
            {
                const V B = TurnXY(Angle + W.Sweep * I / N);
                const float After = Occluded ? Sight(Pos, W.Length, B) : W.Length;
                const V Q = Pos + A * Before, R = Pos + B * After;
                Tri(Inlay, Pos, Q, R);
                const float L = FMath::Min(Before, P * W.Length);
                const float M = FMath::Min(After, P * W.Length);
                Tri(Fill, Pos, Pos + A * L, Pos + B * M);
                if (WideChain && FMath::Abs(After - Before) < 36)
                {
                    // Meet the two strips on exactly the same radius at
                    // each vertex. A run of independent beams can leave
                    // subpixel holes against the mirrored windows.
                    const auto Band = [&](const FBrush& Inked, float Width)
                    {
                        const V X = A * (.5f * Width), Y = B * (.5f * Width);
                        Patch(Inked, Q - X, R - Y, R + Y, Q + X);
                    };
                    Band(Outline, Thickness + 7.5f);
                    Band(Ink, Thickness);
                    Band(Luminous, Thickness * 1.82f);
                }
                else StrokeLine(Q, R);
                if (Red && FMath::Min(Before, After) > DoubleCm)
                    Beam(Mark, Q - A * DoubleCm, R - B * DoubleCm, 3.2f, -1, 1, 1, true);
                if (P > .08f && P * W.Length < FMath::Min(Before, After))
                    Beam(Luminous, Pos + A * L, Pos + B * M, 12.f, -1, 1, 1, true);
                if (W.Sweep < Tau - .005f)
                {
                    if (I == 1)
                    {
                        StrokeLine(Pos, Q);
                        Frieze(Pos, A, Side(A), Before, W.Length);
                    }
                    if (I == N)
                    {
                        StrokeLine(Pos, R);
                        Frieze(Pos, B, -Side(B), After, W.Length);
                    }
                }
                // Walk distance, not tessellation. A crest stays fixed while
                // quality changes and cannot bridge occluded sections.
                while (MarkAt <= Run * I / N && MarkAt + WingCm < Run)
                {
                    const float Rim = FMath::Min(Before, After);
                    if (Rim >= W.Length - 1 && Rim > TipCm + 5)
                    {
                        const float CenterAngle = Angle + MarkAt / W.Length;
                        const V Axis = TurnXY(CenterAngle);
                        const float Flank = WingCm / W.Length;
                        Chevron(Pos + TurnXY(CenterAngle - Flank) * (Rim - HeelCm),
                                Pos + Axis * (Rim - TipCm), Pos + TurnXY(CenterAngle + Flank) * (Rim - HeelCm));
                        if (Red && Ordinal % 3 == 1 && Rim > 76) Notch(Pos + Axis * (Rim - 47), Axis, 9.f);
                    }
                    MarkAt += PitchCm;
                    ++Ordinal;
                }
                Before = After; A = B;
            }
            if (W.Move == TEXT("column"))
            {
                // A metre of warning shadow precedes the dropped piece of porphyry.
                Sheet(Glass(0x240d24, .74f * P, .56f, Shadow), Pos, 115);
                Circle(Hot(Gold, 1.9f, Stroke), Pos, 80, 6);
                if (P > .68f) Column(Pos, 78, Sq((1 - P) / .32f) * 910, 1, W.By);
            }
            if (Red) Lamp(Pos + Up * 57, Danger, P * P * 1.7f * Flash, 221);
        }
    }

    void FShow::Border(const V& P, float Radius, float TimeLeft, Tint Colour, int32 Count)
    {
        Circle(Hot(Colour, .78f * TimeLeft, Stroke), P, Radius - 4, 15);
        Circle(Glass(Colour, .74f * TimeLeft, 1.16f), P, Radius, 2.4f);
        for (int32 J = 0; J < Count; ++J)
        {
            const V N = TurnXY(Tau * J / Count), U = Side(N);
            const V C = P + N * (Radius - 9);
            const float R = (J % 3 == 0 ? 9.f : 5.f);
            Patch(Hot(Colour, TimeLeft * 1.33f), C - U * R, C + N * R * .65, C + U * R, C - N * R * .65);
        }
    }
}
