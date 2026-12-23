    {
        // Supply a deliberately dirty final packet. Check both a normal
        // cut and an immediate skip, including a held result at second 5.
        FVigilFrame Shot;
        Shot.Phase = TEXT("over"); Shot.Tick = 192; Shot.Result = TEXT("won");
        Shot.Camera = Vigil::World(-3.48f, 10.45f, 1.35f);
        Shot.View = (Vigil::World(4, -14, 6) - Shot.Camera).Rotation();
        const FName Crew[] = {TEXT("alchemist"), TEXT("kandelaptes"), TEXT("melodos"), TEXT("alchemist")};
        const float X[] = {-5.15f, -3.51f, -1.88f, .12f};
        const float Z[] = {3.15f, 1.76f, .57f, -.99f};
        for (int32 I = 0; I < 4; ++I)
        {
            auto& Hero = Shot.Bodies.AddDefaulted_GetRef();
            Hero.Id = 8 + I; Hero.Kind = Crew[I]; Hero.X = X[I]; Hero.Z = Z[I];
            if (I == 0) Hero.Yaw = 1.80f;
            Hero.Act(100, TEXT("wildfire"), 30, 180, 6);
        }
        Shot.LocalId = 8;
        auto& Fallen = Shot.Bodies.AddDefaulted_GetRef();
        Fallen.Id = 12; Fallen.Kind = TEXT("martim"); Fallen.DownUntil = 504;
        auto& Foe = Shot.Bodies.AddDefaulted_GetRef();
        Foe.Id = 14; Foe.Kind = TEXT("porphyry_empress"); Foe.Z = 6;
        auto& Lane = Shot.Warnings.AddDefaulted_GetRef();
        Lane.Move = TEXT("burning_river"); Lane.Red = true; Lane.Tick = 148; Lane.Lands = 222;
        Lane.Width = 1.4f; Lane.Shape = TEXT("line"); Lane.Length = 32; Lane.Z = -16;
        auto& Pot = Shot.Shots.AddDefaulted_GetRef();
        Pot.Kind = TEXT("fire_pot"); Pot.Id = 61; Pot.By = 8; Pot.Y = .87f; Pot.Vz = 16;
        auto& E = Shot.Events.AddDefaulted_GetRef();
        E.Type = TEXT("impact"); E.Move = TEXT("hot_wine"); E.Radius = 3.5f; E.By = 8;
        FState Fx;
        FPacket Geometry;
        for (float Water : {0.f, 22.f})
            for (float Seconds : {5.f, -1.f, 0.f, 1.83f, 3.5f, 5.f, -1.f})
            {
                Shot.DawnSeconds = Seconds;
                Geometry.Reset();
                FShow Cut(Geometry, Fx, Shot, nullptr, Vigil::Dt, Water);
                Cut.Flare(East, Fire, 1.34f, .44f);
                Cut.Cue(ESign::Blast, East, South, Fire, 235, .75f);
                Cut.Draw();
                if (!Sound(Geometry)) return Fail(TEXT("Dawn mesh budget or reflection range"));
                const auto& Feet = Geometry.Batches[Veil];
                const bool Combat = !Geometry.Batches[Solid].Vertices.IsEmpty() ||
                                    !Geometry.Batches[Glow].Vertices.IsEmpty() ||
                                    !Fx.Signs.IsEmpty() || !Fx.Fragments.IsEmpty() || !Fx.Flashes.IsEmpty() ||
                                    !Cut.Candidates.IsEmpty();
                if (Seconds < 0)
                {
                    if (!Combat) return Fail(TEXT("Ordinary result lost its combat effects"));
                    continue;
                }
                if (Combat || Feet.Vertices.Num() != 16 || Feet.ReflectFrom != Feet.Indices.Num() ||
                    Feet.ReflectTo != Feet.ReflectFrom)
                    return Fail(TEXT("Dawn inherited combat effects or reflected a contact shadow"));
                for (int32 J = 0; J < 4; ++J)
                {
                    const V Centre = Along(V(Feet.Vertices[J * 4].Position), V(Feet.Vertices[J * 4 + 2].Position), .5f);
                    if (!Centre.Equals(Vigil::World(X[J], Z[J]) + Up * (Water + .43f), .015))
                        return Fail(TEXT("Dawn shadows moved away from the crew"));
                }
            }
    }
