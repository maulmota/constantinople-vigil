namespace VigilFX
{
    void FShow::Glasswork(const V& P, const V& X, const V& Y, float R, float Depth, float Age, float Fade, bool Dome)
    {
        if (Age <= 0 || R <= .1f || Depth <= .1f) return;
        // Tiles 61 to 63 contain the three courses of leaded enamel. The last
        // course has a fifth, neutral row for the hand ward. See Effects/atlas.py.
        constexpr int32 Enamel = 61;
        constexpr Tint Brass = 0xffb633;
        FBatch& GlassMesh = Packet.Batches[Veil];
        const FVector3f Axis(1, 0, 0), Normal(0, 0, 1);
        const auto Join = [&](uint32 A, uint32 B, uint32 C, uint32 D, bool Pointed)
        {
            const int32 Index = GlassMesh.Indices.AddUninitialized(Pointed ? 3 : 6);
            uint32* OutIndex = GlassMesh.Indices.GetData() + Index;
            OutIndex[0] = A; OutIndex[1] = B; OutIndex[2] = C;
            if (!Pointed) { OutIndex[3] = A; OutIndex[4] = C; OutIndex[5] = D; }
        };
        if (!Dome)
        {
            // A bowed eight-lobed rose. Keep the same perimeter tessellation
            // through all six ranks so the wider central panes meet the rim.
            constexpr int32 SegmentsAround = 32;
            constexpr Tint Ruby = 0xbe0935, Cobalt = 0x142cce, Jade = 0x00aa7e;
            constexpr Tint Amber = 0xffa30d, Azure = 0x126beb;
            const V Face = Unit(V::CrossProduct(X, Y));
            const float Build = Sat(Age / .12f);
            const auto Point = [&](int32 Slice, float Ratio)
            {
                const float A = Slice * Tau / SegmentsAround;
                const V Radial = X * Sin(A) + Y * Cos(A);
                return P + Radial * (R * Ratio * (1 + .071f * Cos(8 * A))) + Face * (Depth * (1 - Sq(Ratio)));
            };
            const bool Room = GlassMesh.Vertices.Num() + SegmentsAround * 6 * 4 <= GlassMesh.VertexLimit;
            for (int32 K = 0; K < SegmentsAround; ++K)
            {
                for (int32 J = 0; Room && J < 6; ++J)
                {
                    const int32 Span = J == 0 ? 4 : J < 3 ? 2 : 1;
                    const int32 Cell = K / Span;
                    const float Rise = Sat(Build * 4.f - J * .45f - .69f * Sq(Sin(Cell * 7.f)));
                    if (Rise <= 0) continue;
                    const Tint Dye = J == 0 ? Amber : J == 1 ? Ruby : J == 2 ? (Cell % 2 ? Jade : Amber) :
                                     J == 3 ? (Cell % 4 ? Cobalt : Jade) : J == 4 ? (Cell % 4 ? Azure : Ruby) :
                                     (Cell % 2 ? Amber : Cobalt);
                    const FBrush Ink = Glass(Dye, .60f * Rise, .87f + .23f * Sin(Cell * 31.f), Enamel + 2);
                    const float Lo = J / 6.f, Hi = (J + Rise) / 6.f;
                    const float U = (K % Span) / (Span * 3.f), U1 = U + 1.f / (Span * 3.f);
                    const uint32 I = GlassMesh.Vertices.Num();
                    Add(GlassMesh, Ink, Point(K, Hi), U, 1, 1, Axis, Normal);
                    Add(GlassMesh, Ink, Point(K + 1, Hi), U1, 1, 1, Axis, Normal);
                    Add(GlassMesh, Ink, Point(K + 1, Lo), U1, .8f, 1, Axis, Normal);
                    if (J) Add(GlassMesh, Ink, Point(K, Lo), U, .8f, 1, Axis, Normal);
                    Join(I, I + 1, I + 2, I + 3, J == 0);
                }
                for (float Rank : {.52f, 1.f})
                {
                    const float T = Rank * Build;
                    const float Inner = T * .968f;
                    Patch(Hot(Brass, 1.17f * Build, Foil), Point(K, Inner), Point(K+1, Inner),
                          Point(K+1, T), Point(K, T));
                }
            }
            Panel(Hot(Cobalt, .51f * Build, Halo), Ground(P), East * 104, South * 95);
            Lamp(P, Gem, 1.44f * Build, 170);
            return;
        }

        constexpr int32 Bays = 16, PerBay = 6, Columns = Bays * PerBay, Rows = 14;
        constexpr int32 MaxGlass = Bays * (PerBay + 1) * (Rows + 3);
        const float Fill = Sat(Age / .6f);
        const float StressLevel = Sat(1.f - Fade);
        const float Light = Sat(Depth / R * 2.5f);
        const V Base = P + Up * .5f;
        const V Eye = Flat(Camera - Base, 0);
        const float Outside = Ease(Sat((float(Eye.Size()) - R + 27.f) / 64.f));
        const V ToEye = Unit(Eye);
        // Look through the pane to each live fighter, including ordinary
        // enemies. Clip in height as well as azimuth so the arch above a
        // fighter and the wall behind that fighter retain their colour.
        struct FSight
        {
            V Aim;
            float Distance, Radius, Bottom, Top;
        };
        TArray<FSight, TInlineAllocator<24>> Sightlines;
        float Highest = 0;
        for (const FVigilBody& B : Frame.Bodies)
        {
            if (!B.Live()) continue;
            const V Ray = B.World() - Camera;
            const V FloorRay = Flat(Ray, 0);
            const float Distance = float(FloorRay.Size());
            const float Radius = B.Radius * 100 + 21;
            if (Distance < 1 || Distance + Radius < Eye.Size() - R) continue;
            const V Aim = FloorRay / Distance;
            if (FMath::Abs(Aim.X * Eye.Y - Aim.Y * Eye.X) > R + Radius + 58) continue;
            const float Bottom = float(Ray.Z) - 13;
            const float Top = float(Ray.Z) + B.Height * 100 + 29;
            Sightlines.Add(FSight{Aim, Distance, Radius, Bottom, Top});
            Highest = FMath::Max(Highest, Top);
        }
        const auto ClearGlass = [&](const V& At)
        {
            const V Ray = At - Camera;
            float Clear = 1.f;
            if (Ray.Z < Highest + 54)
            {
                for (const FSight& S : Sightlines)
                {
                    const float AlongRay = float(V::DotProduct(Ray, S.Aim));
                    if (AlongRay < 0 || AlongRay > S.Distance + S.Radius) continue;
                    const float U = FMath::Min(1.f, AlongRay / S.Distance);
                    const float Lateral = float(FMath::Abs(Ray.X * S.Aim.Y - Ray.Y * S.Aim.X));
                    const float Above = FMath::Max(S.Bottom * U - float(Ray.Z), float(Ray.Z) - S.Top * U);
                    const float Gap = FMath::Max(Above, Lateral - S.Radius * U);
                    Clear = FMath::Min(Clear, Ease(Sat((Gap - 6) / 45.f)));
                    if (Clear < .001f) break;
                }
            }
            if (Ray.Z < -1 && !Warnings.IsEmpty())
            {
                const double Distance = (Floor - Camera.Z) / Ray.Z;
                if (Distance >= 1 && Distance < 24)
                {
                    const V Contact = Camera + Ray * Distance;
                    if (WarningAt(Contact, 28)) Clear *= .14f;
                }
            }
            return (.075f + .925f * Clear) * Ease(Sat((float(Ray.Size()) - 46.f) / 168.f));
        };

        // Share the vertices of six adjacent panes. Duplicate only the two
        // horizontal UV seams. A full ward is 1,904 vertices, at all presets.
        const bool Room = GlassMesh.Vertices.Num() + MaxGlass <= GlassMesh.VertexLimit;
        const float Extent = FMath::Min(float(Rows), Fill * (Rows + 1.9f));
        const int32 Last = FMath::CeilToInt(Extent);
        FVector2f Meridian[Rows + 1][4];
        for (int32 J = 0; J <= Last; ++J)
        {
            const float T = FMath::Min(float(J), Extent) / Rows;
            for (int32 K = 0; K < 4; ++K)
            {
                const float Phi = UE_HALF_PI * T + .062f * Sin(K * UE_PI / PerBay) * Sin(UE_PI * T);
                Meridian[J][K] = FVector2f(T >= 1.f ? 0.f : R * Cos(Phi), Depth * Sin(Phi));
            }
        }
        V Directions[Columns + 1];
        for (int32 I = 0; I < Columns; ++I)
            Directions[I] = Rotate(X, Y, Tau * I / Columns);
        Directions[Columns] = Directions[0];

        // Far bays precede near bays for translucent blending. Thin the
        // foreground shell continuously as the camera crosses its wall.
        for (int32 Pass = 0; Pass < 2; ++Pass)
        for (int32 Bay = 0; Bay < Bays; ++Bay)
        {
            const int32 Start = Bay * PerBay;
            const double Facing = V::DotProduct(ToEye, Directions[Start + 3]);
            if ((Facing >= 0) != (Pass == 1)) continue;
            const V Across = Side(Directions[Start]);
            V Rib[Rows + 1] = {};
            float Strength[Rows + 1] = {};
            for (int32 Band = 0; Band < 3 && Band * 5 < Last; ++Band)
            {
                const int32 First = Band * 5;
                const int32 End = FMath::Min(First + 5, Last);
                FBrush Paint = Glass(0xffffff, 1, 1, Enamel + Band);
                for (int32 J = First; J <= End; ++J)
                {
                    const float Row = FMath::Min(float(J), Extent);
                    const float H = Row / Rows;
                    const float Rise = Sat(Row + 1 - Extent) * Sat((Rows - Extent) * 2);
                    const float VCoord = (Row - First) / 5.f;
                    const uint32 Strip = GlassMesh.Vertices.Num();
                    for (int32 K = 0; K <= PerBay; ++K)
                    {
                        const int32 Local = FMath::Min(K, PerBay - K);
                        const V D = Directions[Start + K];
                        const auto& Arc = Meridian[J][Local];
                        const V At = Base + D * Arc.X + Up * Arc.Y;
                        const float Front = Ease(Sat((float(V::DotProduct(ToEye, D)) - .30f) * 2.8f));
                        const float See = FMath::Lerp(.71f + .27f * H, 1 - Front * .91f * (1 - H * H), Outside);
                        const float Clear = ClearGlass(At) * Light * See;
                        if (K == 0) { Rib[J] = At; Strength[J] = Clear; }
                        if (!Room) continue;
                        const float Ripple = Sin((Start + K) * Tau * 7 / Columns + Time * .61f + Row * 1.51f);
                        const float Gain = .76f + .23f * Sq(Ripple) + .78f * StressLevel + .64f * Rise;
                        Paint.Param.Y = Sat((.53f + .43f * H + .08f * StressLevel) * Clear);
                        Add(GlassMesh, Paint, At, Local / 3.f, VCoord, Gain, Axis, Normal);
                    }
                    if (!Room || J == First) continue;
                    for (int32 K = 0; K < PerBay; ++K)
                    {
                        const uint32 A = Strip + K - (PerBay + 1);
                        Join(A, A+1, Strip+K+1, Strip+K, Row >= Rows);
                    }
                }
            }
            // Gold leaf follows a curved rib. Taper its final course into
            // the central boss to avoid a pile of bright overlapping ends.
            for (int32 J = 0; J < Last; ++J)
            {
                const V A = Rib[J], B = Rib[J + 1];
                const float H = J / float(Rows);
                const float See = .5f * (Strength[J] + Strength[J+1]);
                const V W = Across * (R * (.0096f + .002f * Cos(H * UE_PI)));
                const V End = J + 1 == Rows && Extent >= Rows ? V::ZeroVector : W;
                const float Power = (1.21f + .56f * StressLevel) * See;
                Patch(Hot(Brass, Power * .21f, Stroke), A - W * 1.72, B - End * 1.72, B + End * 1.72, A + W * 1.72);
                Patch(Hot(Brass, Power, Foil), A - W * .52, B - End * .52, B + End * .52, A + W * .52);
            }
            // Three fitted pools under each light. Keep the danger pattern
            // and the Empress's horizontal reflection legible on the floor.
            constexpr Tint Transmission[] = {0xff9e17, 0x293ce1, 0x09ad79};
            for (int32 I = 0; I < 3; ++I)
            {
                const int32 K = Start + I * 2;
                const V D = Directions[K], Lateral = Side(D);
                const V Center = Base + D * ((.8f + .034f * Cos(K * 61.f)) * R);
                float Visible = Light * Sat(Fill * 3);
                if (WarningAt(Center, R * .24f)) Visible *= .09f;
                Visible *= .2f + .8f * ClearView(Center, 35, true);
                Panel(Hot(Transmission[I], .43f * Visible, Halo), Center, Lateral * (.122f * R), D * (.336f * R));
                Panel(Hot(Transmission[I], .093f * Visible, Streak), Center, D * (.24f * R), Lateral * (.086f * R));
            }
        }
        const float Ring = Light * Sat(Fill * 4);
        Circle(Hot(Brass, 1.08f * Ring, Stroke), Base, R, 6.5f, 0, Tau, X, Y, 0, Columns);
        Circle(Hot(0xffa30d, .84f * Ring, Stroke), Base, R * .962f, 3.7f, 0, Tau, X, Y, 0, Columns);
        Lamp(Base + Up * (Depth * .45f), Gem, 1.91f * Light * Fill, R * .96f);
    }
}
