namespace VigilFX
{
    namespace Mosaic
    {
        constexpr int32 Vertices = 20, Indices = 60;

        // Glass beneath a hammered gold face. The cap, chamfer and amber
        // back share positions but have different normals at each hard
        // edge. All use the metal tile, so interpolation stays in one cell.
        inline void Tile(FDeck& FX, const V& Centre, const V& X, const V& Y, const V& Z,
                         float Size, float Twist, float Tail)
        {
            auto& Mesh = FX.Packet.Batches[Solid];
            if (Size < .12f) return;
            const int32 Base = Mesh.Vertices.Num();
            if (Base + Vertices > Mesh.VertexLimit) { ++Mesh.Dropped; return; }
            const V A = X / Size, B = Y / Size, N = Z / Size;
            const float M = .80f + .075f * Twist;
            const V Edge = Y * M;
            V P = Centre;
            P.Z = FMath::Max(P.Z, FX.Floor + FMath::Abs(X.Z) + FMath::Abs(Edge.Z) + .28 * FMath::Abs(Z.Z));
            static const FBrush Face = Lit(Gold, .85f, .38f, Metal);
            static const FBrush Light = Lit(0xffedc1, .72f, .47f, Metal);
            static const FBrush FoilEdge = Lit(0xe29339, .74f, .29f, Metal);
            static const FBrush GlassEdge = Lit(0xbb6124, .23f, .21f, Metal);
            static const FBrush BaseCoat = Lit(0x854526, .19f, .16f, Metal);
            static const FBrush Back = Lit(0xc2762c, .38f, .24f, Metal);
            constexpr int32 SX[] = {-1,-1,1,1}, SY[] = {-1,1,1,-1};
            const int32 White = FMath::Clamp(int32(4 * Twist), 0, 3);
            V Lip[4];
            const FVector3f Axis(A), Top(N), Bottom(-N);
            for (int32 I = 0; I < 4; ++I)
            {
                const float U = float(SX[I]), W = float(SY[I]);
                const V D = X * U + Edge * W;
                const V SideNormal = (A * U + B * W) * .7071067812;
                const FVector3f SideAxis((A * W - B * U) * .7071067812);
                const float Chip = I == White ? .748f : .842f;
                Lip[I] = P + D * Chip + Z * .27;
                const V Rim = P + D + Z * .09;
                const V Heel = P + D * .95 - Z * .26;
                const float Tick = .86f + .19f * Twist;
                FDeck::Add(Mesh, Face, Lip[I], .5f + U * .34f, .5f + W * .34f, Tick, Axis, Top);
                FDeck::Add(Mesh, I == White || I == (White + 1) % 4 ? Light : FoilEdge, Lip[I],
                           .5f + U * .21f, .5f + W * .21f, 1, SideAxis, FVector3f(SideNormal * .60 + N * .80));
                FDeck::Add(Mesh, GlassEdge, Rim, .5f + U * .48f, .5f + W * .48f, 1,
                           SideAxis, FVector3f(SideNormal * .96 + N * .28));
                FDeck::Add(Mesh, BaseCoat, Heel, .5f + U * .19f, .5f + W * .19f, 1,
                           SideAxis, FVector3f(SideNormal * .96 - N * .28));
                FDeck::Add(Mesh, Back, Heel, .5f + U * .45f, .5f - W * .45f, Tick, Axis, Bottom);
            }
            const int32 Start = Mesh.Indices.AddUninitialized(Indices);
            uint32* To = Mesh.Indices.GetData() + Start;
            const auto Quad = [&](int32 I, int32 J, int32 K, int32 L)
            {
                *To++ = Base + I; *To++ = Base + J; *To++ = Base + K;
                *To++ = Base + I; *To++ = Base + K; *To++ = Base + L;
            };
            Quad(0, 5, 10, 15);
            Quad(19, 14, 9, 4);
            for (int32 I = 0; I < 4; ++I)
            {
                const int32 L = I * 5, R = ((I + 1) % 4) * 5;
                Quad(L + 2, R + 2, R + 1, L + 1);
                Quad(L + 3, R + 3, R + 2, L + 2);
            }
            // One cut catches the eye as the tile rolls towards the
            // hanging lamps. The small halo stays below the old gain.
            const V Eye = Unit(FX.Camera - P, Up);
            const V Half = Unit(Eye + Up, Eye);
            const float Front = Sat(float(V::DotProduct(N, Eye)) * 3);
            const float Glint = Sq(Sq(Sq(Sat(float(V::DotProduct(N, Half)))))) * Front;
            FX.Shine(P, 1.61f * Size, Gold, (.066f + .11f * Glint) * Tail);
            if (Glint > .19f)
                FX.Beam(Hot(Milk, .86f * Tail * Glint, Stroke), Lip[White], Lip[(White + 1) % 4], .73f, .2f);
        }
    }

    void FShow::Sparks(const V& P, const V& Facing, int32 Count, float Force, Tint Colour)
    {
        const int32 N = FMath::RoundToInt(Count * Density);
        for (int32 I = 0; I < N && State.Fragments.Num() < ParticleCap; ++I)
        {
            const V Dir = TurnXY(Rand() * Tau);
            const float Speed = Between(124, 673) * Force;
            const V Velocity = (Facing * Between(.27f, 1.12f) + Dir * Between(.25f, .95f) + Up * Between(-.53f, 1.14f)) * Speed;
            Emit(EFragment::Spark, P + Dir * Between(1, 9), Velocity, Colour, Between(.54f, 1.74f), Between(.16f, .54f));
        }
    }

    void FShow::Spray(const V& P, const V& Facing, FName Material, float Size, float Height)
    {
        if (Material == TEXT("wood"))
        {
            // Straw fans back toward the striking edge. A few heavier
            // splinters travel low, fall fast and settle below the target.
            const V Away = Unit(-Flat(Facing, 0)), Across = Side(Away);
            const int32 Pieces = FMath::RoundToInt(19 * Density * Size);
            const float Force = .46f + .63f * FMath::Min(Size, 1.4f);
            for (int32 I = 0; I < Pieces; ++I)
            {
                const bool Straw = I % 4 != 0;
                const V Origin = P + Across * Between(-8, 8) + Up * Between(-8, 8);
                const V Velocity = (Away * Between(46, 231) + Across * Between(-192, 192)
                                   + Up * Between(-56, Straw ? 239 : 168)) * Force;
                Emit(Straw ? EFragment::Straw : EFragment::Splinter, Origin, Velocity,
                     Straw ? (I % 3 ? 0xe7c585 : 0xbd853f) : 0x965e34,
                     Between(.92f, Straw ? 2.04f : 2.75f), Between(.64f, 1.31f), Straw ? 551 : 980);
                if (I % 5 == 0)
                    Emit(EFragment::Mist, Origin, Velocity * .36 + Up * 31, 0xb48d5f, Between(16, 28), .46f, 62);
            }
            return;
        }
        const bool Water = Material == TEXT("water"), Gilt = Material == TEXT("gold");
        const bool Bronze = Material == TEXT("bronze"), Ash = Material == TEXT("ash") || Material == TEXT("fire");
        const bool Flesh = Material == TEXT("flesh"), Glisten = Material == TEXT("glass");
        if (Bronze || Ash || Gilt) Sparks(P, Facing, FMath::RoundToInt((Bronze ? 49 : 25) * Size), .87f * Size, Ash ? Fire : Honey);
        const int32 N = FMath::RoundToInt((Water ? 44 : Flesh ? 11 : Gilt ? 39 : 26) * Density * Size);
        for (int32 I = 0; I < N && State.Fragments.Num() < ParticleCap; ++I)
        {
            const V Radial = TurnXY(I * Turn + Rand() * .42f);
            const V Origin = P + Radial * Between(1, 12) + Up * (Height * Between(-.5f, .5f));
            const V Velocity = (Facing * Between(102, 419) + Radial * Between(66, 328) + Up * Between(-147, 402)) * Size;
            const float Scale = FMath::Min(1.3f, Size), Life = Between(.38f, 1.17f);
            if (Water)
            {
                const bool Fibre = I % 13 == 0;
                Emit(Fibre ? EFragment::Oar : EFragment::Splash, Origin, Velocity,
                    Fibre ? 0xb69276 : I % 3 ? Moon : Pearl, (.77f + Sq(Rand()) * 2.43f) * Scale, Life);
            }
            else if (Gilt || Bronze)
            {
                Emit(Gilt ? EFragment::Leaf : EFragment::Flake, Origin, Velocity, Gilt ? Gold : Copper,
                     (1.28f + Sq(Rand()) * 4.f) * Scale, Life, Gilt ? 577.f : 980.f);
            }
            else if (Glisten)
                Emit(EFragment::Gemstone, Origin, Velocity, Jewels[I % 6], Between(1.48f, 4.36f) * Scale, Life);
            else if (Flesh)
                Emit(EFragment::Ichor, Origin, Velocity * .75, Blood, Between(.62f, 1.64f) * Scale, Life * .7f);
            else
            {
                Emit(Ash ? EFragment::Cinder : EFragment::MarbleChip, Origin, Velocity, Ash ? Coal : Marble,
                    Between(.83f, 4.3f) * Scale, Life);
                if (I % 4 == 0)
                    Emit(EFragment::Mist, Origin, Velocity * .27 + Up * 32, Ash ? 0x3d2b20 : 0xcdba9d, Between(18, 44), Life, 42);
            }
            if (Water && I % 10 == 0) Emit(EFragment::Mist, Origin, Velocity * .51, Moon, Between(13, 24), .28f, 240);
        }
    }

    void FShow::UpdateFragments()
    {
        using K = EFragment;
        for (int32 I = State.Fragments.Num() - 1; I >= 0; --I)
        {
            FFragment& E = State.Fragments[I];
            if (E.Age >= E.Life)
            {
                State.Fragments.RemoveAtSwap(I, 1, EAllowShrinking::No);
                continue;
            }
            const float L = E.Age / E.Life, Tail = Sat((1 - L) * 4);
            const float Spin = E.Twist * 17 + (E.LandedAt >= 0 ? E.LandedAt : E.Age) * (4 + E.Twist * 12);
            const bool Deliver = E.Kind == K::Loot && Frame.VictorySeconds >= 0.f;
            if (Deliver)
            {
                // Hermite continuation from the current position and tangent
                // to the moving bracer, ending at rest. Re-evaluating only
                // the remaining interval keeps the deadline across frame
                // skips, locked poses and a moving off-hand.
                const FVigilBody* To = Frame.Find(E.Body);
                if (!To || !To->Live())
                {
                    State.Fragments.RemoveAtSwap(I, 1, EAllowShrinking::No);
                    continue;
                }
                const V Hand = Socket(E.Body, TEXT("handL"), To->World(1));
                const float Remain = FMath::Max(.00001f, E.Life - E.Age);
                const float U = E.Age + Dt >= E.Life ? 1.f : Sat(Dt / Remain), Left = 1 - U;
                const V From = E.P - Hand;
                E.P = Hand + (From * (1 + 2 * U) + E.Velocity * Dt) * (Left * Left);
                E.Velocity = (From * (-6 * U / Remain) + E.Velocity * (1 - 3 * U)) * Left;
                // Tile() keeps the visible corners above the mirror even
                // if the wrist briefly submerges during a finishing roll.
            }
            else if (E.Kind == K::Loot)
            {
                if (const auto* To = Frame.Find(E.Body))
                {
                    // A piece first clears the falling enemy, then draws an
                    // arc to the player's bracer. Drops are already credited.
                    const float Attract = Sat((L - .26f) / .74f);
                    const V Hand = Socket(E.Body, TEXT("handL"), To->World(1));
                    const V Goal = Hand + Up * (99 * Sin(UE_PI * Attract));
                    E.Velocity += (Goal - E.P) * (Dt * (11 + Attract * 145)) - E.Velocity * (Dt * 8.f * Attract);
                    E.Gravity = 516 * (1 - Attract);
                    if (Attract > .6f) E.P = Along(E.P, Hand, Sat((Attract - .6f) * Dt * 48));
                }
            }
            if (!Deliver && E.LandedAt >= 0) E.P.Z = Floor;
            else if (!Deliver)
            {
                // Ballistic motion in centimetres. A low restitution and
                // tangential drag stop skittering after the third contact.
                E.P += E.Velocity * Dt - Up * (.5f * E.Gravity * Dt * Dt);
                E.Velocity.Z -= E.Gravity * Dt;
                if (E.Kind == K::Leaf || E.Kind == K::Mist || E.Kind == K::Straw)
                {
                    E.Velocity *= FMath::Exp(-1.73f * Dt);
                    E.Velocity += South * (Sin(Spin) * Dt * 76);
                }
                if (E.P.Z < Floor && E.Velocity.Z <= 0)
                {
                    E.P.Z = Floor;
                    if (E.Kind == K::Splash || E.Kind == K::Ichor)
                    {
                        if (E.Kind == K::Splash && E.Twist < .21f && State.Signs.Num() < 95)
                            Cue(ESign::Ripple, E.P, East, Moon, 13 + E.Twist * 53, .24f);
                        State.Fragments.RemoveAtSwap(I, 1, EAllowShrinking::No);
                        continue;
                    }
                    E.Velocity.Z *= -.31;
                    E.Velocity.X *= .74;
                    E.Velocity.Y *= .74;
                    if (E.Velocity.Z < 54 && E.Kind != K::Loot)
                    {
                        E.Velocity = V::ZeroVector;
                        E.LandedAt = E.Age;
                    }
                }
            }
            E.Age += Dt;
            if (V::DotProduct(E.P - Camera, Forward) < -80) continue;
            const V& P = E.P;
            // The small walking name must stay distinct in a spray of
            // embers. Never suppress pickups, the released oil or warnings.
            if (NameField && (E.Kind == K::Spark || E.Kind == K::Cinder || E.Kind == K::Mist) &&
                E.Twist < .71f && V::DistSquared2D(P, Vigil::World(NameField->X, NameField->Z)) < Sq(335))
                continue;
            const float Size = E.Size * Tail;
            if (E.Kind == K::Spark)
            {
                if (Size < .2f) continue;
                const V Drag = E.Velocity * (.042 + .013 * E.Twist);
                const Tint C = Blend(E.Colour, E.Colour == Fire ? Honey : Milk, Sat(1 - L * 2.35f));
                if (E.LandedAt >= 0 || Drag.SizeSquared() < 4)
                    Shine(P, 3 * Size, C, 2 * Tail);
                else
                {
                    Beam(Hot(C, 2.9f * Tail, Stroke), P, P - Drag, Size * 1.61f, .17f, 1, .23f);
                    if (E.Twist > .61f) Shine(P, 4 * Size, C, .83f * Tail);
                }
                continue;
            }
            if (E.Kind == K::Mist)
            {
                const float W = Size * (.64f + L);
                Billboard(Glass(E.Colour, .39f * Tail * (1 - L), .81f, 32 + int32(E.Twist * 8) % 8), P, W, W, Spin * .24f);
                continue;
            }
            if (E.Kind == K::GlowFly)
            {
                Shine(P, 4 * Size, E.Colour, Tail);
                Billboard(Hot(E.Colour, 2.74f * Tail, Bead), P, Size, 1.52f * Size);
                continue;
            }
            if (E.Kind == K::Splash || E.Kind == K::Ichor)
            {
                // A droplet passing the shoulder camera should never grow
                // to cover an arrow or the player's aiming point.
                const bool Water = E.Kind == K::Splash;
                const float Depth = float(V::DotProduct(P - Camera, Forward));
                const float W = Water ? FMath::Min(Size, .0046f * Depth) : Size;
                if (W <= .045f) continue;
                const V Nose = Unit(E.Velocity, Up) * (W * (1 + FMath::Min(2.7, E.Velocity.Size() * .003)));
                const V Cross = Unit(V::CrossProduct(Camera - P, Nose), Right) * W;
                Panel(Glass(E.Colour, Water ? .68f : .81f, Water ? 1.04f : .35f, Bead), P, Cross, Nose);
                if (Water) Beam(Hot(Pearl, 1.35f, Streak), P + Cross * .46, P + Nose, W * .64f, .16f);
                continue;
            }
            const V X = TurnXY(Spin) * Size;
            const V Y = (E.LandedAt >= 0 ? Unit(Side(X)) : Rotate(Up, Unit(Side(X)), Spin * .57f)) * Size;
            const V Z = Unit(V::CrossProduct(X, Y), Up) * Size;
            if (E.Kind == K::Loot)
                Mosaic::Tile(*this, P, X, Y, Z, Size, E.Twist, Tail);
            else if (E.Kind == K::Straw)
            {
                const V Root = P - Y * 3.1, Bend = P + X * .64, Tip = P + Y * 3 + X * .32;
                const FBrush Fibre = Lit(E.Colour, .03f, .31f, Linen);
                Patch(Fibre, Root - X * .18, Bend - X * .23, Bend + X * .23, Root + X * .18);
                Tri(Fibre, Bend - X * .23, Tip, Bend + X * .23);
            }
            else if (E.Kind == K::Splinter)
                Shard(Lit(E.Colour, .02f, .12f, Stone), P, Y * 2.72, X * .61, Z * .47);
            else if (E.Kind == K::Gemstone)
            {
                Shard(Lit(E.Colour, .38f, .62f + .47f * Cos(Spin), Vein + int32(E.Twist * 4) % 4),
                      P, Y * 2.2, X, Z * .66, Size > 2.1f && E.Twist > .47f);
            }
            else if (E.Kind == K::Oar)
            {
                Rod(Lit(E.Colour, .04f, .13f, Stone), P - Y * 2, P + Y * 2, Size * .28f, Size * .08f, 3);
            }
            else if (E.Kind == K::MarbleChip || E.Kind == K::Cinder)
            {
                Tri(Lit(E.Colour, .04f, .05f, Stone), P - X, P + Y * 1.88, P + X + Z * .5);
                if (E.Kind == K::Cinder && E.Twist > .27f)
                    Beam(Hot(Fire, Sq(1 - L) * 1.67f, Stroke), P - X, P + Y * 1.88, Size * .89f);
            }
            else
            {
                const float HotEdge = E.Kind == K::Flake ? .19f : .45f;
                const auto Leaf = Lit(E.Colour, .84f, HotEdge, Metal);
                const V Curl = Z * (.22 * Cos(Spin * .81f));
                Patch(Leaf, P - X - Y, P + X - Y, P + X + Y + Curl, P - X + Y - Curl);
                if (E.Kind == K::Leaf && Cos(Spin) > .54f)
                    Beam(Hot(Milk, .97f * Tail), P - X - Y, P + X - Y, .91f, .15f);
            }
        }
    }

    void FShow::SubmitLights()
    {
        for (int32 I = State.Flashes.Num() - 1; I >= 0; --I)
        {
            FLux& F = State.Flashes[I];
            const float Life = F.Score;
            const float Fade = 1.f - Sat(F.Age / Life);
            Lamp(F.P, F.Colour, F.Bright * Fade * Fade, F.Radius);
            F.Age += Dt;
            if (F.Age >= Life) State.Flashes.RemoveAtSwap(I, 1, EAllowShrinking::No);
        }
        Candidates.Sort([](const FLux& A, const FLux& B) { return A.Score > B.Score; });
        const int32 Budget = FMath::Clamp(2 + Frame.Quality * 2, 2, 6);
        const auto ApplyLight = [&](const FLux& Choice, int32 Slot, bool Edge)
        {
            if (UPointLightComponent* Light = State.Lights[Slot].Get())
            {
                Light->SetWorldLocation(Choice.P);
                // Channel 1 lights the fighting rigs without brightening
                // the already luminous river or washing out the inlay.
                Light->SetLightingChannels(!Choice.FighterOnly, Choice.FighterOnly, false);
                Light->SetLightColor(Linear(Choice.Colour));
                Light->SetAttenuationRadius(Choice.Radius);
                // The smooth flooded mirror otherwise shows a solid image
                // of the 14 cm emitter under each oar. Keep its diffuse
                // cast. Restore full glints as the source leaves the water.
                const float Rise = float(Choice.P.Z) - Floor;
                const float Reflection = Frame.State == TEXT("drowned")
                    ? .075f + .925f * Ease(Sat((Rise - 32.f) / 48.f)) : 1.f;
                Light->SetSpecularScale(Edge ? .21f : Choice.FighterOnly ? .36f : Reflection);
                Light->SetIntensity(Choice.Bright);
            }
        };
        // Never sacrifice the strongest action lights. Medium and higher
        // may use one existing slot for the player's shoulder. On Low, and
        // for an ally's softer fill, use only an otherwise vacant slot.
        const int32 Limit = Budget - (ReserveShoulder ? 1 : 0);
        int32 N = 0;
        V Used[6];
        for (const FLux& Choice : Candidates)
        {
            if (N == Limit) break;
            bool Close = false;
            for (int32 J = 0; J < N; ++J) Close |= V::DistSquared(Choice.P, Used[J]) < 69 * 69;
            if (Close) continue;
            ApplyLight(Choice, N, false);
            Used[N++] = Choice.P;
        }
        for (const FLux& Edge : ShoulderLights)
        {
            if (N == Budget) break;
            ApplyLight(Edge, N++, true);
        }
        for (; N < 6; ++N)
            if (auto* Light = State.Lights[N].Get()) Light->SetIntensity(0);
    }
}
