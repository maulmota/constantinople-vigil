#include "VigilEffects.Chain.inl"

namespace VigilFX
{
    void FShow::Link(const V& P, float Size, const V& Axis, float Twist, Tint Colour)
    {
        // Same 32x10 and 16x6 iron loops, vertex normals and iron oxide as the
        // Warden's weapon. Keep a UV duplicate at each seam, with shared indices
        // everywhere else. The native loop's centre line is 23.8 cm from its pivot.
        using namespace HarbourIron;
        FBatch& Mesh = Packet.Batches[Solid];
        const uint32 Start = Mesh.Vertices.Num();
        const bool Near = Density >= .7f && V::DistSquared(P, Camera) < Sq(1220.f) &&
            Start + 363u <= uint32(Mesh.VertexLimit);
        const int32 Rows = Near ? 32 : 16, Sides = Near ? 10 : 6;
        const int32 Stride = Sides + 1;
        if (Start + uint32((Rows + 1) * Stride) > uint32(Mesh.VertexLimit)) { ++Mesh.Dropped; return; }
        const FPoint* Points = Near ? Fine : Coarse;
        const V Across = Unit(V::CrossProduct(Axis, FMath::Abs(Axis.Z) > .94 ? East : Up));
        const V X = Rotate(Across, V::CrossProduct(Axis, Across), Twist);
        const V Y = V::CrossProduct(X, Axis); // reflect glTF winding into the native clockwise deck
        const float Scale = Size / 23800.f;
        FBrush Iron = Lit(Colour, .71f, .115f, Plain);
        const FColor Edge = Iron.Colour;
        const int32 At = Mesh.Indices.AddUninitialized(6 * Rows * Sides);
        uint32* Ix = Mesh.Indices.GetData() + At;
        for (int32 I = 0; I <= Rows; ++I)
        {
            const int32 Ring = I == Rows ? 0 : I;
            const FPoint* Line = Points + Ring * Sides;
            const FPoint* Prev = Points + ((Ring + Rows - 1) % Rows) * Sides;
            const FPoint* Next = Points + ((Ring + 1) % Rows) * Sides;
            const V Course = Unit(Axis * (Next->X - Prev->X) + X * (Next->Y - Prev->Y));
            for (int32 J = 0; J <= Sides; ++J)
            {
                const FPoint& Q = Line[J == Sides ? 0 : J];
                const V Pos = P + (Axis * Q.X + X * Q.Y + Y * Q.Z) * Scale;
                const V N = (Axis * Q.NX + X * Q.NY + Y * Q.NZ) / 32767.;
                const V T = Unit(Course - N * V::DotProduct(Course, N), Course);
                // Exposed edges show a little warm polished metal through the scale.
                Iron.Colour = FColor(uint8(.337f * Q.R + .046f * Edge.R), uint8(.337f * Q.G + .046f * Edge.G),
                                     uint8(.337f * Q.B + .046f * Edge.B), 255);
                // A rising chain is part of the red eruption. A thin,
                // hot rim lets it read against the Warden's black flank
                // without sharing the glint on the breakable floor links.
                const float Face = FMath::Abs(float(V::DotProduct(N, Unit(Camera - Pos, Up))));
                const float Ember = Sq(1.f - Sat(Face));
                Iron.Colour.R += uint8(118.f * Ember);
                Iron.Colour.G += uint8(20.f * Ember);
                Iron.Param.X = .21f + Ember * 1.02f;
                Add(Mesh, Iron, Pos, float(I) / Rows, float(J) / Sides, 1, FVector3f(T), FVector3f(N));
                if (I < Rows && J < Sides)
                {
                    const uint32 A = Start + I * Stride + J, B = A + Stride;
                    *Ix++ = A; *Ix++ = B; *Ix++ = A + 1;
                    *Ix++ = A + 1; *Ix++ = B; *Ix++ = B + 1;
                }
            }
        }
    }

    namespace Fracture
    {
        // Each vein replaces part of the stone triangle itself. It can be
        // followed up the bevel, including in the floor's reflected view.
        inline void Inlay(FDeck& Deck, const FBrush& Rock, const FBrush& Leaf,
                          const V& A, const V& B, const V& C, float AtA, float AtB)
        {
            const V D = Along(A, C, AtA), E = Along(B, C, AtB);
            Deck.Patch(Leaf, A, B, E, D);
            Deck.Tri(Rock, D, E, C);
        }

        inline FBrush Face(bool PurpleStone, int32 Seed, float See, bool Fresh = false)
        {
            constexpr Tint Imperial[] = {0x9a506a, 0x814463, 0xa75970, 0x753c57, 0x945574, 0x904b68};
            constexpr Tint Ochre[] = {0xc19c72, 0xb98c6d, 0xb18d75, 0x986752, 0xc39675, 0xb57e64};
            const Tint C = Fresh ? (PurpleStone ? 0xdc91a0 : 0xf0ceb0) :
                (PurpleStone ? Imperial : Ochre)[Seed % 6];
            const int32 Tile = Vein + (Seed & 3);
            return See >= .74f ? Lit(C, Fresh ? .09f : .17f, Fresh ? .23f : .16f, Tile) :
                Glass(C, .135f + .62f * See, .85f, Tile);
        }
    }

    void FShow::Erupt(const FSign& S)
    {
        using namespace Fracture;
        const float T = Sat(S.Age / S.Life), L = 1.f - T;
        const V G = Ground(S.P, .2f), F = S.Facing, U = Side(F);
        const float Seed = float(.017 * G.X + .021 * G.Y);
        const bool Imperial = S.Colour == Gold;
        const Tint Ore = Imperial ? Gold : 0xf09a55;
        const int32 Count = Density < .7f ? 4 : 6;
        V Last = G - F * 200;
        for (int32 I = 0; I < Count; ++I)
        {
            const float Phase = Seed + I * Turn, Ahead = (I + .5f) / Count;
            const V Q = G + F * (400 * Ahead - 200) + U * (.31f * S.Radius * Sin(Phase * 2.1f));
            Beam(Glass(Coal, .76f * L), Last, Q, 13, 9, 1, 1, true);
            Beam(Hot(S.Colour, 2.81f * L, Foil), Last, Q, 8, 5, 1, 1, true);
            Last = Q;
            const float See = ClearView(Q, 25);
            const float Rise = Sin(UE_PI * Sat((T - Ahead * .14f) / .86f));
            const float H = (41.f + Sq(Cos(Phase * 3.2f)) * 103.f) * (.26f + .74f * See) * Rise;
            if (H < 1.f) continue;
            const float W = (16.f + 9.5f * Sq(Sin(Phase))) * Rise;
            const int32 N = Density < .7f || See < .74f ? 5 : 7;
            const int32 Key = I * 37 + int32(991 * Frac(.274f * Phase));
            const V Lean = F * (H * (.116 + .077 * Sin(Phase * 4.1f))) + U * (W * .82f * Sin(Phase));
            const V Foot = Ground(Q, -2.2f);
            const FBrush Leaf = See >= .74f ? Lit(Ore, .69f, (.4f + 1.22f * L) * (.32f + .68f * Flash)) :
                Glass(Ore, .13f + .54f * See, .96f);
            Sheet(Glass(Coal, .48f * Rise, .39f, Shadow), Q, 1.62f * W);
            V Skirt[7], Fault[7], Crest[7];
            for (int32 J = 0; J < N; ++J)
            {
                const float A = Tau * J / N + .41f * Phase;
                const V Arc = U * Sin(A) + F * (1.18f * Cos(A));
                const float Chip = Cos(Phase + J * 4.51f);
                Skirt[J] = Foot + Arc * (W * (.98f + .17f * Chip));
                Fault[J] = Q + Arc * (W * (.77f - .11f * Chip)) + Lean * .48 +
                    Up * (H * (.48f + .125f * Sin(2.41f * J + Phase)));
                Crest[J] = Q + Arc * (W * (.47f + .105f * Chip)) + Lean +
                    Up * (H * (.842f + .117f * Cos(A + Phase) + .041f * Chip));
            }
            // Two broken planes either side of a canted fracture. Raised
            // shards finish on a chipped shelf with a sharp, exposed core.
            const V Peak = Q + Lean + Up * (.962f * H) + U * (.143f * W);
            for (int32 J = 0; J < N; ++J)
            {
                const int32 K = (J + 1) % N, Tone = Key + J * 7;
                const V& A = Skirt[J]; const V& B = Skirt[K];
                const V& C = Fault[K]; const V& D = Fault[J];
                const V& E = Crest[K]; const V& Hinge = Crest[J];
                const FBrush Base = Face(Imperial, Tone, See);
                const FBrush Edge = Face(Imperial, Tone + 2, See);
                Tri(Base, A, D, C);
                if (J % 3 == 1)
                {
                    Inlay(*this, Base, Leaf, A, C, B, .174f, .066f);
                    Inlay(*this, Edge, Leaf, C, Hinge, E, .102f, .056f);
                }
                else
                {
                    Tri(Base, A, C, B);
                    Tri(Edge, C, Hinge, E);
                }
                Tri(Face(Imperial, Tone + 1, See), D, Hinge, C);
                Tri(Face(Imperial, Tone + 3, See, J % 2 != 0), Hinge, Peak, E);
            }
            // A shorter sliver sheared away at the foot breaks up the
            // silhouette. Keep the player's sight line clear in a crowded row.
            if (N > 5)
            {
                const V Axis = Rotate(U, F, .71f * Sin(Phase)) * (I % 2 ? -1 : 1);
                const V Cross = Side(Axis);
                const V Stem = Foot + Axis * (.77f * W);
                const V Top = Q + Axis * (1.44f * W) + Lean * .27 + Up * (H * (.32f + .17f * Sq(Cos(Phase))));
                const V Tip = Top + Up * (.12f * H);
                const V A = Axis * (.59f * W), B = Cross * (.44f * W);
                V Bottom[] = {Stem + A, Stem + B, Stem - A, Stem - B};
                V Rim[] = {Top + A * .51, Top + B * .67, Top - A * .4 + Up * (H * .1), Top - B * .6};
                for (int32 J = 0; J < 4; ++J)
                {
                    const int32 K = (J + 1) % 4;
                    Patch(Face(Imperial, Key + J, See), Bottom[J], Rim[J], Rim[K], Bottom[K]);
                    Tri(Face(Imperial, Key + J + 3, See, true), Rim[J], Tip, Rim[K]);
                }
            }
        }
        Beam(Hot(S.Colour, 2.81f * L, Foil), Last, G + F * 200, 6, 5, 1, 1, true);
    }

    namespace Fracture
    {
        // Clip the camera-to-shoulder ray against the actual height of the
        // falling stone, then measure horizontal clearance to its closest
        // surviving segment. A remote player's cover stays opaque here.
        inline float Sightline(const FShow& FX, const V& Base, float R, const V& Target, float Padding)
        {
            const V Ray = Target - FX.Camera;
            const double Bottom = Base.Z - 35, Top = Base.Z + 397;
            double First = 0, Last = 1;
            if (FMath::Abs(Ray.Z) < .001)
            {
                if (FX.Camera.Z < Bottom || FX.Camera.Z > Top) return 1;
            }
            else
            {
                const double A = (Bottom - FX.Camera.Z) / Ray.Z;
                const double B = (Top - FX.Camera.Z) / Ray.Z;
                First = FMath::Max(0., FMath::Min(A, B));
                Last = FMath::Min(1., FMath::Max(A, B));
                if (First > Last) return 1;
            }
            const V ToStone = Flat(Base - FX.Camera, 0), FlatRay = Flat(Ray, 0);
            const double Span = FMath::Max(1., FlatRay.SizeSquared());
            const double AlongRay = V::DotProduct(ToStone, FlatRay) / Span;
            const double T = FMath::Clamp(AlongRay, First, Last);
            const float Gap = float((ToStone - FlatRay * T).Size()) - R;
            const float Shoulder = 12 + float(T) * Padding;
            const float Edge = Ease(Sat((Gap - Shoulder) / 65.f));
            // Restore a pillar beyond the fighter, even if its foot touches
            // the player's collision capsule. Retain near-clip clearance.
            const float Beyond = Ease(Sat(float((AlongRay - 1) * FMath::Sqrt(Span)) / FMath::Max(R, 1.f)));
            return FMath::Max(Edge, Beyond);
        }

        inline float ColumnSight(const FShow& FX, const V& Base, float R)
        {
            const auto* Focus = FX.Frame.Local();
            if (!Focus || Focus->Out || Focus->RungOut) return FX.ClearView(Base, R);
            const V Shoulder = FX.Socket(Focus->Id, TEXT("chest"), Focus->World(1.31f));
            const float Player = Sightline(FX, Base, R, Shoulder, FMath::Clamp(Focus->Radius * 95.f, 25.f, 52.f));
            const auto* Lock = FX.Frame.LockId ? FX.Frame.Find(FX.Frame.LockId) : nullptr;
            if (Player < .001f || !Lock || !Lock->Live() || Lock->IsHero()) return Player;
            // The off-centre view can put the shoulder beside a clear
            // pillar whose middle still eclipses the locked opponent.
            // Preserve the footprint and trim the intervening faces only.
            const V Target = FX.Socket(Lock->Id, TEXT("chest"), Lock->World(.64f * Lock->Height));
            return FMath::Min(Player, Sightline(FX, Base, R, Target, FMath::Clamp(Lock->Radius * 86.f, 24.f, 52.f)));
        }
    }

    void FShow::Column(const V& P, float R, float Drop, float Fade, int32 Seed)
    {
        using namespace Fracture;
        // The first four courses follow the original collision footprint.
        const V Base = P + Up * (Drop - 3.f - (1 - Fade) * 370);
        const float Visibility = ColumnSight(*this, Base, R);
        const bool Opaque = Visibility >= .999f;
        // Fracture::Face chooses solid or translucent geometry at .74.
        // Keep the same silhouette and veins for the whole crossfade.
        const float See = Opaque ? 1.f : 0.f;
        const int32 At = Packet.Batches[Veil].Vertices.Num();
        const bool FineStone = Density >= .7f;
        const int32 Sides = FineStone ? 16 : 10, Tiers = FineStone ? 5 : 3;
        const float Phase = Seed * .284f + float(P.X * .00517 + P.Y * .0097);
        const int32 Salt = int32(1237.f * Frac(Phase));
        const FBrush Brass = Opaque ? Lit(0xffbe53, .72f, .34f, Metal) : Glass(Honey, .17f + .68f * See);
        const FBrush Foot = Opaque ? Lit(0x562d44, .17f, .13f, Stone) : Glass(0x562d44, .18f + .58f * See);
        const FBrush Crust = Face(true, Salt, See);
        const FBrush Leaf = Opaque ? Lit(Gold, .64f, Fade * (.76f + .23f * Sin(Time * 2.3f + Phase))) :
            Glass(Gold, .11f + .61f * See, .99f);
        const auto Course = [&](const FBrush& Ink, float Low, float High, float W0, float W1)
        {
            Rod(Ink, Base + Up * Low, Base + Up * High, R * W0, R * W1, Sides);
        };
        Course(Foot, 0, 11, 1, 1);
        Course(Crust, 11, 17, 1, .956f);
        Course(Brass, 17, 21, .956f, .922f);
        Course(Crust, 21, 38, .922f, .803f);
        Course(Foot, 38, 42, .803f, .82f);
        Course(Brass, 42, 46, .82f, .77f);
        // Break the porphyry on a staggered triangular mesh. Follow connected
        // edges through each course, with short secondary faults branching off.
        V Levels[2][16];
        for (int32 J = 0; J < Sides; ++J)
            Levels[0][J] = Base + TurnXY(Tau * J / Sides) * (R * .77f);
        constexpr int32 Walk[] = {0, 1, 1, 0, 1, 0, -1, 0};
        for (int32 K = 0; K < Tiers; ++K)
        {
            const float L = float(K + 1) / Tiers;
            V* A = Levels[K & 1];
            V* B = Levels[(K + 1) & 1];
            for (int32 J = 0; J < Sides; ++J)
            {
                const float Phi = Tau * J / Sides;
                const float Chip = Sin(J * 2.33f + 4.67f * K + Phase);
                const float Z = K == Tiers - 1 ?
                    301 + 30 * Cos(Phi + Phase) + 20 * Sin(Phi * 3.0f + Phase) + 12 * Chip :
                    46 + 217 * L + 11 * Chip + 6 * Cos(Phi * 2 + Phase * 2.9f);
                const float Width = .765f - .086f * L + .041f * Chip + .017f * Cos(Phase + Phi * 4);
                B[J] = Base + TurnXY(Phi + .077f * Chip) * (R * Width) + Up * Z;
            }
            for (int32 J = 0; J < Sides; ++J)
            {
                const int32 Next = (J + 1) % Sides;
                const V& L0 = A[J]; const V& L1 = A[Next];
                const V& H0 = B[J]; const V& H1 = B[Next];
                const int32 Tone = Salt + J * 13 + K * 17;
                const FBrush First = Face(true, Tone, See);
                const FBrush Second = Face(true, Tone + (Tone % 5 == 0 ? 1 : 0), See);
                int32 Cut = 2;
                for (int32 Path = 0; Path < 4; ++Path)
                {
                    const int32 Index = K + Salt + Path * 3;
                    const int32 Root = Path * (Sides / 4) + Sides + Salt % Sides;
                    const int32 Lower = Walk[Index & 7], Higher = Walk[(Index + 1) & 7];
                    if ((Root + FMath::Min(Lower, Higher)) % Sides == J) Cut = Higher - Lower;
                }
                const float Start = .056f + .055f * Sq(Sin(Tone * .887f));
                const float End = .045f + .036f * Sq(Cos(Tone * 1.39f));
                if (Cut == -1)
                {
                    Inlay(*this, First, Leaf, H0, L1, L0, End, Start);
                    Tri(Second, H0, H1, L1);
                }
                else
                {
                    if (Cut == 0) Inlay(*this, First, Leaf, L0, H0, H1, Start, End);
                    else if (Tone % 9 == 2) Inlay(*this, First, Leaf, H0, H1, L0, End * .74f, .009f);
                    else Tri(First, L0, H0, H1);
                    if (Cut == 1) Inlay(*this, Second, Leaf, L0, H1, L1, Start, End);
                    else Tri(Second, L0, H1, L1);
                }
            }
        }
        // A broken, bevelled annulus and a crushed stone centre close the rim.
        V* Rim = Levels[Tiers & 1];
        V Inner[16];
        const V Heart = Base + TurnXY(Phase) * (.093f * R) + Up * 256;
        for (int32 J = 0; J < Sides; ++J)
            Inner[J] = Along(Rim[J], Heart, .19f + .078f * Cos(J * 2.23f)) - Up * (6 + 5 * Sin(Phase + J));
        for (int32 J = 0; J < Sides; ++J)
        {
            const int32 K = (J + 1) % Sides;
            const FBrush Edge = Face(true, Salt + J, See, J % 3 != 0);
            Tri(Edge, Rim[J], Inner[J], Inner[K]);
            Tri(Edge, Rim[J], Inner[K], Rim[K]);
            Tri(Face(true, Salt + J * 7, See), Inner[J], Heart, Inner[K]);
            if (Drop > 0) Tri(Foot, Base + TurnXY(Tau * J / Sides) * R,
                               Base + TurnXY(Tau * K / Sides) * R, Base);
        }
        if (!Opaque)
        {
            auto& Vertices = Packet.Batches[Veil].Vertices;
            for (int32 I = At; I < Vertices.Num(); ++I)
            {
                // Multiple surfaces overlap. Limit the through-body opacity
                // while retaining a visible plinth and its collision ring.
                const float Height = Vertices[I].Position.Z - float(Base.Z);
                const float Footprint = Sat((48.f - Height) / 32.f);
                // A sight ray crosses multiple near and far faces. Leave
                // the gold fractures legible without tinting the figure.
                const auto& TintRGB = Vertices[I].Color;
                const bool Seam = TintRGB.R > 2 * int32(TintRGB.B);
                const float Ghost = (Seam ? .025f : .008f) + .22f * Footprint;
                Vertices[I].TextureCoordinate[1].Y = Ghost + (1 - Ghost) * Visibility;
            }
        }
        if (Drop < 5)
        {
            Sheet(Glass(0x240e18, .68f * Fade, .4f, Shadow), P, 1.83f * R);
            Circle(Hot(Gold, .6f * Fade, Stroke), P, R + 3, 7);
        }
    }
}
