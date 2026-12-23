    {
        // The camera can be low, submerged in a sweep or close enough to
        // see the shield's boss. Test the drawn layers themselves.
        FVigilFrame Trial;
        Trial.Tick = 87; Trial.Phase = TEXT("wave");
        Trial.LocalId = 8; Trial.Camera = V(-363, 0, 227);
        Trial.View = (-Trial.Camera).Rotation();
        auto& Guard = Trial.Bodies.AddDefaulted_GetRef();
        Guard.Kind = TEXT("martim"); Guard.Id = Trial.LocalId;
        FPacket Drawing;
        FState Cache;
        const auto HasDye = [&](ELayer Layer, Tint Pigment)
        {
            const auto Expected = Hot(Pigment, 1).Colour;
            for (const auto& Point : Drawing.Batches[Layer].Vertices)
                if (Point.Color.R == Expected.R && Point.Color.G == Expected.G && Point.Color.B == Expected.B)
                    return true;
            return false;
        };
        for (int32 Quality : {0, 3})
        {
            Trial.Quality = Quality;
            FShow Room(Drawing, Cache, Trial, nullptr, Vigil::Dt, Quality ? 22.f : 0.f);
            FVigilWarning Sweep;
            Sweep.Shape = TEXT("arc"); Sweep.Angle = 178; Sweep.Radius = 5.8f;
            Sweep.Tick = 0; Sweep.Lands = 100; Sweep.Red = false;
            float OldStrength = 0;
            for (int32 Tick : {1, 40, 87, 100})
            {
                Drawing.Reset();
                Room.Warning(FThreat(Sweep, Room.Floor + .9f, Tick));
                float Peak = 0;
                for (const auto& Point : Drawing.Batches[Veil].Vertices)
                    if (V::Dist2D(V(Point.Position), V::ZeroVector) < .01 && Point.TextureCoordinate[1].Y < .45f)
                        Peak = FMath::Max(Peak, Point.TextureCoordinate[1].Y);
                if (Peak <= OldStrength || (Tick == 87 && Peak < .31f) || !Sound(Drawing))
                    return Fail(TEXT("Guardable sweep lost its rising ivory fill"));
                OldStrength = Peak;
            }
            Sweep.Shape = TEXT("line"); Sweep.Length = 12; Sweep.Width = 1.4f; Sweep.Z = -5;
            Drawing.Reset();
            Room.Warning(FThreat(Sweep, Room.Floor + .9f, 100));
            if (!Drawing.Batches[Glow].Vertices.IsEmpty() || !HasDye(Veil, Milk) || !Sound(Drawing))
                return Fail(TEXT("Flat guardable lane gained a luminous rail"));
            Sweep.Move = TEXT("burning_river"); Sweep.Red = true;
            FThreat River(Sweep, Room.Floor + .9f, 100);
            River.ActiveRiver = true;
            for (int32 Step : {0, 1, 2})
            {
                Guard.X = Step == 2 ? 5 : .5f * Step;
                Drawing.Reset();
                Room.Candidates.Reset();
                Room.Warning(River);
                if (!Sound(Drawing) || ((Step < 2) != Room.Candidates.ContainsByPredicate([](const FLux& Lamp)
                    { return Lamp.FighterOnly && Lamp.Bright > 3.f && Lamp.P.Z > 78; })))
                    return Fail(TEXT("Burning river did not light a nearby fighter or released light too late"));
            }
            Guard.X = 0;
            Drawing.Reset();
            Room.Candidates.Reset();
            Room.Jet(V::ZeroVector, East * 148 + Up * 114, East, 900, 40, .98f, .9f);
            if (!Room.Candidates.ContainsByPredicate([](const FLux& Lamp)
                { return Lamp.FighterOnly && Lamp.Bright > 4.f; }) || !Sound(Drawing))
                return Fail(TEXT("Wildfire lost its spill over the siphon grip"));

            for (const float Age : {0.f, .13f, .45f})
            {
                const V At = Up * 124;
                Drawing.Reset();
                Room.Sign(FSign{ESign::Perfect, At, East, Gold, 43, .53f, Guard.Id, Age});
                if (Drawing.Batches[Glow].Vertices.IsEmpty() || !Sound(Drawing))
                    return Fail(TEXT("Perfect guard rim did not render"));
                for (const auto& Point : Drawing.Batches[Glow].Vertices)
                    if (V::Dist(V(Point.Position), At - East * 8) < 48.9)
                        return Fail(TEXT("Perfect guard is cutting through the shield face"));
            }
            Drawing.Reset();
            Room.Sign(FSign{ESign::Spin, Up * 110, East, Milk, 290, .58f, Guard.Id, .21f});
            if (!HasDye(Glow, Lapis) || !HasDye(Glow, Pearl) || !Sound(Drawing))
                return Fail(TEXT("Silk Cut lost the lapis and pearl bands"));
            Drawing.Reset();
            Room.Sign(FSign{ESign::Harvest, V::ZeroVector, East, Gold, 550, .61f, Guard.Id, .29f});
            int32 Leaves = 0;
            for (const auto& Point : Drawing.Batches[Solid].Vertices)
                if (Point.Position.Z > Room.Floor + 46 && V::Dist2D(V(Point.Position), V::ZeroVector) > 535)
                    ++Leaves;
            if (!HasDye(Solid, Honey) || !HasDye(Solid, Pearl) || Leaves < 600 || !Sound(Drawing) ||
                Drawing.Batches[Glow].Vertices.Num() > 11200)
                return Fail(TEXT("Harvest leaves lost their paired edges, true reach or four-player budget"));

            Drawing.Reset();
            const V Page = Room.Ground(V::ZeroVector, .32f);
            PageRosette(Room, Page, East, 50, 1, Honey);
            const auto& Rays = Drawing.Batches[Veil].Vertices;
            const auto& Light = Drawing.Batches[Glow].Vertices;
            int32 Tips = 0;
            for (const auto& Point : Rays)
            {
                const double Length = V::Dist(V(Point.Position), Page);
                if (Length > 39.1 && Length < 50.1) ++Tips;
            }
            if (Light.IsEmpty() || Tips != 8 || !HasDye(Veil, Lapis) || !Sound(Drawing))
                return Fail(TEXT("Codex compass seal lost a ray or its enamel centre"));
            const float Normal = Light[0].TextureCoordinate[1].X;
            Drawing.Reset();
            Room.Warnings.Add(River);
            PageRosette(Room, Page, East, 50, 1, Honey);
            if (Light.IsEmpty() || Light[0].TextureCoordinate[1].X > .19f * Normal || !Sound(Drawing))
                return Fail(TEXT("Codex projection hides a hazard"));
            Room.Warnings.Reset();

            FVigilField Pitch;
            Pitch.Kind = TEXT("oil"); Pitch.Id = 95; Pitch.By = Guard.Id;
            Pitch.R = 2.6f; Pitch.Start = 15; Pitch.Until = 340;
            for (int32 LitAt : {0, 69})
            {
                Drawing.Reset();
                Pitch.Lit = LitAt;
                Room.Field(Pitch);
                if (!HasDye(Veil, 0x170e2f) || !HasDye(Glow, Honey) || HasDye(Glow, Danger) || !Sound(Drawing))
                    return Fail(TEXT("Friendly pitch lost its violet base or amber lip"));
            }
            for (FName Kind : {FName(TEXT("bronze_sentinel")), FName(TEXT("drowned_oarsman")), FName(TEXT("porphyry_empress"))})
            {
                FVigilBody Target;
                Target.Id = 26; Target.Kind = Kind; Target.Radius = .57f;
                Target.Act(75, TEXT("stagger"), 56);
                Drawing.Reset();
                Room.Stagger(Target, Up * 103, Up * 159, 12);
                const Tint Family = Kind == TEXT("drowned_oarsman") ? Moon : Kind == TEXT("porphyry_empress") ? Gold : Honey;
                if (!HasDye(Glow, Family) || !Sound(Drawing)) return Fail(TEXT("Stagger material did not match the struck foe"));
                for (const auto& Point : Drawing.Batches[Glow].Vertices)
                    if (Point.Position.Z > 162) return Fail(TEXT("Stagger marker intruded on the head"));
            }
        }
    }
