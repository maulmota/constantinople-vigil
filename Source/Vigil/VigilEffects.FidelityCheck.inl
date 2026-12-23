    {
        FVigilFrame Study;
        Study.Phase = TEXT("wave");
        Study.State = TEXT("burning");
        Study.Camera = V(-420, 0, 170); Study.View = East.Rotation();
        auto& Fighter = Study.Bodies.AddDefaulted_GetRef();
        Fighter.Id = 3; Fighter.Kind = TEXT("martim");
        auto& Monk = Study.Bodies.AddDefaulted_GetRef();
        Monk.Id = 8; Monk.Kind = TEXT("keeper"); Monk.Height = 4;
        FPacket Ink;
        FState Cache;
        FShow View(Ink, Cache, Study, nullptr, Vigil::Dt, 0);
        if (FMath::Abs(View.ForegroundFire(V::ZeroVector) - .64f) > .001f ||
            View.ForegroundFire(South * 260) != 1 || View.ForegroundFire(East * 540) != 1)
            return Fail(TEXT("Foreground fire shortened a distant or empty lane"));
        Study.State = TEXT("gilded");
        if (View.ForegroundFire(V::ZeroVector) != 1) return Fail(TEXT("Dimming outside the Burning nave"));
        for (bool Handoff : {false, true})
        {
            const V Focus = Handoff ? V(0, 0, 127) : Monk.World(3.12f);
            FSign Light{ESign::Restore, Focus, Focus, LostNames::Porcelain, Handoff ? 16.f : 33.f,
                        Handoff ? .22f : .63f, Monk.Id};
            Ink.Reset();
            View.KeeperSign(Light);
            if (!Sound(Ink) || Ink.Batches[Glow].Vertices.IsEmpty())
                return Fail(TEXT("Keeper handoff lost the moving spark"));
            for (const auto& Vtx : Ink.Batches[Glow].Vertices)
                if (Vtx.TextureCoordinate[1].X > .13f)
                    return Fail(TEXT("Return flare washed out a face or the walking silhouette"));
        }
        for (int32 J = 0; J < 36; ++J)
        {
            Ink.Reset();
            View.LivingWick(V::ZeroVector, TurnXY(J * Turn), J / 36.f, 1, 1);
            if (!Sound(Ink) || Ink.Batches[Solid].Vertices.Num() < 600 ||
                Ink.Batches[Solid].Vertices.Num() > 1800 || Ink.Batches[Veil].Vertices.Num() > 3000)
                return Fail(TEXT("Invalid Keeper pilgrim or excessive detail"));
            for (const auto& Vtx : Ink.Batches[Solid].Vertices)
                if (Vtx.Position.Z < -.03f || Vtx.Position.Z > 72)
                    return Fail(TEXT("Keeper hood or boot broke the walking silhouette"));
        }
    }
    {
        // Drowned lock-on replay. At tick 385 the rolling bank has just
        // struck Martim. At 400 the opposite warning lies behind the spent
        // bank. A fourth hero still in front of it needs the full crest.
        FVigilFrame Dock;
        Dock.Phase = TEXT("wave"); Dock.State = TEXT("drowned");
        Dock.Camera = V(205.8, -346.3, 257.2); Dock.View = (-Dock.Camera).Rotation();
        auto& Bank = Dock.Fields.AddDefaulted_GetRef();
        Bank.Kind = TEXT("sounder_port"); Bank.Z = -4.15f; Bank.Tz = 9.85f;
        Bank.By = 2; Bank.Start = 375; Bank.End = Bank.Until = Bank.Start + 84; Bank.R = 4.2f;
        auto& Next = Dock.Warnings.AddDefaulted_GetRef();
        Next.Shape = TEXT("line"); Next.Move = TEXT("sounder_starboard");
        Next.Tick = 390; Next.Lands = 465; Next.By = Bank.By; Next.Z = Bank.Z;
        Next.X = 1.95f; Next.Length = 14; Next.Width = 4.5f;
        for (int32 I = 0; I < 4; ++I)
        {
            auto& Crew = Dock.Bodies.AddDefaulted_GetRef();
            Crew.Id = 3 + I; Crew.Kind = TEXT("martim"); Crew.Hp = 130; Crew.Z = -3.f;
        }
        FState Cache;
        FPacket Ink;
        for (int32 Lead = 0; Lead < 4; ++Lead)
        for (int32 Mode = 0; Mode < 3; ++Mode)
        {
            Dock.LocalId = 3 + Lead; Dock.Quality = Lead;
            auto& Last = Dock.Bodies[3];
            Last.Hp = Mode == 2 ? 0.f : 130.f;
            Last.Z = Mode ? 0.f : -3.f;
            float Previous = 1;
            for (int32 Tick = 385; Tick <= 400; ++Tick)
            {
                Dock.Tick = Tick;
                Dock.Bodies[0].Z = Tick == 385 ? -2.98f : -2.87f;
                Ink.Reset();
                FShow Trial(Ink, Cache, Dock, nullptr, Vigil::Dt, 22);
                int32 Lanes = 0;
                for (const FThreat& W : Trial.Warnings)
                {
                    if (!W.Rolling)
                    {
                        if (W.Length < 1) return Fail(TEXT("Spent wave erased the next warning"));
                        continue;
                    }
                    const float Strength = WakeStrength(Dock, W);
                    if (Strength > Previous + .001f ||
                        ((Mode == 1 || Tick == 385) && Strength < 1) ||
                        (Mode != 1 && Tick == 389 && (Strength < .25f || Strength > .70f)) ||
                        (Mode != 1 && Tick >= 393 && Strength > 0))
                        return Fail(TEXT("Sounder foam missed a fighter or obscured the next warning"));
                    Previous = Strength;
                    Trial.Wake(W, false); Trial.Wake(W, true); ++Lanes;
                }
                if (Lanes != 2 || !Sound(Ink) || Ink.Batches[Veil].Vertices.IsEmpty() != (Previous <= 0) ||
                    (Previous <= 0 && (!Ink.Batches[Glow].Vertices.IsEmpty() || !Trial.Candidates.IsEmpty())))
                    return Fail(TEXT("Expired Sounder lip retained foam, fork or light"));
            }
        }
    }
    {
        // Sweep marks are 60 Hz contacts. At 24 and 30 fps vary the first
        // displayed frame across every eighth-tick offset, including a
        // view missing both end poses. The Echo can carry a copied talent
        // but its attack stays at 170 degrees for thirteen active ticks.
        for (int32 Style : {0, 1, 2})
        for (int32 Step : {20, 16})
        for (int32 Offset = 0; Offset < Step; ++Offset)
        {
            FVigilFrame Study;
            Study.Phase = TEXT("wave");
            Study.Camera = V(-570, 81, 227); Study.View = (-Study.Camera).Rotation();
            auto& User = Study.Bodies.AddDefaulted_GetRef();
            User.Id = 8; User.Kind = Style == 2 ? TEXT("echo") : TEXT("martim");
            if (Style == 2) User.EchoOf = TEXT("martim");
            if (Style) User.Build.Talents.Add(TEXT("wide"));
            User.X = -.84f; User.Z = .61f; User.Yaw = 2.81f;
            User.Act(101, TEXT("sweep_3"), 16, Style == 2 ? 13 : 7, 23);
            const float Half = FMath::DegreesToRadians(Style == 1 ? 97.75f : 85.f);
            const V Centre = User.World(1.05f);
            const V F = Direction(User.Yaw);
            FState StudyCache;
            FPacket Ink;
            auto& Edge = StudyCache.Trails.FindOrAdd(User.Id);
            const int32 Last = User.Active - 1;
            bool StartSeen = false, EndSeen = false;
            for (int32 I = Offset - Step; I <= Last * 8 + 2 * Step; I += Step)
            {
                const int32 J = User.Windup * 8 + I;
                Study.Tick = User.ActionTick + J / 8;
                Study.PoseFraction = (J % 8) * .125f;
                StudyCache.Clock = J / 480.f;
                Edge.Last = StudyCache.Clock;
                const float Bearing = I > Last * 8 ? Half + .26f : Half * (2 * Sat(I / float(Last * 8)) - 1);
                const V Axis = Direction(User.Yaw + Bearing);
                const V Tip = Centre + Axis * 270;
                Ink.Reset();
                FShow Paint(Ink, StudyCache, Study, nullptr, Step / 480.f);
                Paint.Trace(User, Edge, Centre + Axis * 10, Tip, J / 8);
                Paint.Trails();
                if (!Sound(Ink) || Edge.Blade.Num() > 27 || (I < 0 && Edge.Blade.Num()))
                    return Fail(TEXT("Long spear sample budget or uncommitted windup"));
                if (I >= 0 && I <= Last * 8 && (Edge.Blade.IsEmpty() || !Edge.Blade.Last().Tip.Equals(Tip, .02)))
                    return Fail(TEXT("Sweep left the measured spear tip"));
                const auto& Strip = Ink.Batches[Veil].Vertices;
                if (Strip.Num() % 4) return Fail(TEXT("Spear ribbon split mid-face"));
                for (int32 Q = 0; Q < Strip.Num(); Q += 4)
                {
                    const V Root = V(Strip[Q].Position) - Centre;
                    const V Head = V(Strip[Q + 1].Position) - Centre;
                    if (V::Dist(Root, Head) > 33)
                        return Fail(TEXT("24/30 fps spear cut across the middle of the arc"));
                    for (const V& P : {Root, Head})
                    {
                        const float A = FMath::Atan2(float(-V::DotProduct(P, Side(F))), float(V::DotProduct(P, F)));
                        if (FMath::Abs(A) > Half + .001f || FMath::Abs(P.Size() - 270) > 1.8)
                            return Fail(TEXT("Spear light outside the active radius or angle"));
                        StartSeen |= A <= -Half + .001f;
                        EndSeen |= A >= Half - .001f;
                    }
                }
            }
            if (!StartSeen || !EndSeen || Edge.Blade.IsEmpty() ||
                FMath::Abs(Edge.Blade.Last().Time - (User.Windup + Last) * Vigil::Dt) > .0001f)
                return Fail(TEXT("Missing 24/30 fps spear contact or illuminated recovery"));
        }
        FVigilBody User;
        User.Kind = TEXT("martim"); User.Act(70, TEXT("sweep_3"), 16, 7, 23);
        FTrack Interrupted;
        const V Root = User.World(1.05f);
        SpearSweep(Interrupted, User, Root, Root + East * 270, 3, 0, 1.f);
        if (Interrupted.Blade.Num() != 1) return Fail(TEXT("Late snapshot relit the start of a sweep"));
        Interrupted.Blade.Reset();
        SpearSweep(Interrupted, User, Root, Root + Direction(.5f) * 270, 4, 0, 1.3f);
        if (Interrupted.Blade.Num() != 1) return Fail(TEXT("Expired stroke replayed after a long hit stop"));
        User.X += 3.f;
        const V Shift = User.World(1.05f);
        SpearSweep(Interrupted, User, Shift, Shift + Direction(1.f) * 270, 5, 0, 1.32f);
        if (Interrupted.Blade.Num() != 1) return Fail(TEXT("Spear cut across a position correction"));

        // Reproduce the first keeper hit. The simulation advances the
        // action's start six ticks while the pose remains at contact.
        User.X = 0; User.Id = 1; User.Act(316, TEXT("sweep_3"), 16, 7, 23);
        FVigilFrame Fight;
        Fight.Phase = TEXT("wave"); Fight.Camera = V(-570, 81, 227);
        Fight.View = (-Fight.Camera).Rotation();
        FState History;
        FPacket Ribbon;
        auto& Cut = History.Trails.FindOrAdd(User.Id);
        for (int32 Tick = 332; Tick <= 344; ++Tick)
        {
            Fight.Tick = Tick;
            if (Tick == 335) { User.ActionTick += 6; User.FrozenUntil = 341; }
            const int32 Age = FMath::Max(Tick, User.FrozenUntil) - User.ActionTick;
            const V Axis = Direction(FMath::DegreesToRadians((Age - 19) * (170.f / 6)));
            History.Clock = Tick * Vigil::Dt;
            Ribbon.Reset();
            FShow View(Ribbon, History, Fight, nullptr, Vigil::Dt);
            View.Trace(User, Cut, Root + Axis * 10, Root + Axis * 270, Age);
            Cut.Last = History.Clock;
            View.Trails();
            if (Cut.Blade.IsEmpty() || FMath::Abs(Cut.Blade.Last().Time - History.Clock) > .0001f ||
                FMath::Abs(History.Clock - Cut.Blade[0].Time - (Age - 16) * Vigil::Dt) > .0001f || !Sound(Ribbon))
                return Fail(TEXT("The six-tick hit stop severed the illuminated sweep"));
        }
    }
    {
        // The near-edge inlay follows camera distance without dragging the
        // shadow, changing the countdown or reversing the shutter order.
        FVigilFrame Study;
        Study.Phase = TEXT("wave");
        auto& Clock = Study.Bodies.AddDefaulted_GetRef();
        Clock.Id = 2; Clock.Kind = TEXT("horologist"); Clock.Phase = 1;
        auto& W = Study.Warnings.AddDefaulted_GetRef();
        W.Move = TEXT("hour_noon"); W.Shape = TEXT("ring"); W.By = Clock.Id;
        W.Tick = 503; W.Lands = 671; W.Radius = VigilHour::DialRadius;
        W.X = -2.33555f; W.Z = -3.18960f; W.Yaw = .659405f;
        const V G = Vigil::World(W.X, W.Z) + Direction(W.Yaw) * (100 * VigilHour::StandOffset) + Up * 24.5;
        FPacket Ink;
        FState Cache;
        for (int32 Range : {260, 325, 377, 430, 570})
        for (int32 Tick : {542, 566, 608, 648, 670, 671})
        {
            Study.Camera = G + TurnXY(.53f) * Range + Up * 216;
            Study.View = (G - Study.Camera).Rotation();
            Study.Tick = Tick;
            Ink.Reset();
            FShow Paint(Ink, Cache, Study, nullptr, Vigil::Dt, 22);
            if (Tick == 671)
            {
                if (Paint.Noon.Count) return Fail(TEXT("Noon plate blocked the jam"));
                continue;
            }
            if (Paint.Noon.Count != 1) return Fail(TEXT("Expected one noon plate"));
            const auto& Dial = Paint.Noon.Dials[0];
            const V Offset = Dial.Hint - G;
            const double Reach = Flat(Offset, 0).Size();
            if (!Dial.G.Equals(G, .005) || FMath::Abs(Offset.Z - 32) > .005 ||
                (Range <= 325 && FMath::Abs(Reach - 55) > .005) ||
                (Range >= 430 && FMath::Abs(Reach - 70) > .005) ||
                (Range == 377 && (Reach < 62 || Reach > 63)))
                return Fail(TEXT("Noon plaque displaced the sanctuary or covered a near view"));
            Paint.Latch(Dial, 1, false);
            int32 Mask = 0;
            for (const auto& Vertex : Ink.Batches[Veil].Vertices)
            {
                if (Vertex.Position.Z < G.Z + 17 || Vertex.Color.G < 150) continue;
                const double Across = V::DotProduct(V(Vertex.Position) - Dial.Hint, Paint.Right);
                Mask |= Across < -7 ? 1 : Across > 7 ? 4 : 2;
            }
            if (Mask != (Tick < 591 ? 7 : Tick < 631 ? 6 : 4) || !Sound(Ink))
                return Fail(TEXT("Eight-petal floor marks did not close with the brass shutters"));
        }
    }
