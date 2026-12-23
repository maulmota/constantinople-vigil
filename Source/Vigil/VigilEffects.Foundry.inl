namespace VigilFX
{
    // Read the moving plane of the bell from the three points authored on
    // the casting. The lip pitches and banks independently of the feet.
    struct FFoundryRim
    {
        V Center, Front, Across, Normal;
        float Radius;

        FFoundryRim(const FShow& FX, const FVigilBody& Body)
        {
            const V F = Direction(Body.Yaw), U = Side(F);
            Center = FX.Socket(Body.Id, TEXT("rim"), Body.World(1.30f));
            const V A = FX.Socket(Body.Id, TEXT("rimFront"), Center + F * 110) - Center;
            const V B = FX.Socket(Body.Id, TEXT("rimRight"), Center + U * 110) - Center;
            Front = Unit(A, F);
            Normal = Unit(V::CrossProduct(Front, B), Up);
            Across = Unit(V::CrossProduct(Normal, Front), U);
            Radius = FMath::Clamp(float(.5 * (A.Size() + B.Size())), 90.f, 132.f);
        }
        V DirectionAt(float Angle) const { return Rotate(Front, Across, Angle); }
        V At(float Angle, float Lift = 0, float Outset = 0) const
        {
            return Center + DirectionAt(Angle) * (Radius + Outset) + Normal * Lift;
        }
    };

    void FShow::FoundryBody(const FVigilBody& B, int32 Age)
    {
        const FName Move = B.Action;
        const auto* Track = State.Trails.Find(B.Id);
        if (Move == TEXT("staggered") || (Track && Time < Track->MutedUntil)) return;
        const int32 Offset = Age - B.Windup;
        const bool Open = Move == TEXT("foundry_echo") && Offset < 0;
        const bool Toll = Move == TEXT("foundry_toll") || Move == TEXT("foundry_echo");
        const bool Swing = Move == TEXT("foundry_sweep");
        const bool Fall = Move == TEXT("foundry_crush");
        const float Wind = Sat(Age / float(FMath::Max(1, B.Windup)));
        const FFoundryRim Rim(*this, B);
        const V Crack = Socket(B.Id, TEXT("crack"), Rim.At(-.47f));
        const V Furnace = Socket(B.Id, TEXT("furnace"), Rim.Center + Rim.Normal * 45);
        const V Clapper = Socket(B.Id, TEXT("clapper"), Rim.Center - Rim.Normal * 31);
        const float CoalHeat = .72f + .18f * Sin(Time * 4.71f) + .1f * Sin(Time * 9.32f);
        Shine(Furnace, 113, Fire, CoalHeat * .76f);
        Shine(Crack, 31, Fire, CoalHeat * .79f);
        Lamp(Furnace - Rim.Normal * 28, Fire, 2.3f * CoalHeat, 241);
        if (Chance(7)) Emit(EFragment::Spark, Crack, Up * 127 + Rim.Front * 38, Fire, 1.4f, .46f, 143);
        if (Move == TEXT("spawn"))
        {
            const float Angle = Time * 8.13f + Rand() * Tau;
            const V Vent = Rim.At(Angle, -6);
            const V D = Rim.DirectionAt(Angle);
            if (Chance(33))
                Emit(EFragment::Mist, Vent, Up * Between(69, 131) + D * 34, 0x39231d, Between(31, 67), .98f, 29);
            if (Chance(69)) Emit(EFragment::Spark, Vent, Up * Between(121, 245) + D * 101, Honey, 1.7f, .74f, 244);
            return;
        }

        if (Open)
        {
            // A continuous white-hot casting on the moving bronze lip.
            // The dark oxidised underside preserves its silhouette against
            // ivory walls. The whole band contracts until the return toll.
            const int32 Rows = Density < .69f ? 40 : 64;
            const float Half = 5.7f + 4.7f * (1 - Wind);
            const float Strength = 1.71f + .94f * Wind;
            const auto Band = [&](const FBrush& Brush, float Height, float Outset)
            {
                V Top = Rim.At(0, Height, Outset), Bottom = Rim.At(0, -Height, Outset + .91f);
                for (int32 I = 1; I <= Rows; ++I)
                {
                    const float Phi = Tau * I / Rows;
                    const V Next = Rim.At(Phi, Height, Outset);
                    const V Base = Rim.At(Phi, -Height, Outset + .91f);
                    Patch(Brush, Top, Next, Base, Bottom);
                    Top = Next; Bottom = Base;
                }
            };
            Band(Glass(0x251008, .96f, .31f), Half + 3.5f, 5);
            Band(Glass(0xff9324, 1.f, 1.66f), Half, 5.3f);
            Band(Hot(Honey, Strength, Stroke), Half * 2.8f, 5.6f);
            Band(Hot(Pearl, 2.36f + .82f * Wind, Stroke), Half * 1.19f, 5.9f);
            if (Chance(24))
            {
                const float Phi = Rand() * Tau;
                Emit(EFragment::Spark, Rim.At(Phi, Half, 7), Rim.Normal * 82 + Rim.DirectionAt(Phi) * 24,
                     Honey, 1.4f, .32f, 106);
            }
            Lamp(Rim.Center + Rim.Front * 105, Honey, 3.14f + 1.31f * Wind, 187);
            Shine(Clapper, 34, Gold, Wind * 1.14f);
        }
        if (!Toll && !Fall && !Swing) return;
        const V Head = Socket(B.Id, TEXT("mallet_head"), Rim.At(.98f, 46, 36));
        const V Edge = Socket(B.Id, TEXT("strike"), Head);
        if (Offset < 0)
        {
            const Tint Colour = Fall ? Danger : Open ? Milk : Gold;
            Beam(Hot(Colour, 1.29f * Wind, Foil), Head, Edge, 9, 4);
            Shine(Edge, 21 + 31 * Wind, Colour, Wind * .82f);
            if (Chance(19 * Wind)) Emit(EFragment::Spark, Edge, Up * 87, Colour, 1.03f, .31f, 122);
        }
        else if (Offset < B.Active)
        {
            const float T = Offset / float(FMath::Max(1, B.Active));
            if (Toll)
            {
                Circle(Hot(Milk, 2.71f * (1 - T), Stroke), Rim.Center, Rim.Radius + 5, 13, 0, Tau,
                       Rim.Front, Rim.Across, 0, 48);
                Shine(Clapper, 77, Honey, 1.27f * (1 - T));
            }
            else if (Swing)
            {
                Shine(Edge, 43, Honey, 1.09f);
                Beam(Hot(Gold, 1.14f, Ribbon), Head, Edge, 28, 14);
                if (Chance(43)) Emit(EFragment::Spark, Edge, Rim.Front * 83 + Up * 31, Honey, 1.45f, .37f, 398);
            }
        }
    }

    void FShow::FoundryEvent(const FVigilEvent& E, const FVigilBody& B)
    {
        const FFoundryRim Rim(*this, B);
        auto& Track = State.Trails.FindOrAdd(B.Id);
        if (E.Type == TEXT("bellSilenced"))
        {
            Track.MutedUntil = Time + .53f;
            Track.Blade.Reset();
            Warnings.RemoveAll([&B](const FThreat& W){ return W.By == B.Id && W.Move == TEXT("foundry_echo"); });
            State.Signs.RemoveAll([&B](const FSign& S)
            {
                return S.By == B.Id && (S.Kind == ESign::Toll || S.Kind == ESign::ReturnToll);
            });
            // Broken bronze falls in the last position of the molten band.
            // No afterglow or secondary sweep survives a successful interrupt.
            for (int32 I = 0; I < 28; ++I)
            {
                const float Phi = I * Tau / 28;
                const V D = Rim.DirectionAt(Phi);
                Emit(EFragment::Flake, Rim.At(Phi, Between(-9, 9), 8), D * Between(61, 142) + Up * Between(-85, 97),
                     I % 3 ? Copper : Honey, Between(2.2f, 4.5f), Between(.42f, .78f));
            }
            return;
        }
        if (E.Type == TEXT("bellOpen"))
        {
            Track.MutedUntil = -1;
            return; // The body owns the band, including for late network frames.
        }
        const bool Return = E.Move == TEXT("foundry_echo");
        const bool Fall = E.Move == TEXT("foundry_crush");
        const bool Swing = E.Move == TEXT("foundry_sweep");
        if (!Return && !Fall && !Swing && E.Move != TEXT("foundry_toll")) return;
        const V P = Ground(Vigil::World(E.X, E.Z)), F = Direction(E.Yaw);
        const V Contact = Socket(B.Id, TEXT("strike"), Fall ? P + F * 335 : Rim.At(1.0123f));
        const Tint C = Fall ? Fire : Return ? Milk : Honey;
        if (Swing)
        {
            Sparks(Contact, F, 16, .72f, C);
            return;
        }
        const V At = Fall ? Ground(Contact, 8) : Contact;
        Sparks(At, Up * .62f, Fall ? 54 : 31, Fall ? 1.15f : .78f, C);
        Flare(At + Up * 28, C, Fall ? 6.8f : 4.6f, .14f, 253);
        if (Fall) Spray(At, F * .51 + Up * .72, TEXT("marble"), 1.21f);
        Cue(Fall ? ESign::BellCrush : Return ? ESign::ReturnToll : ESign::Toll, P, F, C, Fall ? 900 : 1500,
            Fall ? .39f : Return ? .36f : .20f, B.Id, Fall ? 180.f : 120.f);
    }

    void FShow::FoundryWave(const FSign& S)
    {
        const bool Fall = S.Kind == ESign::BellCrush;
        const int32 Rays = Fall ? 0 : 1;
        const float Phase = Sat(S.Age / S.Life), Life = 1 - Phase;
        const V P = Ground(S.P, 1.1f);
        for (int32 J = -Rays; J <= Rays; ++J)
        {
            const V F = Rotate(S.Facing, Side(S.Facing), FMath::DegreesToRadians(42.f * J));
            const V U = Side(F);
            const float Dist = Sight(P, S.Radius, F);
            if (Dist < 15) continue;
            const float Start = Fall ? FMath::Min(Dist, 335.f) : 0;
            const float Front = FMath::Lerp(Start, Dist, Out(Phase * 1.27f));
            const float Step = FMath::Max(1.f, S.Span * .5f);
            for (int32 Edge : {-1, 1})
            {
                const V A = P + U * (Edge * (Step - 4));
                const V End = A + F * Sight(A, Dist, F);
                Beam(Hot(S.Colour, 2.38f * Life, Foil), A, End, 11, 6, 1, 1, true);
            }
            for (float D = 8; D < Dist; D += Step)
            {
                const float Crest = Sat(1.f - FMath::Abs(D - Front) / (Step * 2));
                const V Center = P + F * D + Up * ((Fall ? 37 : 19) * Crest * Life);
                const V Half = U * (Step * (.44f + .45f * Crest));
                Beam(Hot(S.Colour, (1.1f + Crest) * Life, Foil), Center - Half, Center + Half, 7 + Crest * 12);
            }
            const V Q = P + F * Front;
            const V Width = U * Step;
            Beam(Hot(Milk, 2.7f * Life, Stroke), Q - Width, Q + Width, 19, 19, 1, 1, true);
            Lamp(Q + Up * 43, S.Colour, (Fall ? 3.71f : 2.17f) * Life * Flash, Fall ? 233 : 154);
        }
    }
}
