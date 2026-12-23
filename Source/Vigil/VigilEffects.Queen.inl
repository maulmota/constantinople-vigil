namespace VigilFX
{
    // Her actual skeletal mesh is gilt in the planar capture. Catch small
    // highlights in the reflected metal and the wake at her feet, avoiding
    // a second silhouette. They also survive a low-resolution capture.
    void FShow::QueenReflection(const FVigilBody& B, const V& P, const V& G, const V& F)
    {
        if (B.Variant || Camera.Z <= G.Z + 1.) return;
        const bool Water = Frame.State == TEXT("drowned");
        const V Toward = Unit(Flat(Camera - P, 0), F);
        const V Span = Side(Toward);
        const V Breast = Socket(B.Id, TEXT("chest"), P + Up * 200);
        const V Face = Socket(B.Id, TEXT("head"), P + Up * 260);
        const V Hem = G + Up * 5.;
        // The optical plane is the physical surface. Project onto the
        // slightly raised paint layer along the same eye ray, or the crown
        // appears doubled in a shallow view of the planar reflection.
        const double Plane = Floor - 1.6;
        const double Above = Camera.Z - Plane;
        const double PaintLift = Floor + .34 - Plane;
        const float Bend = Water ? 2.6f : .68f;
        const float Gain = (Water ? 1.02f : .93f) * (Frame.Quality < 2 ? 1.07f : .65f);
        // The little horizontal refraction ripples deform the reflection,
        // never the physical warning or the location of the original.
        auto Mirror = [&](const V& Q) -> V
        {
            const double H = FMath::Max(0., Q.Z - Plane);
            const float A = float(H * .133) - Time * 2.6f;
            const float Distort = (Sin(A) + .41f * Sin(A * 2.31f + Time)) * Bend;
            const double T = (H + PaintLift) / (H + Above);
            return Ground(Q + (Camera - Q) * T, .34f) + Span * Distort;
        };
        const auto Glint = [&](const V& Anchor, float Half, float Weight, float Seed)
        {
            const V At = Mirror(Anchor);
            const float Pulse = .75f + .25f * Sin(Seed + Time * 3.57f);
            const float Light = Gain * Weight * Pulse * (WarningAt(At, Half * .5f) ? .31f : 1.f);
            const V L = Span * Half, W = Toward * (1.56f + 1.83f * Pulse);
            // A tapered streak with the crest exactly on the reflected
            // socket. Never create an edge outlining the body or tiara.
            Patch(Hot(0xffda77, .92f * Light, Stroke), At - L, At + W, At + L, At - W);
            Panel(Hot(Honey, .54f * Light, Halo), At, L * 1.61, W * 7.3);
        };
        // The heavy velvet skirt touches the water. Leave glints visible
        // at both sides when the local fighter hides the central reflection.
        const V Centre = Mirror(Hem);
        const float Contact = (WarningAt(Centre, 39) ? .36f : 1.f) * Gain;
        Patch(Glass(0xf4aa46, .43f * Contact, .93f, Halo), Centre - Span * 67, Centre + Span * 67,
              Centre + Span * 49 + Toward * 41, Centre - Span * 49 + Toward * 41);
        for (int32 S : {-1, 1})
        {
            const V Arm = Side(F) * S;
            const V Hand = Socket(B.Id, S > 0 ? TEXT("handR") : TEXT("handL"), Breast + Arm * 89. - Up * 38.);
            Glint(Hand, 10, .93f, S * 1.73f);
            Glint(Along(Breast, Hand, .53f), 6, .57f, S * 2.71f);
            for (int32 I = 0; I < 6; ++I)
            {
                const float Drift = Frac(.54f * Time + .36f * I + S * .11f);
                const V At = Hem + Span * (S * (32 + 16 * Drift + 6 * Cos(2.46f * I + Time)))
                           + Up * (2 + 4.77 * I + 5 * Drift);
                Glint(At, 16.f + 8.f * Sin(I * Turn + S), 1.68f * Sin(Drift * UE_PI), I + 1.7f * S);
            }
        }
        for (int32 I = 0; I < 7; ++I)
        {
            const float K = .23f + I * .11f;
            const V At = Along(Hem, Breast, K) + Span * (Sin(I * Turn) * 14);
            Glint(At, 8 + 9 * Sq(Sin(I * 5.6f)), .45f, I * Turn);
        }
        Glint(Along(Breast, Face, .33f), 19, .71f, 1.38f);
        Glint(Face + Up * 50, 11, .96f, 3.9f);
        Lamp(G + Up * 58, Gold, 1.29f, 166);
    }
}
