    {
        FVigilFrame Dock;
        Dock.LocalId = 4; Dock.Tick = 180; Dock.Phase = TEXT("wave");
        Dock.Camera = V(-425, 0, 211); Dock.View = (-Dock.Camera).Rotation();
        auto& Hero = Dock.Bodies.AddDefaulted_GetRef();
        Hero.Id = 4; Hero.Kind = TEXT("martim"); Hero.Radius = .43f;
        auto& Boss = Dock.Bodies.AddDefaulted_GetRef();
        Boss.Id = 8; Boss.Kind = TEXT("porphyry_empress"); Boss.Radius = .7f; Boss.Height = 3.1f;
        Boss.Z = 6; Boss.X = -4.82f;
        FPacket Paint;
        FState Pool;
        FShow Layer(Paint, Pool, Dock, nullptr, Vigil::Dt, 0);
        const V StoneBase(150, 270, 1.6);
        if (Fracture::ColumnSight(Layer, StoneBase, 78) < .999f)
            return Fail(TEXT("Ordinary cover faded without a local sight line"));
        Dock.LockId = Boss.Id;
        if (Fracture::ColumnSight(Layer, StoneBase, 78) > .01f)
            return Fail(TEXT("Column still eclipses locked opponent"));
        Boss.Hp = 0;
        if (Fracture::ColumnSight(Layer, StoneBase, 78) < .999f)
            return Fail(TEXT("Stale lock made enemy cover transparent"));
        Boss.Hp = 100; Boss.Kind = TEXT("sounder");
        for (int32 Tick : {121, 142, 166, 179})
        {
            Dock.Tick = Tick;
            for (const FName Hall : {FName(TEXT("gilded")), FName(TEXT("burning")), FName(TEXT("drowned"))})
            {
                Dock.State = Hall;
                const bool Deep = Hall == TEXT("drowned");
                FVigilWarning W;
                W.Move = TEXT("sounder_port"); W.Shape = TEXT("line"); W.By = Boss.Id;
                W.Tick = 106; W.Lands = 181; W.Width = 4.5f; W.Length = 14; W.Z = -7; W.X = -1.95f;
                Paint.Reset();
                FShow Page(Paint, Pool, Dock, nullptr, Vigil::Dt, Deep ? 22 : 0);
                const FThreat Lane(W, Page.Floor + .9f, Dock.Tick);
                Page.Warning(Lane);
                if (Paint.Batches[Veil].Vertices.IsEmpty() || !Sound(Paint))
                    return Fail(TEXT("Guardable lane lost a marking"));
                const auto& Mark = Paint.Batches[Veil].Vertices[0];
                if (Mark.Color.B <= Mark.Color.R || (!Deep && Mark.TextureCoordinate[1].Y < .43f))
                    return Fail(TEXT("Guardable lane inherited the bright wooden wash"));
                Paint.Reset();
                Page.Shoal(Lane);
                if (Paint.Batches[Glow].Vertices.IsEmpty() || !Sound(Paint))
                    return Fail(TEXT("Missing shoulder-view foam"));
                for (const auto& Sample : Paint.Batches[Glow].Vertices)
                    if (!Lane.Inside(V(Sample.Position), .01f))
                        return Fail(TEXT("Warning foam leaked into the open route"));
            }
        }
        Pool.Clear(); Paint.Reset();
        FVigilEvent E;
        E.Type = TEXT("hit"); E.By = Boss.Id; E.Target = 4; E.Move = TEXT("sounder_port");
        E.Weight = TEXT("light"); E.Damage = 13; E.Material = TEXT("flesh"); E.Dz = 1; E.Y = .72f;
        Layer.Event(E);
        const auto HasWater = [](const FSign& S) { return S.Kind == ESign::Breakwater; };
        const auto* Surge = Pool.Signs.FindByPredicate(HasWater);
        if (!Surge || Surge->By != 4) return Fail(TEXT("Sounder hit left no attached spray"));
        Layer.Sign(*Surge);
        if (!Sound(Paint) || Paint.Batches[Veil].Vertices.Num() < 48)
            return Fail(TEXT("Wave response missing at the waist"));
        Pool.Clear(); Paint.Reset();
        E.Weight = TEXT("perfect"); E.Damage = 0;
        Layer.Event(E);
        if (Pool.Signs.ContainsByPredicate(HasWater)) return Fail(TEXT("Perfect guard received a damaging spray"));
        Pool.Clear(); Paint.Reset();
        E = FVigilEvent(); E.Type = TEXT("loose"); E.Move = TEXT("pinning_roll");
        E.By = 4; E.Kind = TEXT("bolt"); E.Projectile = 6; E.Y = 1.21f; E.Dz = 1;
        Layer.Event(E);
        if (!Pool.Signs.IsEmpty() || !Pool.Flashes.IsEmpty()) return Fail(TEXT("Crossbow emitted a muzzle flash"));
        FVigilShot Bolt;
        Bolt.Kind = TEXT("bolt"); Bolt.Id = 6; Bolt.By = 4; Bolt.Vz = 27; Bolt.Y = E.Y;
        for (const float D : {.1f, 1.2f, 5.1f})
        {
            Bolt.Z = D; Paint.Reset();
            Layer.Travel(Bolt); Layer.Trails();
            if (!Sound(Paint) || Paint.Batches[Solid].Vertices.IsEmpty() || !Paint.Batches[Glow].Vertices.IsEmpty())
                return Fail(TEXT("Ordinary quarrel lost its shaft or retained a tracer"));
            for (const auto& Vtx : Paint.Batches[Veil].Vertices)
                if (Vtx.Position.X < D * 100 - 79) return Fail(TEXT("Crossbow draft reached the launcher"));
        }
        Pool.Clear(); Paint.Reset();
        FVigilBody Test;
        Test.Id = 4; Test.Kind = TEXT("martim"); Test.Build.WeaponSet = TEXT("mattock");
        Test.Act(0, TEXT("mattock_1"), 18, 9, 18);
        FTrack Edge;
        // Authored tip positions straddle the reversal between windup
        // and the 126 degree first cut, in local centimetres.
        const V Tips[] = {{68.44,154.82,124.61}, {73.33,156.71,116.56}, {79.59,155.92,111.26},
                          {119.12,129.05,108.4}, {149.63,91.80,105.61}};
        for (int32 I = 0; I < 5; ++I)
        {
            Layer.Time = (16 + I) * Vigil::Dt;
            Layer.Trace(Test, Edge, Up * 109, Tips[I], 16 + I);
        }
        if (Edge.Blade.Num() != 3 || !Edge.Blade[0].Tip.Equals(Tips[2], .01))
            return Fail(TEXT("Mattock trail followed the windup outside the cutting arc"));
        // At 240 Hz the heavy stroke covers 46 display intervals and a
        // glass arrow covers 33. Preserve duration and the exact parry
        // point even at 480 Hz without expanding either inline buffer.
        for (const int32 Rate : {60, 120, 240, 480})
        {
            Paint.Reset(); Pool.Clear();
            Test.Act(0, TEXT("heavy"), 12, 24, 18);
            FVigilShot Arrow;
            Arrow.Kind = TEXT("glass_arrow"); Arrow.Id = 72; Arrow.By = 4; Arrow.Y = 1.15f;
            auto& Cut = Pool.Trails.FindOrAdd(4);
            const V Grip(0, 0, 105);
            for (int32 I = 0; I <= Rate * 7 / 20; ++I)
            {
                Paint.Reset();
                Layer.Time = I / float(Rate);
                Cut.Last = Layer.Time;
                const float AlongArc = .25f - FMath::Abs(Layer.Time - .25f);
                const V Tip = Grip + TurnXY(AlongArc * 9.8f) * 192;
                Layer.Trace(Test, Cut, Grip, Tip, 12 + I * 60 / Rate);
                Arrow.Z = 23 * AlongArc;
                Arrow.Vz = Layer.Time < .25f ? 23.f : -23.f;
                Layer.Travel(Arrow); Layer.Trails();
                const auto& Tail = Pool.Flights.FindOrAdd(72).Path;
                if (Cut.Blade.IsEmpty() || Tail.IsEmpty() || Cut.Blade.Num() > 27 || Tail.Num() > 19 ||
                    !Cut.Blade.Last().Tip.Equals(Tip,.02) || !Tail.Last().Tip.Equals(Vigil::World(0,Arrow.Z,Arrow.Y),.02))
                    return Fail(TEXT("High-refresh endpoint or sample budget"));
                if (Layer.Time > .21f && (Layer.Time - Cut.Blade[0].Time < .192f || Layer.Time - Tail[0].Time < .136f))
                    return Fail(TEXT("Variable refresh shortened the stroke or shot"));
            }
            const auto Reversal = [](const FSample& P) { return P.Time == .25f; };
            if (!Cut.Blade.ContainsByPredicate(Reversal) || !Pool.Flights.FindOrAdd(72).Path.ContainsByPredicate(Reversal)
                || !Sound(Paint)) return Fail(TEXT("Parry lost its turning point"));
        }
    }
