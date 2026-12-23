namespace VigilFX
{
    // An occupied dial contributes one outer disc (even bit) and one
    // offset light (odd bit). A shadow on ANY plate overrides all lights.
    // Project all the circles into one plane and cut it at their extrema
    // and intersections. Between successive cuts their vertical order
    // cannot change. This avoids both transparency build-up and painting
    // dangerous marks into another player's refuge.
    struct FNoonMask
    {
        enum class EBand : uint8 { Empty, Light, Shade };
        struct FDisc
        {
            double X, Y, R;
            uint32 Bits;
        };
        struct FEdge
        {
            double Y;
            int32 Disc;
            int32 Side;
        };
        FDisc Discs[8]{};
        int32 Count = 0;
        V Origin = V::ZeroVector;
        const V XAxis = V(.8, .6, 0), YAxis = V(-.6, .8, 0);

        static EBand Band(uint32 Mask)
        {
            const uint32 Plates = Mask & 0x55u;
            return Plates == 0 ? EBand::Empty : (Plates & ~(Mask >> 1)) ? EBand::Shade : EBand::Light;
        }
        void Insert(const V& P, float Radius, uint32 Flag)
        {
            const double X = V::DotProduct(P - Origin, XAxis), Y = V::DotProduct(P - Origin, YAxis);
            for (int32 I = 0; I < Count; ++I)
            {
                auto& C = Discs[I];
                if (C.R == Radius && FMath::Abs(X - C.X) < .0001 && FMath::Abs(Y - C.Y) < .0001)
                {
                    C.Bits |= Flag;
                    return;
                }
            }
            Discs[Count++] = {X, Y, Radius, Flag};
        }
        explicit FNoonMask(const VigilNoon::FLayout& Layout)
        {
            if (Layout.Count) Origin = Layout.Dials[0].D;
            for (int32 I = 0; I < Layout.Count; ++I)
            {
                const auto& Dial = Layout.Dials[I];
                Insert(Dial.D, 100 * VigilHour::DialRadius, 1u << (2 * I));
                Insert(Dial.Lamp, 100 * VigilHour::LightRadius, 2u << (2 * I));
            }
        }
        V At(double X, double Y) const { return Origin + XAxis * X + YAxis * Y; }
        EBand Region(const V& P) const
        {
            const double X = V::DotProduct(P - Origin, XAxis), Y = V::DotProduct(P - Origin, YAxis);
            uint32 Mask = 0;
            for (int32 I = 0; I < Count; ++I)
            {
                const auto& C = Discs[I];
                const double D = (X - C.X) * (X - C.X) + (Y - C.Y) * (Y - C.Y);
                const bool In = (C.Bits & 0x55u) ? D <= C.R * C.R : D < C.R * C.R;
                if (In) Mask |= C.Bits;
            }
            return Band(Mask);
        }
        double Half(const FDisc& C, double X) const
        {
            return FMath::Sqrt(FMath::Max(0., C.R * C.R - (X - C.X) * (X - C.X)));
        }
        V Point(double X, const FEdge& Edge) const
        {
            const auto& C = Discs[Edge.Disc];
            return At(X, C.Y + Edge.Side * Half(C, X));
        }
        int32 Edges(double X, FEdge* Out) const
        {
            int32 N = 0;
            for (int32 I = 0; I < Count; ++I)
            {
                const auto& C = Discs[I];
                if (FMath::Abs(C.X - X) >= C.R) continue;
                const double H = Half(C, X);
                for (int32 Sign : {-1, 1})
                {
                    const double Y = C.Y + Sign * H;
                    int32 K = N++;
                    while (K && Out[K - 1].Y > Y) { Out[K] = Out[K - 1]; --K; }
                    Out[K] = {Y, I, Sign};
                }
            }
            return N;
        }
        template<typename FVisit>
        void Intervals(double X, FVisit&& Visit) const
        {
            FEdge Crossings[16]{};
            const int32 N = Edges(X, Crossings);
            uint32 Bits = 0;
            int32 Start = 0;
            for (int32 I = 0; I < N; ++I)
            {
                const EBand Before = Band(Bits);
                Bits ^= Discs[Crossings[I].Disc].Bits;
                const EBand After = Band(Bits);
                if (After == Before) continue;
                if (Before != EBand::Empty && Crossings[I].Y - Crossings[Start].Y > .0001)
                    Visit(Before, Crossings[Start], Crossings[I]);
                Start = I;
            }
        }
        template<typename FVisit>
        void Cells(FVisit&& Visit) const
        {
            // Uniform angle spacing limits maximum chord error to 3.2 mm.
            // Each pair contributes at most two additional critical cuts.
            TArray<double, TInlineAllocator<320>> Cuts;
            for (int32 I = 0; I < Count; ++I)
            {
                const auto& A = Discs[I];
                for (int32 K = 0; K <= 32; ++K)
                    Cuts.Add(A.X + A.R * Cos(UE_PI * K / 32.f));
                for (int32 J = 0; J < I; ++J)
                {
                    const auto& B = Discs[J];
                    const double X = B.X - A.X, Y = B.Y - A.Y, D = X * X + Y * Y;
                    if (D < 1.e-10 || D > (A.R + B.R) * (A.R + B.R) ||
                        D < (A.R - B.R) * (A.R - B.R)) continue;
                    const double T = .5 * (1 + (A.R * A.R - B.R * B.R) / D);
                    const double Offset = Y * FMath::Sqrt(FMath::Max(0., A.R * A.R / D - T * T));
                    Cuts.Add(A.X + X * T - Offset);
                    Cuts.Add(A.X + X * T + Offset);
                }
            }
            Cuts.Sort([](double A, double B) { return A < B; });
            for (int32 I = 1; I < Cuts.Num(); ++I)
            {
                const double X0 = Cuts[I - 1], X1 = Cuts[I];
                if (X1 - X0 < .0001) continue;
                Intervals((X0 + X1) * .5, [&](EBand Fill, const FEdge& A, const FEdge& B)
                {
                    Visit(Fill, Point(X0, A), Point(X1, A), Point(X1, B), Point(X0, B));
                });
            }
        }

        // Split each circle at every genuine intersection as well as its
        // normal arc samples. The exposed edge changes only at a split.
        template<typename FVisit>
        void Boundary(FVisit&& Visit) const
        {
            for (int32 I = 0; I < Count; ++I)
            {
                const auto& C = Discs[I];
                TArray<float, TInlineAllocator<80>> Angles;
                for (int32 J = 0; J <= 64; ++J) Angles.Add(J * Tau / 64);
                for (int32 J = 0; J < Count; ++J)
                {
                    if (J == I) continue;
                    const auto& B = Discs[J];
                    const double DX = B.X - C.X, DY = B.Y - C.Y, D = DX * DX + DY * DY;
                    if (D < 1.e-10 || D >= (C.R + B.R) * (C.R + B.R) ||
                        D <= (C.R - B.R) * (C.R - B.R)) continue;
                    const double T = .5 * (1 + (C.R * C.R - B.R * B.R) / D);
                    const double L = FMath::Sqrt(FMath::Max(0., C.R * C.R / D - T * T));
                    for (int32 Sign : {-1, 1})
                    {
                        const float A = FMath::Atan2(float(DY * T + DX * L * Sign), float(DX * T - DY * L * Sign));
                        Angles.Add(A < 0 ? A + Tau : A);
                    }
                }
                Angles.Sort([](float A, float B) { return A < B; });
                const V Centre = At(C.X, C.Y);
                for (int32 J = 1; J < Angles.Num(); ++J)
                {
                    const float A = Angles[J - 1], B = Angles[J];
                    if (B - A < .00001f) continue;
                    const double X = C.X + C.R * Cos(.5f * (A + B));
                    const double Y = C.Y + C.R * Sin(.5f * (A + B));
                    uint32 Bits = 0;
                    for (int32 K = 0; K < Count; ++K)
                    {
                        if (K == I) continue;
                        const auto& Other = Discs[K];
                        const double DX = Other.X - X, DY = Other.Y - Y;
                        if (DX * DX + DY * DY < Other.R * Other.R) Bits |= Other.Bits;
                    }
                    const EBand In = Band(Bits | C.Bits), Outward = Band(Bits);
                    if (In != Outward)
                        Visit(Centre, float(C.R), Rotate(XAxis, YAxis, A), Rotate(XAxis, YAxis, B), In, Outward);
                }
            }
        }
    };
}
