#include "VigilEffects.Snuffer.inl"

namespace VigilFX
{
    inline V LampSite(int32 Index)
    {
        const auto& Anchor = VigilKeeper::Lamps[FMath::Clamp(Index, 0, 11)];
        return Vigil::World(Anchor.X, Anchor.Z, Anchor.Y);
    }

    namespace LostNames
    {
        constexpr Tint Soot = 0x141523, Porcelain = 0xfff9ea, Ashen = 0xbcd5df;
        constexpr float Centre = 54.f, Peak = 88.f, Carried = .54f;
        inline bool LowLamp(int32 Index)
        {
            return Index >= 0 && Index < 12 && (VigilKeeper::LowLamps & (1 << Index)) != 0;
        }
        inline V Pendant(int32 Index) { return Flat(LampSite(Index), VigilKeeper::Pendant * 100); }
    }

    // Smoke rises from the return point. Keep the stem narrow and break
    // it into rolling eddies as it approaches the dark pendant. The pale
    // edge and its shaded underside both use soft, porous cloud masks.
    void FShow::LampSmoke(int32 Index, int32 Age)
    {
        using namespace LostNames;
        if (!LowLamp(Index) || Age < 0) return;
        const V Top = Pendant(Index), Base = Ground(Top, .34f);
        const V Eye = Unit(Flat(Camera - Base, 0), East), Span = Side(Eye);
        const float Clock = Frame.Tick * Vigil::Dt;
        const float Seed = Index * Turn;
        const float Distance = Sat(float(V::Dist2D(Camera, Base)) / 1950.f);
        const float Weight = .94f + .34f * Distance;
        const float Shock = Sq(1 - Sat(Age / 38.f));
        const bool Carrying = NameField && NameField->Kind == TEXT("carried_name");
        const V ToWick = NameField && Keeper ? NamePoint(*NameField, *Keeper) - Camera : V::ZeroVector;
        const float Range = float(ToWick.Size());
        const V Ray = Unit(ToWick, East);
        const auto Plume = [&](float U)
        {
            const float Taper = (1 + U) * Sin(UE_PI * U);
            const float X = 13 * Sin(10.8f * U - Clock * 1.56f + Seed) +
                            5 * Sin(24.7f * U - Clock * 3.75f);
            const float Y = 11 * Cos(8.1f * U - Clock * 1.25f + Seed) +
                            8 * Sin(18.1f * U - Clock * 2.84f);
            return Along(Base, Top, U) + V(X, Y, 0) * Taper;
        };
        const auto Puff = [&](Tint Colour, int32 Tile, const V& PuffPosition, float Wide,
                              float Tall, float Angle, float Opacity, float Gain)
        {
            // Preserve the black walking figure as it passes through its
            // parent plume. Fade only puffs on the camera side of the flame.
            const V Offset = PuffPosition - Camera;
            const float Depth = float(V::DotProduct(Offset, Ray));
            if (Range > 1 && Depth > 0 && Depth < Range + Tall)
            {
                const float Gap = float((Offset - Ray * Depth).Size()) - (Carrying ? 29.f : 55.f) * Depth / Range;
                Opacity *= .06f + .94f * Ease(Sat((Gap - .36f * Tall) / (.79f * Tall)));
            }
            const V A = Span * Cos(Angle) + Up * Sin(Angle);
            const V B = Up * Cos(Angle) - Span * Sin(Angle);
            Panel(Glass(Colour, Opacity, Gain, 32 + (Tile & 7)), PuffPosition, A * Wide, B * Tall);
        };

        // A little ground ash makes the place to stand visible even when
        // the lamp is out of frame. Nothing is projected onto the carrier.
        Sheet(Glass(Soot, .71f, .54f, Halo), Base, 82);
        if (Carrying)
        {
            // A quiet inlaid thread at the true return radius. Omit the
            // portion under any live threat, including its warning border.
            constexpr float Radius = 100 * VigilKeeper::Home;
            constexpr int32 Segments = 72;
            const auto Ink = Glass(0x202636, .56f, .60f);
            const auto Foil = Glass(0xc9d7d6, .67f, .86f);
            V A = TurnXY(0);
            for (int32 I = 1; I <= Segments; ++I)
            {
                const V B = TurnXY(Tau * I / Segments);
                const V Mid = Base + (A + B) * (Radius * .5f);
                bool Hazard = WarningAt(Mid, 17);
                for (const auto& Zone : Frame.Fields)
                    if (Zone.Kind == TEXT("fire") && Zone.Start <= Frame.Tick && Frame.Tick < Zone.Until &&
                        V::DistSquared2D(Mid, Vigil::World(Zone.X, Zone.Z, 0)) <= Sq(Zone.R * 100 + 17))
                        { Hazard = true; break; }
                if (!Hazard)
                {
                    Patch(Ink, Base + A * (Radius - 2.4), Base + B * (Radius - 2.4),
                               Base + B * (Radius + 2.4), Base + A * (Radius + 2.4));
                    Patch(Foil, Base + A * (Radius - .92), Base + B * (Radius - .92),
                                Base + B * (Radius + .92), Base + A * (Radius + .92));
                }
                A = B;
            }
        }
        for (int32 I = 0; I < 13; ++I)
        {
            const float U = Frac(Clock * .36f + I * Turn);
            const V D = TurnXY(Seed + I * Turn);
            const V Foot = Base + D * (43 - 35 * U) + Up * (3 + U * U * 38);
            Puff(Ashen, I, Foot, 23 + 11 * U, 11 + 16 * U, Sin(Seed + I + Clock) * .4f,
                 .43f * Sin(U * UE_PI), .96f);
        }

        // The clumps rise about a metre per second. Three courses of
        // different density give a moving light edge, a shadow against
        // sunlit stone and wisps escaping from both. No additive light.
        constexpr int32 N = 44;
        for (int32 Layer = 0; Layer < 3; ++Layer)
            for (int32 I = 0; I < N; ++I)
            {
                const float U = Frac(Clock * .154f + (I + .5f) / N);
                const float Phi = Seed + I * Turn;
                const float Twist = 14.3f * U + Phi + Clock * .82f;
                const float Rise = Ease(Sat(1.21f * U));
                const float Width = Weight * (13 + 23 * Rise + 21 * U * U) *
                                    (.88f + .24f * Sq(Sin(Twist)) + .14f * Sin(Phi));
                const float Tall = 31 + 24 * U + 17 * Sq(Sin(Phi + U * 7));
                const float Fade = Sat(18 * U) * Sat((1 - U) * 13);
                const float Curl = Sin(Phi + Clock * 1.04f);
                const float Lilt = .22f * Sin(Twist + .85f) + .37f * Curl;
                const float Breathe = Fade * (.7f + .30f * Sq(Cos(Twist + .2f)));
                const float Shade = Ease(Sat((U - .48f) * 3.8f)) * (Frame.State == TEXT("drowned") ? .2f : 1.f);
                const V Drift = Span * (Width * (.16f + .34f * Rise));
                const V Q = Plume(U) + Drift * Curl + Eye * (Cos(Twist) * 7);
                if (Layer == 0)
                    Puff(Soot, I, Q - Drift * .61 - Up * 5, (1.39f + .19f * Shade) * Width, 1.24f * Tall, Lilt,
                         (.75f + .14f * Shade) * Breathe, .67f);
                else if (Layer == 1)
                    Puff(Porcelain, I + 3, Q + Drift * .43, Width, Tall, Lilt + .13f,
                         (.65f + .09f * Distance - .044f * Shade) * Breathe, .66f);
                else
                    Puff(I % 3 ? Ashen : Soot, I + 5, Q + Drift * (1.87 * Sin(Twist)) + Up * 6,
                         Width * .83f, Tall * .88f, -Lilt, .42f * Fade, .99f);
            }

        // The smoke gathers under the rim, spreads sideways and dissipates.
        // A fresh snuff adds a brief gust local to the actual lamp.
        for (int32 I = 0; I < 17; ++I)
        {
            const float U = Frac(.39f * Clock + I * Turn);
            const float Width = 19 + 37 * U + 15 * Shock;
            const V Dir = TurnXY(I * Turn + Seed + U * 1.84f);
            const V Q = Top + Dir * (11 + U * U * (62 + Shock * 24)) - Up * (72 * Sq(1 - U) + 7);
            Puff(I % 3 ? Ashen : Soot, I, Q, Width, .82f * Width,
                 .61f * Sin(Seed + I + U * 2), (.48f + .27f * Shock) * Sin(U * UE_PI), .87f);
        }
    }

    // A small hooded pilgrim walks inside the flame. Each foot is planted
    // for 0.42 s, then thrown forward on a bent knee while its opposite
    // hand comes back. The ankle traverses 48.3 cm at the host's 1.15 m/s.
    void FShow::Walker(const V& P, const V& F, float Step, float Travel, float Scale)
    {
        using namespace LostNames;
        const V X = Side(F);
        const auto Body = Lit(0x110f19, .04f, .12f, Linen);
        const auto Seam = Lit(0x42343c, .23f, .27f, Linen);
        const auto Boot = Lit(0x221820, .087f, .16f, Linen);
        const float Sway = Travel * Sin(Step * Tau);
        const float Bob = Travel * (1.94f - 3.88f * Sq(Cos(Step * Tau)));
        const V Hip = P + (Up * (29.12f + Bob) + X * (2.2f * Sway)) * Scale;
        const V Chest = Hip + (Up * 13 + F * 2 + X * (.94f * Sway)) * Scale;
        const V Neck = Chest + (Up * 7 + F * .63) * Scale;
        const V Hood = Neck + (Up * 6 + F * 1.4) * Scale;
        // Weld each strip around a ring of cloth; the shared normals keep
        // the silhouette legible in the close view. Closed ends overlap at
        // the joints, so bent wrists and knees cannot reveal the white flame.
        const bool Close = V::DistSquared(Camera, P) < Sq(610);
        const int32 Count = Close ? 26 : 16;
        FBatch& Mesh = Packet.Batches[Solid];
        const auto Sew = [&](const FBrush& Cloth, int32 Sides, int32 Rows, const V& Foot, const V& Crown, const auto& Shape)
        {
            const int32 Start = Mesh.Vertices.Num();
            const int32 Cap = Start + (Sides + 1) * Rows;
            if (Cap + 2 > Mesh.VertexLimit) { ++Mesh.Dropped; return; }
            const V Axis = Unit(Crown - Foot, Up);
            const V Cross = Unit(V::CrossProduct(Axis, FMath::Abs(Axis.Z) > .85 ? South : Up));
            const auto Face = [&](int32 A, int32 B, int32 C)
            {
                Mesh.Indices.Add(A); Mesh.Indices.Add(B); Mesh.Indices.Add(C);
            };
            for (int32 J = 0; J < Rows; ++J)
                for (int32 I = 0; I <= Sides; ++I)
                {
                    const float U = I / float(Sides);
                    const float T = U * Tau;
                    const V L = J == 0 ? Foot : Shape(J - 1, T);
                    const V H = J + 1 == Rows ? Crown : Shape(J + 1, T);
                    const V Tgt = Unit(Shape(J, T + .05f) - Shape(J, T - .05f), Cross);
                    const V Out = Unit(V::CrossProduct(Tgt, H - L), Axis);
                    Add(Mesh, Cloth, Shape(J, T), U, (J + 1) / float(Rows + 1), 1, FVector3f(Tgt), FVector3f(Out));
                    if (I == Sides) continue;
                    const int32 A = Start + J * (Sides + 1) + I;
                    const int32 B = A + Sides + 1;
                    if (J == 0) Face(Cap, A, A + 1);
                    if (J + 1 == Rows) Face(A, Cap + 1, A + 1);
                    else { Face(A, B, B + 1); Face(A, B + 1, A + 1); }
                }
            Add(Mesh, Cloth, Foot, .5f, 0, 1, FVector3f(Cross), FVector3f(-Axis));
            Add(Mesh, Cloth, Crown, .5f, 1, 1, FVector3f(Cross), FVector3f(Axis));
        };
        // Rounded sleeve ends, leather soles and mitten tips all overlap
        // their neighbours. The original joint centres drive the stroke.
        const auto Limb = [&](const FBrush& Cloth, const V& A, const V& B, float Low, float High)
        {
            const V Axis = Unit(B - A);
            const V D = Unit(V::CrossProduct(Axis, FMath::Abs(Axis.Z) > .85 ? South : Up));
            const V E = V::CrossProduct(Axis, D);
            Sew(Cloth, Close ? 10 : 6, 4, A - Axis * (Low * .83), B + Axis * (High * .83),
                [&](int32 Row, float T)
            {
                const bool End = Row > 1;
                const bool Cap = Row == 0 || Row == 3;
                const float R = End ? High : Low;
                return (End ? B : A) + (Rotate(D, E, T) * (Cap ? .71 : 1.) +
                       Axis * (Cap ? (End ? .59 : -.59) : 0.)) * R;
            });
        };
        Rod(Body, Hip, Chest, 8.7f * Scale, 9.21f * Scale, 9);
        Rod(Body, Chest, Neck, 9.2f * Scale, 4.9f * Scale, 9);
        // A tucked hood seam runs from the nape to a small point drawn
        // behind the head. Keep the front generous and the back folded.
        constexpr float Height[] = {-7.5f, -4.8f, -1.6f, 1.65f, 4.35f, 6.57f, 8.09f, 9.56f};
        constexpr float Radius[] = {7.23f, 8.41f, 8.89f, 8.54f, 7.35f, 5.45f, 3.16f, 1.58f};
        Sew(Body, Count, 8, Neck - Up * (1.9 * Scale), Hood + (Up * 11.74 - F * 8.4) * Scale,
            [&](int32 J, float T)
        {
            const float Gather = Sq(Sat((Height[J] - 1) / 10.f));
            const float Fold = 1 + .083f * Sq(Cos(T * 2)) * (1 - Cos(T));
            return Hood + (Up * Height[J] - F * (8.36 * Gather) + Rotate(F, X, T) * (Radius[J] * Fold)) * Scale;
        });
        Rod(Seam, Neck - Up * (2.7 * Scale), Neck - Up * Scale, 7.4f * Scale, 7.7f * Scale, 14);
        for (int32 I : {-1, 1})
        {
            const float Cycle = Frac(Step + (I > 0 ? .5f : 0));
            const float Lift = Sat((Cycle - .5f) * 2);
            const float ForwardCm = (Cycle < .5f ? 1 - 4 * Cycle : Ease(Lift) * 2 - 1) * 24.15f * Travel;
            const float Raise = Sin(Lift * UE_PI) * 8.9f * Travel;
            const V Thigh = Hip + X * (I * Scale * 3.71);
            const V Heel = P + F * (ForwardCm * FMath::Min(1.f, Scale)) +
                               (X * (I * 4.9) + Up * (3 + Raise)) * Scale;
            const V Leg = Unit(Heel - Thigh, -Up);
            const V Curve = Unit(F - Leg * V::DotProduct(Leg, F), F);
            const float Half = float(V::Dist(Heel, Thigh)) * .5f;
            const float Fold = FMath::Sqrt(FMath::Max(0.f, Sq(18.2f * Scale) - Sq(Half)));
            const V Knee = Along(Heel, Thigh, .5f) + Curve * (Fold * (.69f + .31f * Travel));
            Limb(Body, Thigh, Knee, 4.29f * Scale, 2.96f * Scale);
            Limb(Boot, Knee, Heel, 3.17f * Scale, 2.43f * Scale);
            Limb(Boot, Heel - F * (2 * Scale), Heel + F * (8 * Scale), 2.87f * Scale, 1.83f * Scale);
            const V Shoulder = Chest + X * (I * 7.4f * Scale);
            const V Elbow = Shoulder + (X * (I * 3.81f) - Up * 9.1 - F * (ForwardCm * .28f)) * Scale;
            const V Palm = Elbow + (F * (4.65f - ForwardCm * .22f) - Up * 6) * Scale;
            Limb(Body, Shoulder, Elbow, 3.51f * Scale, 3.05f * Scale);
            Limb(Body, Elbow, Palm, 3.19f * Scale, 2.24f * Scale);
            Limb(Boot, Palm, Palm + (F * 2.12 - Up * 2.12) * Scale, 2.31f * Scale, 1.07f * Scale);
        }
        // The wool mantle opens behind the hips. A folded hem turns
        // under itself and rises over the advancing knee.
        Sew(Body, Count, 5, Hip - Up * (5 * Scale), Neck - Up * Scale,
            [&](int32 J, float T)
        {
            const V D = Rotate(F, X, T);
            const float Drag = Sq(.5f - .5f * Cos(T));
            const float Flutter = Cos(5 * T + .22f * Sway) * (.3f + .81f * Drag);
            const V At = Hip + (D * (11 + Flutter) - F * (5 + 7 * Drag * Travel)
                       + Up * (-5 - Drag * 4 + Sway * Sin(T) * 2 + .46f * Flutter)) * Scale;
            const V Top = Neck + (D * 6.45 - Up * 2) * Scale;
            if (J == 0) return At + (Up * .72 - D * 1.2) * Scale;
            if (J == 1) return At;
            if (J == 2) return Along(At, Top, .36f) + D * (1.6 * Scale);
            if (J == 3) return Along(At, Top, .78f) + D * (2.7 * Scale);
            return Top;
        });
    }

    void FShow::LivingWick(const V& Base, const V& F, float Step, float Travel, float Scale)
    {
        using namespace LostNames;
        const V Eye = Unit(Flat(Camera - Base, 0), F), Span = Side(Eye);
        const V Heart = Base + Up * (Centre * Scale);
        const float Clock = Frame.Tick * Vigil::Dt;
        const float Distant = Ease(Sat((float(V::Dist(Camera, Heart)) - 380) / 520));
        Walker(Base, F, Step, Travel, Scale * (1 + .115f * Distant));
        // Warm white light on the rear of a moving, asymmetric flame.
        // Leave the front clear except for its edges, to hold a readable
        // full-body silhouette inside the wick from any spectator angle.
        constexpr float Z[] = {0, 8, 22, 39, 54, 67, 77, 84, Peak};
        constexpr float Waist[] = {5, 17, 23, 26, 23, 17.7f, 10.8f, 4, .35f};
        // Shape-preserving Hermite tangents round the outline without
        // overshooting either the waist or the height of the pointed tip.
        float Slope[9];
        for (int32 I = 0; I < 9; ++I)
        {
            const float L = I ? (Waist[I] - Waist[I - 1]) / (Z[I] - Z[I - 1]) : 1.8f;
            const float H = I < 8 ? (Waist[I + 1] - Waist[I]) / (Z[I + 1] - Z[I]) : -1.f;
            Slope[I] = L * H > 0 ? 2 * L * H / (L + H) : 0;
        }
        const int32 Samples = V::DistSquared(Camera, Heart) < Sq(610) ? 4 : 2;
        const int32 Rows = Samples * 8;
        V Center[33];
        float R[33], EdgeScale[33];
        for (int32 I = 0; I <= Rows; ++I)
        {
            const int32 J = FMath::Min(7, I / Samples);
            const float S = I / float(Samples) - J;
            const float H = Z[J + 1] - Z[J];
            const float Level = Z[J] + H * S;
            const float Width = FMath::Lerp(Waist[J], Waist[J + 1], Ease(S))
                + H * S * (1 - S) * ((1 - S) * Slope[J] - S * Slope[J + 1]);
            const float U = Level / Peak;
            const float Pulse = Sin(5.6f * Clock - U * 7.72f) + .53f * Sin(U * 12.1f - 9.f * Clock);
            const V Bend = (East * (6.45f * Pulse) + South * (4.9f * Sin(Pulse + Clock * 3.7f))) * Sq(U);
            Center[I] = Base + (Up * Level + Bend - F * (U * U * 5 * Travel)) * Scale;
            R[I] = Width * (1 + .036f * Pulse) * Scale;
            EdgeScale[I] = Scale * (.065f + .935f * Sat((Peak - Level) * .21f));
        }
        const int32 Steps = Density < .7f ? 12 : 18;
        for (int32 Half : {-1, 1})
        {
            for (int32 J = 0; J < Steps; ++J)
            {
                const float Angle = Tau * (J + .5f) / Steps;
                const V Mid = TurnXY(Angle);
                const float Facing = float(V::DotProduct(Eye, Mid));
                if ((Facing > 0) != (Half > 0)) continue;
                const V A = TurnXY(Tau * J / Steps), B = TurnXY(Tau * (J + 1) / Steps);
                const float Rim = Sq(Sat(1 - FMath::Abs(Facing) * 1.37f));
                for (int32 I = 0; I < Rows; ++I)
                {
                    const float Force = .93f + .07f * Cos(2.1f * Angle + I * .54f / Samples - Clock * 4.15f);
                    const float Alpha = (Half < 0 ? .97f : (.013f + .40f * Rim)) * Force;
                    const auto Wick = Glass(I < 2 * Samples ? Ashen : Porcelain, Alpha, Half < 0 ? 2.04f : 1.2f);
                    Patch(Wick, Center[I] + A * R[I], Center[I] + B * R[I],
                          Center[I + 1] + B * R[I + 1], Center[I + 1] + A * R[I + 1]);
                }
            }
        }
        // Small tongues lift away from the sides. The near-black outside
        // stroke separates the capsule from white stone and from the apse.
        for (int32 SideOfFlame : {-1, 1})
        {
            const V Outward = Span * SideOfFlame;
            for (int32 I = 0; I < Rows; ++I)
            {
                const V A = Center[I] + Outward * R[I];
                const V B = Center[I + 1] + Outward * (I + 1 == Rows ? 0.f : R[I + 1]);
                // Successive strokes share both corners, including at bends.
                const V Low = Outward * EdgeScale[I], High = Outward * EdgeScale[I + 1];
                Patch(Glass(Soot, .84f, .81f), A - Low * .37, B - High * .37, B + High * 4.12, A + Low * 4.12);
                Patch(Hot(Porcelain, 1.52f, Stroke), A + Low * 2.86, B + High * 2.86, B - High * 2.86, A - Low * 2.86);
            }
            for (int32 J = 0; J < 3; ++J)
            {
                const float Age = Frac(Clock * 1.61f + J * .334f + SideOfFlame * .27f);
                const V Root = Base + (Outward * (18 + J * 2.6f) + Up * (14 + 39 * Age)) * Scale;
                const V High = Root + (Up * (24 * (1 - Age)) - Outward * (Age * 7)) * Scale;
                const V Mid = Along(Root, High, .45f) + Outward * ((5.51f - 4.26f * Age) * Scale);
                const float Energy = Sin(UE_PI * Age);
                Beam(Glass(Porcelain, .73f * Energy, 1.82f, Stroke), Root, Mid, 6 * Scale, 4 * Scale);
                Beam(Hot(Ashen, .97f * Energy, Stroke), Mid, High, 4 * Scale, .1f);
            }
        }
        Shine(Heart - Eye * 21, 73 * Scale, Porcelain, .19f);
        Lamp(Heart + Eye * 8, Porcelain, 4.1f + Scale * 1.9f, 246);
        // The carrier's flame has priority over nearby incidental flashes.
        // Position and reflected intensity stay physical on all qualities.
        if (!Candidates.IsEmpty()) Candidates.Last().Score += 20.f;
        if (Base.Z > Floor + 9 || Scale < .69f) return;
        Sheet(Glass(0x1b2440, .72f, .39f, Shadow), Ground(Base, .23f), 52);
        Sheet(Hot(0xccf2ff, .69f, Halo), Ground(Base, .48f), 82);
        for (int32 I : {-1, 1})
        {
            const float Phase = Frac(Step + (I > 0 ? .5f : 0));
            const float Fade = Travel * (1 - Phase) * Sat(Phase * 24);
            if (Fade <= .02f) continue;
            const V At = Ground(Base, .57f) + Side(F) * (I * 5) + F * (24.15f - Phase * 96.6f);
            Panel(Hot(Porcelain, 1.35f * Fade, Bead), At, Side(F) * 5.4, F * 11);
        }
    }

    V FShow::NamePoint(const FVigilField& Field, const FVigilBody& B) const
    {
        using namespace LostNames;
        float X = Field.X, Z = Field.Z, Y = VigilKeeper::Surface(Frame) + .54f;
        VigilKeeper::GazePoint(Frame, B, X, Z, Y);
        if (Field.Kind == TEXT("carried_name"))
        {
            if (const FVigilBody* Hero = Frame.Find(Field.By))
            {
                const V F = Direction(Hero->Yaw);
                // First frame after a kit stream or a delayed remote spawn
                // can precede its visible joints. Keep a missing marker on
                // the same shoulder as the fitted one until the rig arrives.
                const bool FreeRight = (Hero->Kind == TEXT("toxotes") && Hero->Build.WeaponSet != TEXT("crossbow"))
                    || Hero->Build.WeaponSet == TEXT("codex");
                const V Out = Side(F) * (FreeRight ? 1 : -1);
                V Anchor = Socket(Hero->Id, TEXT("nameFlame"), Hero->World(1.25f) + Out * 55 - F * 30);
                Anchor.Z = FMath::Max(Anchor.Z, Floor + 41.);
                return Anchor;
            }
            return Ground(Vigil::World(Field.X, Field.Z), 125);
        }
        // The rendered water eases out after a change in flood level. Use
        // the host's exact arc, correcting only its interpolated floor term.
        const float Delta = Floor - 1.6f - 100 * VigilKeeper::Surface(Frame);
        const float T = Field.Start > Field.Warn ?
            Sat(float(Frame.Tick - Field.Warn) / (Field.Start - Field.Warn)) : 1.f;
        return Vigil::World(X, Z, Y) + Up * (Sq(T) * Delta);
    }

    void FShow::KeeperLights()
    {
        using namespace LostNames;
        if (!Keeper || !Keeper->Live()) return;
        const auto& B = *Keeper;
        const uint16 Mask = VigilKeeper::LockedLamps(Frame);
        const bool Snuff = B.Action == TEXT("keeper_snuff");
        const int32 Age = Frame.Tick - B.ActionTick;
        for (int32 Slot = 0; Slot < 2; ++Slot)
        {
            const int32 Index = VigilKeeper::LampIndex(B, Slot);
            if (!LowLamp(Index)) continue;
            if (Mask & (1 << Index))
                LampSmoke(Index, Snuff ? Age - (Slot ? VigilKeeper::Reflection : VigilKeeper::Snuff) : 60);
            if (Slot && Snuff && Age >= VigilKeeper::Snuff && Age < VigilKeeper::Reflection + 29)
                MirrorHook(Pendant(Index), Age - VigilKeeper::Snuff);
        }
        if (!NameField) return;
        const auto& Field = *NameField;
        const V Point = NamePoint(Field, B);
        const bool Held = Field.Kind == TEXT("carried_name");
        const float Scale = Held ? Carried : 1.f;
        const bool Moving = !Held && Field.End > Field.Start && Frame.Tick >= Field.End;
        const float WalkAge = Moving ? (Frame.Tick - Field.End) * Vigil::Dt : 0.f;
        const V Aim = Unit(Flat(B.World() - Point, 0), East);
        LivingWick(Point - Up * (Centre * Scale), Aim, WalkAge / .84f, Moving ? 1.f : 0.f, Scale);
    }

    void FShow::MirrorHook(const V& Pendant, int32 Age)
    {
        using namespace ReflectedIron;
        constexpr int32 Contact = VigilKeeper::Reflection - VigilKeeper::Snuff;
        if (Age < 0 || Age >= Contact + 29) return;
        const float Raise = Ease(Sat(Age / float(Contact)));
        const float Retreat = Ease(Sat((Age - Contact - 4) / 25.f));
        const float Fade = 1 - Retreat;
        const V Surface = Ground(Pendant, .42f);
        const V Tip = Along(Surface + Up * 104, Pendant, Raise * Fade);
        const V In = Keeper ? Unit(Flat(Pendant - Keeper->World(), 0)) : East;
        // The same rigid hood and shaft reflected up from below the floor.
        // Face it into the pendant with the artist's real grip-to-tip axis.
        const V N = Unit(In * .84906949 - Side(In) * .525 + Up * 2.616);
        const V X = Unit(V::CrossProduct(In, N), Side(In));
        const V F = Unit(V::CrossProduct(N, X), In);
        const V Grip = Tip - N * 280;
        const V Lip = Grip + N * 242;
        FBatch& Mesh = Packet.Batches[Veil];
        const uint32 First = Mesh.Vertices.Num();
        constexpr int32 Points = sizeof(Vertices) / sizeof(Vertices[0]);
        constexpr int32 IndexCount = sizeof(Indices) / sizeof(Indices[0]);
        if (First + uint32(Points) <= uint32(Mesh.VertexLimit))
        {
            constexpr Tint MetalColour[] = {0x5e7386, 0xa3d3ed, 0x657686, 0x292534,
                                             0x78a5b4, 0xf0fcfd, 0x263a4e, 0x12111e};
            FBrush Tints[8] = {
                Glass(MetalColour[0], .72f * Fade, .95f), Glass(MetalColour[1], .84f * Fade, 1.32f),
                Glass(MetalColour[2], .82f * Fade, .95f), Glass(MetalColour[3], .78f * Fade, .71f),
                Glass(MetalColour[4], .84f * Fade, 1.12f), Glass(MetalColour[5], .94f * Fade, 1.57f),
                Glass(MetalColour[6], .91f * Fade, .89f), Glass(MetalColour[7], .96f * Fade, .78f)
            };
            for (const auto& Pin : Vertices)
            {
                V Q = Grip + (X * Pin.X + N * Pin.Y + F * Pin.Z) * .01;
                Q.Z = FMath::Max(Surface.Z, Q.Z);
                Add(Mesh, Tints[Pin.Metal], Q, .5f, .5f, 1, FVector3f(X), FVector3f(N));
            }
            for (int32 I = 0; I < IndexCount; I += 3)
            {
                const uint32 A = First + Indices[I], B = First + Indices[I + 1], C = First + Indices[I + 2];
                if (Mesh.Vertices[A].Position.Z <= Surface.Z + .01 && Mesh.Vertices[B].Position.Z <= Surface.Z + .01 &&
                    Mesh.Vertices[C].Position.Z <= Surface.Z + .01) continue;
                Mesh.Indices.Add(A); Mesh.Indices.Add(B); Mesh.Indices.Add(C);
            }
        }
        const V Mirror = Flat(Grip - N * 76, float(Surface.Z));
        const V End = Grip - N * 64;
        if (End.Z > Mirror.Z)
        {
            Beam(Glass(0x142337, .79f * Fade, .74f), Mirror, End, 21, 8);
            Beam(Hot(Moon, .68f * Fade, Ripple), Mirror, End, 43, 13);
        }
        Circle(Hot(Moon, .94f * Fade, Stroke), Surface, 32 + Raise * 73, 4.8f);
        Circle(Hot(Moon, .84f * Fade, Foil), Lip, 24.1f, 3.6f, 0, Tau, X, F);
    }

    void FShow::KeeperBody(const FVigilBody& B, int32 Age)
    {
        using namespace LostNames;
        const V F = Direction(B.Yaw);
        const FName Act = B.Action;
        const bool Sweep = Act == TEXT("keeper_sweep"), Press = Act == TEXT("keeper_tamp");
        const float Open = VigilKeeper::Slit(B, Frame.Tick);
        if (Act == TEXT("keeper_loss") || Act == TEXT("keeper_open"))
        {
            const bool Burn = Act == TEXT("keeper_loss");
            const float Rise = Ease(Sat(Age / (Burn ? 75.f : 60.f))) * Sat(((Burn ? 111 : 84) - Age) / 25.f);
            const Tint Colour = Burn ? 0xffad42 : Porcelain;
            const V Gap = Socket(B.Id, TEXT("slit"), B.World(2.18f) + F * 55);
            Shine(Gap + F * 3, 49 + 37 * Open, Colour, Rise * .41f);
            Lamp(Gap + F * 26, Colour, Rise * 3.1f, 203);
        }
        if (Act == TEXT("keeper_oil"))
        {
            for (int32 Cast : {84, 96, 108})
            {
                const int32 Left = Cast - Age;
                if (Left <= 0 || Left > 12) continue;
                const V Lip = Socket(B.Id, TEXT("snuffRim"), B.World(3.498724f) + F * 99.4 + Side(F) * 116.2);
                const float Size = 1 - Left / 12.f;
                const V Tip = Lip - Up * (13 * Size);
                Rod(Glass(0x210f31, .98f, 1.15f), Lip, Tip, 4 + Size * 5, Size * 10);
                Shine(Tip, 19, Honey, .39f * Size);
            }
        }
        if (!Sweep && !Press) return;
        const int32 T = Age - (Press ? 78 : 72);
        if (T < 0 || T >= (Press ? 8 : VigilKeeper::SweepTicks)) return;
        const auto Point = [&](float Tick, float Length)
        {
            const auto P = VigilKeeper::Tool(Press, Tick, Length);
            return B.World() + (F * P.Z - Side(F) * P.X + Up * P.Y) * 100;
        };
        V Tip = Socket(B.Id, TEXT("snuffTip"), Point(float(T), 2.8f));
        V Rim = Socket(B.Id, TEXT("snuffRim"), Point(float(T), 2.42f));
        if (Press)
        {
            // At impact the hood touches the submerged marble. Wet ash
            // forms just a collar. The true damage radius gets one pulse.
            const V Surf = Ground(Tip, .57f);
            Circle(Glass(Soot, .73f, 1, Ripple), Surf, 23 + T, 15);
            return;
        }
        for (int32 I = 1; I <= FMath::Min(T, 5); ++I)
        {
            const V OldTip = Point(float(T - I), 2.8f), OldRim = Point(float(T - I), 2.42f);
            const float L = 1 - (I - 1) * .2f, R = 1 - I * .2f;
            Patch(Glass(Ashen, .44f, 1.39f, Ribbon), Rim, OldRim, OldTip, Tip, L * L, R * R);
            Beam(Hot(Porcelain, 1.08f, Stroke), Rim, OldRim, 7 * L, 7 * R, L, R);
            Rim = OldRim; Tip = OldTip;
        }
    }

    void FShow::KeeperOil(const FVigilField& Field)
    {
        if (Frame.Tick < Field.Start || Frame.Tick >= Field.End) return;
        const V Start = Vigil::World(Field.X, Field.Z, 3.498724f);
        const V End = Ground(Vigil::World(Field.Tx, Field.Tz));
        const auto ArcPoint = [&](float T)
        {
            return Along(Start, End, T) + Up * (T * (1 - T) * 447);
        };
        const float T = float(Frame.Tick - Field.Start) / (Field.End - Field.Start);
        const V P = ArcPoint(T), Axis = Unit(ArcPoint(T + .01f) - P, -Up);
        const V X = Unit(V::CrossProduct(Axis, Camera - P), Right);
        const V N = Unit(V::CrossProduct(Axis, X), Up);
        constexpr Tint Pitch = 0x260f33, Plum = 0x683768, Brass = 0xffb551;
        // A hanging drop pinches at the tail, with a fine amber reflection
        // turning over its surface. The launcher remains visible through it.
        const float Size = .76f + .24f * Sat(8 * T);
        const V Crown = P + Axis * (12 * Size), Neck = P - Axis * (13 * Size);
        Rod(Lit(Pitch, .28f, .25f), Crown, P, 2, 13 * Size, 13);
        Rod(Lit(Plum, .3f, .21f), P, Neck, 13 * Size, 7 * Size, 13);
        Rod(Lit(Pitch, .19f, .29f), Neck, P - Axis * (27 * Size), 7 * Size, .26f, 13);
        Circle(Hot(Brass, 1.14f, Stroke), P, 13.6f * Size, 4, Time * 5, 3.4f, X, N);
        Shine(P, 39, Honey, .18f);
        V Last = P;
        for (int32 I = 1; I <= 6 && T * 48 >= I; ++I)
        {
            const V Prev = ArcPoint(T - I / 48.f);
            Beam(Glass(Plum, .71f, 1.2f, Ribbon), Last, Prev, 21 - I * 3, 19 - I * 3);
            const V Bank = X * (6 + Sin(I * 1.8f + Time * 4) * 3);
            Beam(Hot(Honey, .82f, Stroke), Last + Bank, Prev + Bank, 3, 1, 1 - I / 7.f, 1 - (I + 1) / 7.f);
            Last = Prev;
        }
    }

    bool FShow::KeeperEvent(const FVigilEvent& E)
    {
        using namespace LostNames;
        const FName Move = E.Move;
        const V P = Vigil::World(E.X, E.Z, E.Y);
        if (Move == TEXT("keeper_oil") || Move == TEXT("keeper_tamp") || Move == TEXT("keeper_loss"))
        {
            const bool OilDrop = Move == TEXT("keeper_oil"), Burn = Move == TEXT("keeper_loss");
            const float Radius = E.Radius > 0 ? E.Radius * 100 : (OilDrop ? 135.f : Burn ? 320.f : 140.f);
            const V At = Ground(P, .55f);
            Cue(OilDrop ? ESign::Spill : ESign::Tamped, At, Up, Burn ? Fire : Honey, Radius, Burn ? .51f : .38f, E.By);
            if (!OilDrop)
            {
                Sparks(At + Up * 9, Up, Burn ? 26 : 17, Burn ? .94f : .67f);
                if (Burn && Keeper) Flare(Socket(E.By, TEXT("slit"), Keeper->World(2.2f)), Honey, 5.6f, .26f, 274);
            }
            return true;
        }
        if (Move == TEXT("name_snuff"))
        {
            if (LowLamp(E.Id - 1)) Cue(ESign::Snuff, Pendant(E.Id - 1), Up, Ashen, 44, .48f, E.By);
            return true;
        }
        if (Move == TEXT("name_fall")) return true;  // The moving field owns the entire arc.
        if (Move == TEXT("name_home") || Move == TEXT("name_lost"))
        {
            if (!Keeper) return true;
            const bool Home = Move == TEXT("name_home");
            const V End = Home ? Vigil::World(E.Tx, E.Tz, VigilKeeper::Wick)
                : Socket(E.By, TEXT("slit"), Keeper->World(2.1f) + Direction(Keeper->Yaw) * 45);
            Cue(Home ? ESign::Restore : ESign::Lost, P, End, Home ? Porcelain : Ashen, 33, .63f, E.By);
            return true;
        }
        if (Move == TEXT("name_catch") || Move == TEXT("name_drop"))
        {
            const V Core = Keeper && NameField ? NamePoint(*NameField, *Keeper) : P;
            Flare(Core, Porcelain, 1.16f, .16f, 118);
            // Retain the visible hand-off on a replicated catch even if
            // the next frame arrives several simulation ticks later.
            Cue(ESign::Restore, P, Core, Porcelain, 16, .22f, E.By);
            return true;
        }
        return false;
    }

    void FShow::KeeperSign(const FSign& S)
    {
        using namespace LostNames;
        const float T = Sat(S.Age / S.Life), A = 1 - T;
        if (S.Kind == ESign::Spill || S.Kind == ESign::Tamped)
        {
            const bool Drop = S.Kind == ESign::Spill, Burn = S.Colour == Fire;
            const float R = S.Radius * (.12f + .88f * Out(Sat(T * 1.8f)));
            const V At = Ground(S.P, .61f);
            if (Drop)
                Sheet(Glass(0x22112c, .92f * A, 1.04f, Oil), At, R);
            Circle(Glass(Drop ? 0x512935 : Soot, .82f * A, 1.25f, Ripple), At, R, 33);
            Circle(Hot(S.Colour, 1.26f * A, Stroke), At + Up * .3, R, Burn ? 21 : 12);
            const int32 Count = Burn ? 31 : 15;
            for (int32 I = 0; I < Count; ++I)
            {
                const V F = TurnXY(I * Turn);
                const float Seed = I * .7225f, Height = (Burn ? 149 : 64) * (.72f + .28f * Cos(Seed * 7));
                const V Toe = At + F * (R * (.74f + .18f * Sin(Seed)));
                if (Burn)
                    Flame(Toe, 48, Height * (.6f + .4f * A) * ForegroundFire(Toe), Seed, .86f * A);
                else
                {
                    const V Q = Toe + Up * (T * A * 4 * Height);
                    Beam(Glass(Drop ? 0x4c1634 : Ashen, .87f * A, 1.1f, Stroke), Toe, Q, 18, 4);
                    Beam(Hot(Honey, .93f * A, Stroke), Q, Q + (F + Up * (1 - T * 2)) * 8, 6, 1);
                }
            }
            return;
        }
        if (!Keeper) return;
        if (S.Kind == ESign::Snuff)
        {
            for (int32 I = 0; I < 7; ++I)
            {
                const V F = TurnXY(I * Turn);
                const V Edge = S.P + F * (19 + S.Radius * Out(T)) - Up * ((27 + 13 * I) * T);
                Beam(Glass(Soot, .81f * A, .78f, Stroke), S.P + F * 13, Edge, 21, 19 * A);
                Beam(Glass(Ashen, .83f * A, 1.1f, Stroke), S.P + F * 18, Edge + F * 8, 7, 2);
            }
            return;
        }
        const bool Home = S.Kind == ESign::Restore;
        const bool Handoff = Home && S.Life < .4f;
        // Trim the passing spark where it passes over the pilgrim or the
        // Keeper's eyes. Keep a full trail away from the faces.
        const V Protected = Handoff
            ? (NameField ? NamePoint(*NameField, *Keeper) : S.Facing)
            : Socket(Keeper->Id, TEXT("face"), Keeper->World(3.12f));
        const V Ray = Unit(Protected - Camera);
        const float Range = FMath::Max(1.f, float(V::Dist(Camera, Protected)));
        const auto Visibility = [&](const V& Point)
        {
            if (!Home) return 1.f;
            const V Delta = Point - Camera;
            const float Depth = float(V::DotProduct(Delta, Ray));
            if (Depth <= 0) return 0.f;
            const float Gap = float((Delta - Ray * Depth).Size()) * (Range / Depth);
            return .075f + .925f * Ease(Sat((Gap - (Handoff ? 22.f : 34.f)) / 26.f));
        };
        const auto Path = [&](float U)
        {
            const float Weight = Ease(Sat(U / .79f));
            return Along(S.P, S.Facing, Weight) + Up * (4 * Weight * (1 - Weight) * S.Radius);
        };
        const V Core = Path(T);
        const float Fade = Sat(A / .24f);
        const float Width = Handoff ? .45f : Home ? .64f : 1.f;
        const float Strength = Fade * Visibility(Core);
        if (!Home)
            Billboard(Glass(Soot, .96f * Fade, .74f, Bead), Core, 21, 33, Time);
        V Prev = Core;
        for (int32 I = 1; I <= 5; ++I)
        {
            const V Q = Path(T - I * .042f);
            const float Light = Visibility(Along(Prev, Q, .5f));
            Beam(Hot(S.Colour, (Home ? .73f : .97f) * Fade * Light, Ribbon),
                 Prev, Q, (22 - 4 * I) * Width, (20 - 4 * I) * Width);
            Prev = Q;
        }
        Shine(Core, S.Radius * 1.92f * Width, S.Colour, (Home ? .33f : .58f) * Strength);
        Billboard(Hot(S.Colour, (Home ? 1.54f : 2.18f) * Strength, Bead), Core, 9 * Width, 14 * Width);
        if (Home) Lamp(Core, Porcelain, 1.32f * Strength, 145);
    }

}
