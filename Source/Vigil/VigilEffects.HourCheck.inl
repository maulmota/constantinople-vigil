    {
        // Invite four players in reverse wire order. The second light
        // shines directly on the first sanctuary. The sanctuary must win.
        FVigilFrame ClockScene;
        ClockScene.Phase = TEXT("wave");
        ClockScene.Camera = V(762, 312, 242);
        ClockScene.View = (-ClockScene.Camera).Rotation();
        auto& Keeper = ClockScene.Bodies.AddDefaulted_GetRef();
        Keeper.Id = 12; Keeper.Kind = TEXT("horologist"); Keeper.Z = -6.f;
        Keeper.Height = 4.42f; Keeper.Radius = 1.06f;
        Keeper.Act(81, TEXT("hour_noon"), VigilHour::Release, 1, 81);
        Keeper.Variant = 0xf963;
        for (int32 I = 3; I >= 0; --I)
        {
            auto& Invite = ClockScene.Warnings.AddDefaulted_GetRef();
            Invite.Id = 500 + I; Invite.By = Keeper.Id;
            Invite.Shape = TEXT("ring"); Invite.Move = TEXT("hour_noon"); Invite.Red = true;
            Invite.Tick = Keeper.ActionTick; Invite.Lands = Invite.Tick + VigilHour::Release;
            Invite.AimLockTick = Invite.Tick + VigilHour::Settle;
            Invite.Radius = VigilHour::DialRadius;
            Invite.X = I >= 2 ? (I == 2 ? -3.41f : 3.53f) : 0.f;
            Invite.Z = I == 1 ? VigilHour::StandOffset : 0;
            Invite.Yaw = I <= 1 ? 0.f : I == 2 ? -.61f : 1.78f;
        }
        using Band = FNoonMask::EBand;
        FState ClockState;
        ClockState.Report = false;
        FPacket Plate;
        for (int32 Phase : {1, 2, 3})
        {
            Keeper.Phase = Phase;
            const float Surface = Phase == 1 ? 0 : Phase == 2 ? 9 : 22;
            for (int32 Age : {0, 24, 48, 87, 88, 127, 128, 167})
            {
                ClockScene.Tick = Keeper.ActionTick + Age;
                ClockScene.Quality = Age & 3;
                ClockState.Clock = ClockScene.Tick * Vigil::Dt;
                Plate.Reset();
                FShow Clock(Plate, ClockState, ClockScene, nullptr, Vigil::Dt, Surface);
                const auto& Dials = Clock.Noon;
                if (Dials.Count != 4 || !Clock.Warnings.IsEmpty() ||
                    Dials.Best != (Age < VigilHour::Settle ? 0 : 15))
                    return Fail(TEXT("Noon warning deduplication or latch state"));
                const auto& First = Dials.Dials[0];
                const auto& Last = Dials.Dials[3];
                if (First.Id != 500 || Last.Id != 503 || First.Progress != (Age < VigilHour::Settle ? 0 : 3) ||
                    Last.Stars != (Age < 88 ? 3 : Age < 128 ? 2 : 1) ||
                    FMath::Abs(First.Angle - VigilHour::Bearing(0, Phase, Age)) > .00001f)
                    return Fail(TEXT("Horologist reversed bearings, star timing or out-of-order invitations"));
                const FNoonMask Mask(Dials);
                if (Mask.Region(First.G) != Band::Shade || !Clock.WarningAt(First.G, 0) ||
                    Mask.Region(First.D) != Band::Light || Mask.Region(V(1630, 655, 0)) != Band::Empty)
                    return Fail(TEXT("A second dial erased another player's sanctuary"));
                Clock.NoonFloor();
                const auto& Overlay = Plate.Batches[Veil];
                if (!Sound(Plate) || Overlay.Vertices.Num() < 500 || Overlay.Vertices.Num() > 4 * 5750)
                    return Fail(TEXT("Noon stencil triangulation or vertex budget"));
                int32 Bright = 0, Dark = 0;
                for (const auto& Vertex : Overlay.Vertices)
                {
                    if (Vertex.Position.Z < Surface + 2.4f)
                        return Fail(TEXT("Noon marking below the current waterline"));
                    const auto& C = Vertex.Color;
                    const int32 L = (54 * C.R + 183 * C.G + 19 * C.B) >> 8;
                    Bright += L > 168 && Vertex.TextureCoordinate[1].Y > .9f;
                    Dark += L < 18 && Vertex.TextureCoordinate[1].Y > .8f;
                }
                if (Bright < 100 || Dark < 100) return Fail(TEXT("Noon lost its monochrome inlay"));
            }
        }
        ClockScene.Tick = Keeper.ActionTick + VigilHour::Release;
        ClockState.Clock += Vigil::Dt;
        Plate.Reset();
        FShow End(Plate, ClockState, ClockScene, nullptr, Vigil::Dt, 22);
        if (End.Noon.Count || !End.Warnings.IsEmpty())
            return Fail(TEXT("Noon persisted through the release tick"));
        End.NoonFloor();
        if (!Plate.Batches[Veil].Vertices.IsEmpty()) return Fail(TEXT("An interrupted noon cast emitted a strike"));
        for (int32 Jam : {0, 1})
        {
            Plate.Reset();
            FVigilEvent Final;
            Final.Type = Jam ? TEXT("hourBroken") : TEXT("impact");
            Final.By = Keeper.Id; Final.Move = TEXT("hour_noon");
            End.Event(Final);
            End.NoonFloor();
            if (ClockState.Arrested != (Jam != 0) || Plate.Batches[Veil].Vertices.IsEmpty() || !Sound(Plate))
                return Fail(TEXT("Noon release and arrest cues failed to separate"));
        }
        ClockState.Clock += .26f;
        Plate.Reset();
        FShow Quiet(Plate, ClockState, ClockScene, nullptr, Vigil::Dt, 22);
        Quiet.NoonFloor();
        if (ClockState.LastNoon.Count || !Plate.Batches[Veil].Vertices.IsEmpty())
            return Fail(TEXT("Horologist afterimage failed to expire"));
        ClockScene.Warnings.Reset();
        ClockState.Clear();
        Keeper.X = Keeper.Z = 0;
        for (int32 Move : {0, 1, 2, 3})
        {
            const auto Name = Move == 0 ? TEXT("hour_sweep") : Move == 1 ? TEXT("hour_return") :
                              Move == 2 ? TEXT("hour_sight") : TEXT("hour_eclipse");
            Keeper.Act(101, Name, Move == 0 ? 72 : Move == 1 ? 60 : Move == 2 ? 78 : 48,
                       Move == 2 ? 6 : Move == 3 ? 24 : VigilHour::SweepTicks, 80);
            for (int32 Sample : {0, Keeper.Active / 2, Keeper.Active - 1})
            {
                Plate.Reset();
                ClockScene.Tick = Keeper.ActionTick + Keeper.Windup + Sample;
                FShow Hand(Plate, ClockState, ClockScene, nullptr, Vigil::Dt, 0);
                Hand.HourBody(Keeper, Keeper.Windup + Sample);
                if (!Sound(Plate) || Plate.Batches[Veil].Vertices.IsEmpty() ||
                    Plate.Batches[Glow].Vertices.IsEmpty() || !Hand.Warnings.IsEmpty())
                    return Fail(TEXT("Hour hand, ray or occultation geometry"));
            }
        }
    }
