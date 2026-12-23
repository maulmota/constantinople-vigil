namespace VigilFX
{
    using V = FVector;
    using Tint = uint32;
    constexpr float Tau = UE_PI * 2.f;
    constexpr float Turn = 2.39996323f;
    constexpr Tint Gold = 0xffc857, Honey = 0xf3a635, Milk = 0xfff1cf, Pearl = 0xfffbe7;
    constexpr Tint Moon = 0xb2e4f3, Sea = 0x428398, Gem = 0x568bff, Lapis = 0x3045cc;
    constexpr Tint Fire = 0xff681f, Coal = 0x372021, Copper = 0xc87a49, Blood = 0x7a292f;
    constexpr Tint Mint = 0x7df9cf, Quartz = 0xf5daff, Garnet = 0xb12055, Iris = 0x9a70ed;
    constexpr Tint Danger = 0xff2b2b, Marble = 0xc7c2b8, Purple = 0x764054, Silver = 0xbbd5f8;
    constexpr Tint Jewels[] = {0x3261ed, 0x31b3b0, 0xc42a5a, 0x8050cb, 0x37ac76, 0xfab653};
    const V Up(0, 0, 1), East(1, 0, 0), South(0, 1, 0);

    inline float Sat(float N) { return FMath::Clamp(N, 0.f, 1.f); }
    inline float Frac(float N) { return N - FMath::FloorToFloat(N); }
    inline float Ease(float N) { return N * N * (3 - 2 * N); }
    inline float Out(float N) { return 1.f - FMath::Square(1.f - Sat(N)); }
    inline float Sin(float A) { return FMath::Sin(A); }
    inline float Cos(float A) { return FMath::Cos(A); }
    inline float Sq(float A) { return A * A; }
    inline V TurnXY(float A) { return V(Cos(A), Sin(A), 0); }
    inline V Direction(float Aim) { return TurnXY(-Aim); }
    inline V Side(const V& F) { return V(-F.Y, F.X, 0); }
    inline V Unit(const V& P, const V& Fallback = East) { return P.GetSafeNormal(1.e-7, Fallback); }
    inline V Flat(V P, float Z) { P.Z = Z; return P; }
    inline V Along(const V& A, const V& B, float T) { return A + (B - A) * T; }
    inline V Rotate(const V& X, const V& Y, float A) { return X * Cos(A) + Y * Sin(A); }
    inline FLinearColor Linear(Tint C)
    {
        return FLinearColor::FromSRGBColor(FColor(uint8(C >> 16), uint8(C >> 8), uint8(C), 255));
    }
    inline Tint Blend(Tint A, Tint B, float F)
    {
        const FColor C = FMath::Lerp(Linear(A), Linear(B), Sat(F)).ToFColor(true);
        return (uint32(C.R) << 16) | (uint32(C.G) << 8) | C.B;
    }

    enum ELayer : uint8 { Solid, Veil, Glow };
    enum ETile : uint8
    {
        Plain = 40, Halo, Bead, Stroke, Streak, Shadow, Oil, Crust, Stress, Ripple, Foil, Vane,
        Ribbon, Stone, Linen, Metal, Vein, Star = 60
    };

    struct FBrush
    {
        ELayer Layer;
        FColor Colour;
        FVector2f Param;
        FVector2f Origin;
        static constexpr float Width = 247.f / 2048.f;

        FBrush(ELayer InLayer, Tint Pigment, float Strength, float Factor, int32 Tile)
            : Layer(InLayer), Colour(Linear(Pigment).ToFColor(false))
            , Param(Strength, Sat(Factor))
            , Origin(((Tile & 7) * 256 + 4.5f) / 2048.f, ((Tile >> 3) * 256 + 4.5f) / 2048.f)
        {
        }

        FVector2f UV(float U, float W) const { return Origin + FVector2f(U * Width, W * Width); }
    };

    inline FBrush Lit(Tint Colour, float Metallic = .1f, float Heat = .045f, int32 Tile = Plain)
    {
        return FBrush(Solid, Colour, Heat, Metallic, Tile);
    }
    inline FBrush Glass(Tint Colour, float Alpha, float Gain = .95f, int32 Tile = Plain)
    {
        return FBrush(Veil, Colour, Gain, Alpha, Tile);
    }
    inline FBrush Hot(Tint Colour, float Gain, int32 Tile = Plain)
    {
        return FBrush(Glow, Colour, Gain, 1, Tile);
    }

    struct FDeck
    {
        FPacket& Packet;
        V Camera, Right, Vertical, Forward;
        float Floor;
        float Density;
        float Time;

        FDeck(FPacket& InPacket, const FVigilFrame& Frame, float InFloor, float Clock)
            : Packet(InPacket), Camera(Frame.Camera), Floor(InFloor), Time(Clock)
        {
            const FRotationMatrix View(Frame.View);
            Forward = View.GetUnitAxis(EAxis::X);
            Right = View.GetUnitAxis(EAxis::Y);
            Vertical = View.GetUnitAxis(EAxis::Z);
            constexpr float Levels[] = {.45f, .7f, 1.f, 1.15f};
            Density = Levels[FMath::Clamp(Frame.Quality, 0, 3)];
        }

        static void Add(FBatch& Mesh, const FBrush& Ink, const V& Pos, float X, float Y, float Value,
                        const FVector3f& Tangent, const FVector3f& Normal)
        {
            FDynamicMeshVertex& Vertex = Mesh.Vertices.Emplace_GetRef(FVector3f(Pos), Tangent, Normal, Ink.UV(X, Y), Ink.Colour);
            Vertex.TextureCoordinate[1] = FVector2f(Ink.Param.X * Value, Ink.Param.Y);
        }

        // The four corners run around the perimeter of the patch starting
        // at upper left. A triangle is a three-vertex patch.
        void Patch(const FBrush& Ink, const V& A, const V& B, const V& C, const V& D,
                   float Left = 1, float RightEdge = 1, bool Triangle = false, float TopUV = 0, float BottomUV = 1)
        {
            FBatch& Mesh = Packet.Batches[Ink.Layer];
            const uint32 Start = Mesh.Vertices.Num();
            if (Start + 4u > uint32(Mesh.VertexLimit)) { ++Mesh.Dropped; return; }
            FVector3f Axis(1, 0, 0), Normal(0, 0, 1);
            if (Ink.Layer == Solid)
            {
                const V Tangent = Unit(B - A);
                Axis = FVector3f(Tangent);
                Normal = FVector3f(Unit(V::CrossProduct(C - A, Tangent), Up));
            }
            Add(Mesh, Ink, A, 0, TopUV, Left, Axis, Normal);
            Add(Mesh, Ink, B, 1, TopUV, RightEdge, Axis, Normal);
            Add(Mesh, Ink, C, 1, BottomUV, RightEdge, Axis, Normal);
            if (!Triangle) Add(Mesh, Ink, D, 0, BottomUV, Left, Axis, Normal);
            const int32 At = Mesh.Indices.AddUninitialized(Triangle ? 3 : 6);
            uint32* Indices = Mesh.Indices.GetData() + At;
            Indices[0] = Start; Indices[1] = Start + 1; Indices[2] = Start + 2;
            if (!Triangle) { Indices[3] = Start; Indices[4] = Start + 2; Indices[5] = Start + 3; }
        }

        void Tri(const FBrush& Ink, const V& A, const V& B, const V& C)
        {
            Patch(Ink, A, B, C, C, 1, 1, true);
        }

        void Panel(const FBrush& Ink, const V& P, const V& Across, const V& Height)
        {
            Patch(Ink, P - Across + Height, P + Across + Height, P + Across - Height, P - Across - Height);
        }

        void Billboard(const FBrush& Ink, const V& P, float X, float Y, float Twist = 0)
        {
            const V H = Rotate(Right, Vertical, Twist) * X;
            const V B = Rotate(Vertical, -Right, Twist) * Y;
            Panel(Ink, P, H, B);
        }

        void Shine(const V& P, float Size, Tint Colour, float Gain)
        {
            if (Size > .2f && Gain > .003f) Billboard(Hot(Colour, Gain, Halo), P, Size, Size);
        }

        void Sheet(const FBrush& Ink, const V& P, float Radius, float Rotation = 0)
        {
            const V U = TurnXY(Rotation);
            Panel(Ink, P, U * Radius, Side(U) * Radius);
        }

        void Beam(const FBrush& Ink, const V& A, const V& B, float Width, float EndWidth = -1,
                  float Left = 1, float End = 1, bool Planar = false)
        {
            const V Offset = Unit(V::CrossProduct(B - A, Planar ? Up : Camera - A), Right) * .5f;
            const V U = Offset * Width;
            const V W = Offset * (EndWidth < 0 ? Width : EndWidth);
            Patch(Ink, A + U, B + W, B - W, A - U, Left, End);
        }

        // A curved strip has a soft, rippled transverse profile in the
        // atlas. Fade longitudinally on the shared vertices too, so a
        // crest thins into droplets without a square cut at either end.
        void WetSheet(const V& A, const V& B, const V& HalfA, const V& HalfB,
                      float AlphaA, float AlphaB, Tint Hue, float Strength = 1.08f)
        {
            if (FMath::Max(AlphaA, AlphaB) < .001f) return;
            auto& Vertices = Packet.Batches[Veil].Vertices;
            const int32 At = Vertices.Num();
            Patch(Glass(Hue, 1, Strength, Ripple), A + HalfA, B + HalfB, B - HalfB, A - HalfA);
            if (Vertices.Num() == At) return;
            Vertices[At].TextureCoordinate[1].Y = Vertices[At + 3].TextureCoordinate[1].Y = Sat(AlphaA);
            Vertices[At + 1].TextureCoordinate[1].Y = Vertices[At + 2].TextureCoordinate[1].Y = Sat(AlphaB);
        }

        int32 Segments(float Radius, float Angle) const
        {
            return FMath::Clamp(FMath::CeilToInt((6.f + .045f * Radius) * FMath::Abs(Angle) *
                (.64f + .36f * Density)), 5, 104);
        }

        void Circle(const FBrush& Ink, const V& P, float Radius, float Width,
                    float Start = 0, float Span = Tau, const V& X = East, const V& Y = South,
                    float Taper = 0, int32 Count = 0)
        {
            if (Radius < .12f || Width < .025f || FMath::Abs(Span) < .003f) return;
            const int32 N = Count > 0 ? Count : Segments(Radius, Span);
            V A = Rotate(X, Y, Start);
            float WA = .5f * Width;
            for (int32 I = 1; I <= N; ++I)
            {
                const float S = I / float(N);
                const V B = Rotate(X, Y, Start + Span * S);
                const float WB = .5f * Width * (1 - Taper * S);
                Patch(Ink, P + A * (Radius + WA), P + B * (Radius + WB),
                      P + B * (Radius - WB), P + A * (Radius - WA));
                A = B; WA = WB;
            }
        }

        void Wedge(const FBrush& Ink, const V& P, float Radius, float Start, float Span)
        {
            const int32 N = Segments(Radius, Span);
            V A = P + TurnXY(Start) * Radius;
            for (int32 I = 1; I <= N; ++I)
            {
                const V B = P + TurnXY(Start + Span * I / N) * Radius;
                Tri(Ink, P, A, B);
                A = B;
            }
        }

        void Flame(const V& P, float Width, float Height, float Seed, float Alpha = 1, float Power = 2.35f,
                   const V& Drift = V::ZeroVector, float RootWidth = 1.f, bool OnFloor = false,
                   float Curl = 0.f)
        {
            if (Height < 1 || Alpha < .01f) return;
            const float T = Time * (1.12f + .165f * Sin(Seed * 1.1f)) + Seed * .317f;
            const int32 Tile = FMath::FloorToInt(T * 32) & 31;
            const V D = Right * (.5f * Width);
            const V Top = P + Up * Height + Drift + D * (.18f * Sin(6.f * T));
            // Spilled fuel has a broad bed. A flame carried on a wick, arrow
            // or sleeve starts at a small point and opens into the air.
            const V Root = D * RootWidth + Up * ((1 - RootWidth) * .085f * Height * Sin(Seed * 5));
            const V Crest = D * (1 + .44f * (1 - RootWidth));
            const FBrush Plume = Glass(0xffffff, Alpha, Power, Tile);
            const auto Rise = [&](const V& Base, float BaseUV)
            {
                if (Curl == 0)
                {
                    Patch(Plume, Top - Crest, Top + Crest, Base + Root, Base - Root, 1, 1, false, 0, BaseUV);
                    return;
                }
                // A transverse bend in projected fuel. The edges share
                // geometry and atlas coordinates at the turn, including
                // where the tongue is folded back along the floor.
                const float Lift = .48f + .12f * Curl;
                const V Centre = Along(Base, Top, Lift) + D * Curl;
                const V Radius = Along(Root, Crest, Lift) + D * (.16f * FMath::Abs(Curl));
                const V A = Centre - Radius, B = Centre + Radius;
                const float UV = BaseUV * (1 - Lift);
                Patch(Plume, Top - Crest, Top + Crest, B, A, 1, 1, false, 0, UV);
                Patch(Plume, A, B, Base + Root, Base - Root, 1, 1, false, UV, BaseUV);
            };
            if (!OnFloor)
            {
                Rise(P, 1);
                return;
            }
            // Fold the base of the moving plume onto the fuel. The lower
            // strip shares its exact UV seam with the rising sheet, ending
            // in a soft, irregular footprint on the rendered liquid plane.
            const V Bed = Flat(P, Floor + .47f);
            const V Toe = Bed + Unit(Flat(Camera - P, 0), -East) * (.27f * Width)
                          + D * (.19f * Sin(Seed * 3.7f));
            const V Splay = Flat(Root, 0) * (.84f + .18f * Sin(Seed * 2.9f));
            const V Fold = Bed + Up * (.115f * Height) + Drift * .09f;
            constexpr float Seam = .808f;
            Rise(Fold, Seam);
            Patch(Plume, Fold - Root, Fold + Root, Toe + Splay, Toe - Splay, 1, 1, false, Seam, 1);
        }

        // Thin beveled shards with a central ridge and a bright polished edge.
        void Shard(const FBrush& Ink, const V& P, const V& Long, const V& Across, const V& Rise, bool Rim = false)
        {
            const V A = P + Long, B = P + Across - Long * .27, C = P - Long;
            const V D = P - Across + Long * .19, E = P + Rise;
            Tri(Ink, A, B, E); Tri(Ink, B, C, E); Tri(Ink, C, D, E); Tri(Ink, D, A, E);
            Patch(Ink, D, C, B, A);
            if (Rim) Beam(Hot(Milk, 1.8f, Stroke), D, A, .9f, .2f);
        }

        void Rod(const FBrush& Ink, const V& A, const V& B, float RA, float RB, int32 N = 6)
        {
            const V Axis = Unit(B - A);
            const V X = Unit(V::CrossProduct(Axis, FMath::Abs(Axis.Z) > .9 ? South : Up));
            const V Y = V::CrossProduct(Axis, X);
            V Prev = X;
            for (int32 I = 1; I <= N; ++I)
            {
                const V Dir = Rotate(X, Y, I * Tau / N);
                if (RB > .001f)
                    Patch(Ink, A + Prev * RA, B + Prev * RB, B + Dir * RB, A + Dir * RA);
                else Tri(Ink, A + Prev * RA, B, A + Dir * RA);
                Prev = Dir;
            }
        }

        void Arrow(const V& Tip, const V& Dir, float Length, Tint Colour, float Power, bool Burning,
                   bool Detailed = true)
        {
            const V Nock = Tip - Dir * Length;
            const V U = Unit(V::CrossProduct(Dir, Up), Right);
            const V W = Unit(V::CrossProduct(U, Dir), Vertical);
            Rod(Lit(Burning ? 0x452c1e : 0xaf783a, .03f, .09f), Nock, Tip - Dir * 5, .81f, .62f, Detailed ? 6 : 3);
            if (Detailed)
            {
                Rod(Lit(Honey, .68f, .22f), Nock + Dir * 13, Nock + Dir * 15, 1.f, .9f);
                Rod(Lit(Copper, .5f), Tip - Dir * 12, Tip - Dir * 8, .87f, 1.3f);
            }
            for (int32 J = 0; J < 3; ++J)
            {
                const V F = Rotate(U, W, J * Tau / 3) * 3.45;
                Patch(Lit(J ? 0xddd1ab : Colour, .05f, .11f, Linen),
                      Nock + Dir * 1.5, Nock + Dir * 4 + F, Nock + Dir * 12 + F * .54, Nock + Dir * 14);
            }
            const float Size = 1.f + .8f * Power;
            Shard(Lit(Colour, .66f, .42f + 1.14f * Power), Tip - Dir * (6 * Size), Dir * (6 * Size),
                  U * (2.55 * Size), W * (1.6 * Size), Detailed);
            if (Power > 0 || Burning)
            {
                Shine(Tip - Dir * 4, 12 + Power * 28, Colour, .37f + Power * .85f);
                if (Burning) Flame(Tip - Up * 5, 21, 41, 3, .97f, 3.4f, -Dir * 26, .26f);
            }
        }
    };
}
