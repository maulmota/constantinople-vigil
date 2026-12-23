    {
        // A tessera is visible from either side while it tumbles. Test
        // winding and geometric closure across the split shading normals.
        FVigilFrame Vault;
        Vault.Tick = 317; Vault.Phase = TEXT("wave"); Vault.State = TEXT("drowned"); Vault.Flood = .14f;
        Vault.LocalId = 18; Vault.Camera = V(-400,61,198); Vault.View = (-Vault.Camera).Rotation();
        auto& Player = Vault.Bodies.AddDefaulted_GetRef();
        Player.Id = 18; Player.Kind = TEXT("martim");
        FState Ledger;
        FPacket Geometry;
        FShow Test(Geometry, Ledger, Vault, nullptr, Vigil::Dt, 22);
        const V Centre(413, 177, 89);
        for (int32 I = 0; I < 24; ++I)
        {
            Geometry.Reset();
            const float Spin = I * Turn;
            const V X = TurnXY(Spin);
            const V Y = Rotate(Up, Side(X), Spin * .57f);
            const V Z = V::CrossProduct(X, Y);
            Mosaic::Tile(Test, Centre, X * 4, Y * 4, Z * 4, 4, I / 24.f, 1);
            const auto& Mesh = Geometry.Batches[Solid];
            if (Mesh.Vertices.Num() != Mosaic::Vertices || Mesh.Indices.Num() != Mosaic::Indices ||
                !Sound(Geometry) || !Geometry.Batches[Veil].Vertices.IsEmpty() ||
                Geometry.Batches[Glow].Vertices.Num() > 8 || !Test.Candidates.IsEmpty())
                return Fail(TEXT("Tessera layer, topology or glint budget"));
            const auto Point = [&](int32 K) { return V(Mesh.Vertices[Mesh.Indices[K]].Position); };
            const auto End = [](int32 K) { return K % 3 == 2 ? K - 2 : K + 1; };
            for (int32 J = 0; J < Mosaic::Indices; ++J)
            {
                const V A = Point(J), B = Point(End(J)), C = Point(End(End(J)));
                if (V::DotProduct(V::CrossProduct(C - A, B - A), A - Centre) <= .0001)
                    return Fail(TEXT("Tessera has a reversed or collapsed bevel"));
                int32 Pairs = 0;
                for (int32 K = 0; K < Mosaic::Indices; ++K)
                    if (Point(K).Equals(B,.002) && Point(End(K)).Equals(A,.002)) ++Pairs;
                if (Pairs != 1) return Fail(TEXT("Tessera is open at a cut edge"));
            }
        }
        // Stack an entire late four-player queue, four Echo victories and
        // a local watch reward in one frame. Then fill the full particle
        // pool with tesserae at every quality. Held checks must leave room
        // for a live threat, including on the mirrored water.
        auto& Warning = Vault.Warnings.AddDefaulted_GetRef();
        Warning.Move = TEXT("foundry_crush"); Warning.Shape = TEXT("line"); Warning.Red = true;
        Warning.Tick = 269; Warning.Lands = 338; Warning.Length = 9; Warning.Width = 1.8f;
        Warning.By = 5; Warning.Z = -4.5f;
        for (int32 Q = 0; Q < 4; ++Q)
        {
            Vault.Quality = Q;
            for (bool Full : {false,true})
            {
                Ledger.Clear(); Geometry.Reset();
                FShow Show(Geometry, Ledger, Vault, nullptr, Vigil::Dt, 22);
                constexpr int32 Payout = 156 * 4 + 4 * 23 + 24;
                const int32 Amount = Full ? Show.ParticleCap : Payout;
                for (int32 J = 0; J < Amount; ++J)
                    Show.Emit(EFragment::Loot, TurnXY(J * Turn) * (65 + J % 131) + Up * (22 + J % 118),
                              Up * 37, Gold, 2.3f + .03f * (J % 60), .98f, 516, Vault.LocalId);
                Show.Draw();
                const auto& Chips = Geometry.Batches[Solid];
                if (!Sound(Geometry) || Chips.Vertices.Num() != Amount * Mosaic::Vertices ||
                    Chips.Indices.Num() != Amount * Mosaic::Indices ||
                    Geometry.Batches[Veil].ReflectTo >= Geometry.Batches[Veil].Indices.Num())
                    return Fail(TEXT("Dense payout clipped a chip, index or live attack"));
                for (const auto& Vtx : Chips.Vertices)
                    if (Vtx.Position.Z < Show.Floor - .01f) return Fail(TEXT("A falling tile sank below water"));
            }
        }
    }
