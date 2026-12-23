    {
        // Deliberately repeat a stale release snapshot on either side of
        // the kill. A hitch can skip several frames during a result cut.
        for (bool Major : {false, true})
            for (bool Lesson : {false, true})
            {
                FVigilFrame End;
                End.Tick = 606; End.Phase = TEXT("wave"); End.LocalId = 7;
                End.Boss = Major; End.State = Major ? TEXT("drowned") : TEXT("burning");
                End.Flood = Major ? .14f : 0; End.Camera = V(-1360, -88, 188);
                End.View = (-End.Camera).Rotation();
                auto& Player = End.Bodies.AddDefaulted_GetRef();
                Player.Id = 7; Player.Kind = TEXT("martim"); Player.Z = -9;
                auto& Foe = End.Bodies.AddDefaulted_GetRef();
                Foe.Id = 18; Foe.Kind = Major ? TEXT("bellfounder") : TEXT("bronze_sentinel");
                Foe.DeathTick = End.Tick; Foe.Hp = 0; Foe.Z = 11; Foe.Action = TEXT("death");
                if (Lesson) End.Practice = Foe.Kind;
                auto& Stale = End.Fields.AddDefaulted_GetRef();
                Stale.Kind = TEXT("burning_river"); Stale.R = .7f; Stale.Start = 600; Stale.Until = 780;
                auto& Threat = End.Warnings.AddDefaulted_GetRef();
                Threat.Shape = TEXT("ring"); Threat.Tick = 601; Threat.Lands = 788; Threat.Radius = 3.1f;
                auto& Missile = End.Shots.AddDefaulted_GetRef();
                Missile.Id = 42; Missile.Kind = TEXT("bolt"); Missile.By = 7; Missile.Y = 1;
                auto& Death = End.Events.AddDefaulted_GetRef();
                Death.Id = Death.By = Death.Target = Foe.Id; Death.Type = TEXT("death");
                Death.Kind = Foe.Kind; Death.Z = Foe.Z; Death.Material = TEXT("bronze");
                auto& Payout = End.Events.AddDefaulted_GetRef();
                Payout.Type = TEXT("loot"); Payout.By = End.LocalId;
                auto& StaleCast = End.Events.AddDefaulted_GetRef();
                StaleCast.Type = TEXT("impact"); StaleCast.Move = TEXT("hot_wine"); StaleCast.Radius = 3.5f;
                const float Cut = Major ? 1.4f : .60f;
                const int32 Expected = Lesson ? 0 : (Major ? 23 : 4) + 24 + 1;
                FState Fx; FPacket Geometry;
                FShow Before(Geometry, Fx, End, nullptr, 0);
                Before.Emit(EFragment::Loot, V(270,0,68), V(134,0,0), Gold, 3.f, .73f, 0, 7);
                Fx.Fragments.Last().Age = .23f;
                Before.Emit(EFragment::Cinder, Up * 101, East, Fire, 4, 5);
                Before.Cue(ESign::Toll, East, Up, Milk, 600, 5);
                Before.Flare(Up, Fire, 10, 5);
                Fx.Flights.FindOrAdd(42); Fx.Fields.FindOrAdd(18);
                Fx.Trails.FindOrAdd(18).Blade.Add(FSample{East, Up, 0});
                int32 Arrivals = 0;
                for (float Seconds : {0.f, 0.f, .035f, .155f, .325f, Cut * .71f, Cut - .048f, Cut})
                {
                    const float Step = Seconds - FMath::Max(Fx.VictoryTime, 0.f);
                    Fx.Clock += Step;
                    End.VictorySeconds = Seconds;
                    End.Tick = 606 + int32(60 * Seconds);
                    End.PoseFraction = 60 * Seconds - (End.Tick - 606);
                    End.Bodies[0].X = .38f * Seconds;
                    Geometry.Reset();
                    FShow Hold(Geometry, Fx, End, nullptr, Step);
                    Hold.Draw();
                    if (!Sound(Geometry) || !Hold.Warnings.IsEmpty() || !Fx.Flights.IsEmpty() || !Fx.Fields.IsEmpty() ||
                        !Fx.Signs.IsEmpty() || Fx.Trails.Find(18) || Hold.Keeper || Hold.NameField || Hold.Noon.Count)
                        return Fail(TEXT("Victory introduced an active hazard or invalid geometry"));
                    int32 Flying = 0;
                    bool Carried = false;
                    for (const auto& Piece : Fx.Fragments)
                    {
                        if (Piece.Kind == EFragment::Cinder) return Fail(TEXT("Victory kept a stale emitter"));
                        if (Piece.Kind != EFragment::Loot) continue;
                        if (Seconds == 0.f && Piece.Age == .23f && Piece.P.Equals(V(270,0,68), .01)) Carried = true;
                        if (Piece.Age >= Piece.Life)
                        {
                            if (!Piece.P.Equals(End.Local()->World(1), .002) || !Piece.Velocity.IsNearlyZero())
                                return Fail(TEXT("Tessera missed the moving bracer"));
                            ++Arrivals;
                        }
                        else ++Flying;
                    }
                    if (!Lesson && Seconds == 0.f && !Carried)
                        return Fail(TEXT("The result cut restarted a tile already in flight"));
                    if (Flying + Arrivals != Expected || (Seconds >= Cut - .048f && Flying))
                        return Fail(TEXT("Victory payout duplicated or missed its deadline"));
                    if (Seconds >= Cut && (!Fx.Flashes.IsEmpty() || (Major && Geometry.Batches[Veil].ReflectFrom != 6)))
                        return Fail(TEXT("Victory light or contact outlived the body"));
                }
                End.Phase = TEXT("choice"); End.VictorySeconds = -1.f;
                Geometry.Reset();
                FShow(Geometry, Fx, End, nullptr, 0).Draw();
                if (!Sound(Geometry) || Fx.VictoryTime >= 0.f || !Fx.Fragments.IsEmpty() || !Fx.Trails.IsEmpty())
                    return Fail(TEXT("Victory history persisted into the reward screen"));
            }
        FVigilFrame Finish;
        Finish.Phase = TEXT("wave"); Finish.Tick = 36; Finish.LocalId = 2; Finish.VictorySeconds = 0;
        auto& Caster = Finish.Bodies.AddDefaulted_GetRef();
        Caster.Id = 2; Caster.Kind = TEXT("varangian");
        auto& Last = Finish.Bodies.AddDefaulted_GetRef();
        Last.Id = 3; Last.Kind = TEXT("keeper"); Last.Hp = 0; Last.DeathTick = Finish.Tick;
        auto& EndHit = Finish.Events.AddDefaulted_GetRef();
        EndHit.Type = TEXT("hit"); EndHit.By = 2; EndHit.Target = 3;
        EndHit.Weight = TEXT("execution"); EndHit.Killed = true; EndHit.Y = 1.55f; EndHit.Z = 1.2f;
        FState FrameFx; FPacket LastMesh;
        FShow(LastMesh, FrameFx, Finish, nullptr, 0).Draw();
        const auto* Crown = FrameFx.Signs.FindByPredicate([](const auto& S){ return S.Kind == ESign::Corona; });
        if (!Sound(LastMesh) || !Crown || Crown->Radius > 85 || Crown->Life > .3f ||
            Matter(Last.Kind) != TEXT("bronze"))
            return Fail(TEXT("Final execution obscured the collapse or dropped the strike"));
    }
