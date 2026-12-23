namespace VigilFX
{
    // In the Burning nave two close, dark red coats can merge against the
    // molten inlay. Only make room around live groups in the fighting view.
    // The ordinary warm key, scorch marks and warning outlines are untouched.
    void FShow::PrepareMelee(bool Edge)
    {
        Melee.Reset();
        ShoulderLights.Reset();
        ReserveShoulder = false;
        if (Frame.State != TEXT("burning") || Frame.Phase != TEXT("wave") ||
            Frame.DawnSeconds >= 0 || Frame.VictorySeconds >= 0) return;
        const FVigilBody* Player = Frame.Local();
        if (!Player || !Player->IsHero() || !Player->Live()) return;
        const V Origin = Player->World();
        float Pair = 0, Total = 0;
        V Neighbours = V::ZeroVector;
        for (const auto& B : Frame.Bodies)
        {
            if (B.Id == Player->Id || !B.IsHero() || !B.Live()) continue;
            const V Foot = B.World();
            const float Near = Ease(Sat((315 - float(V::Dist2D(Foot, Origin))) / 140));
            if (Near < .001f) continue;
            Pair = FMath::Max(Pair, Near);
            Melee.Add(FNearFighter{Foot, Near});
            Total += Near;
            Neighbours += Foot * Near;
        }
        if (Pair <= 0) return;
        Melee.Add(FNearFighter{Origin, Pair});
        const float Gain = Pair * Ease(Sat((1260 - float(V::Dist2D(Origin, Camera))) / 431));
        if (Gain < .02f) return;
        // Keep warm light selection identical in a lights-only A/B.
        ReserveShoulder = Frame.Quality >= 1;
        if (!Edge) return;

        // Place one soft source behind the high shoulder, offset toward
        // the overlapping ally. Camera-relative placement catches only a
        // narrow rim of cloth and metal. Channel 1 excludes the floor,
        // marble and smoke. A weighted centre avoids switching targets
        // when two companions briefly exchange places.
        const V Other = Neighbours / Total;
        const V Into = Unit(Flat(Origin - Camera, 0), East);
        const V Across = Side(Into);
        const float Lateral = float(V::DotProduct(Other - Origin, Across));
        const float TurnTo = Lateral / FMath::Sqrt(Lateral * Lateral + 25 * 25);
        const float Depth = float(V::DotProduct(Other - Origin, Into));
        const float StepBack = Ease(Sat((Depth - 22) / 54)) * Ease(Sat((158 - Depth) / 49))
            * Ease(Sat((145 - FMath::Abs(Lateral)) / 69));
        const V Chest = Socket(Player->Id, TEXT("chest"), Origin + Up * 126);
        const V Key = Along(Origin + Up * 127, Chest, .48f) + Into * (70 + 39 * StepBack)
            + Across * (TurnTo * 46) + Up * 39;
        // When two heroes overlap in depth, one backlight can end up in
        // front of the other's face. Let it fall away at that crossing.
        const auto ClearFaces = [&](const V& At)
        {
            float Clear = 1;
            for (const FNearFighter& H : Melee)
            {
                const float Behind = float(V::DotProduct(At - H.Position, Into));
                if (Behind >= 48) continue;
                const float Gap = float(V::Dist2D(At, H.Position));
                const float Near = 1 - Ease(Sat((Gap - 46) / 70));
                const float Front = 1 - Ease(Sat((Behind + 6) / 54));
                Clear = FMath::Min(Clear, 1 - .94f * Near * Front * H.Weight);
            }
            return Clear;
        };
        constexpr Tint Skylight = 0xc4def1;
        ShoulderLights.Add(FLux{Key, Skylight, 1.68f * Gain * ClearFaces(Key), 149, 0, 0, true});
        if (Frame.Quality < 1) return;
        const V Fill = Other + Into * 59 - Across * (TurnTo * 32) + Up * 167;
        const float Clearance = Ease(Sat((float(V::Dist(Key, Fill)) - 52) / 66));
        if (Clearance > .025f)
            ShoulderLights.Add(FLux{Fill, Skylight, .81f * Gain * Clearance * ClearFaces(Fill), 139, 0, 0, true});
    }

    float FShow::MeleeAt(const V& Point) const
    {
        float Weight = 0;
        for (const FNearFighter& H : Melee)
        {
            const float D = float(V::DistSquared2D(Point, H.Position));
            if (D >= 266 * 266 || H.Weight <= Weight) continue;
            Weight = FMath::Max(Weight, H.Weight * Ease(Sat((266 - FMath::Sqrt(D)) / 90)));
        }
        return Weight;
    }

    float FShow::FireHeight(const V& Point, float Height, float Variation) const
    {
        const float Original = Height * ForegroundFire(Point);
        const float Limit = 47.f + 12.f * Sat(Variation);
        return Original - FMath::Max(0.f, Original - Limit) * MeleeAt(Point);
    }

    void FShow::SleeveFire(const V& Foot, V& Root, float& Height, float& Width, float& Opacity) const
    {
        const float Amount = MeleeAt(Root);
        if (!Amount) return;
        // Persistent burning is still visible on cloth and bronze. Move the
        // highest roots below the crossed arms and leave the lit shoulders
        // and the Keeper's eyes free of billboards.
        const double Natural = FMath::Max(0., Root.Z - Foot.Z);
        const double Hem = 23. + 23. * Sat(float(Natural) / 155.f);
        Root.Z -= FMath::Max(0., Natural - Hem) * Amount;
        Height -= FMath::Max(0.f, Height - 31.f) * Amount;
        Width *= 1 - .35f * Amount;
        Opacity *= 1 - .23f * Amount;
    }
}
