    {
        FVigilFrame Temple;
        Temple.Tick = 131; Temple.Phase = TEXT("wave"); Temple.LocalId = 5;
        Temple.Camera = V(-442, 38, 224); Temple.View = (-Temple.Camera).Rotation();
        Temple.Bodies.SetNum(3);
        auto& Leader = Temple.Bodies[0];
        auto& Companion = Temple.Bodies[1];
        auto& Victim = Temple.Bodies[2];
        Leader.Id = 5; Leader.Kind = TEXT("martim"); Leader.Z = 4;
        Companion.Id = 9; Companion.Kind = TEXT("toxotes");
        Victim.Id = 27; Victim.Kind = TEXT("bronze_sentinel"); Victim.Z = 5.68f;
        FPacket Draw;
        FState Cache;
        for (int32 Q : {0, 3})
        {
            Temple.Quality = Q;
            Temple.State = Q ? TEXT("drowned") : TEXT("burning");
            FShow Scene(Draw, Cache, Temple, nullptr, Vigil::Dt, Q ? 21.f : 0.f);
            const auto Clear = [&]()
            {
                Cache.Clear(); Draw.Reset(); Scene.Candidates.Reset();
            };
            const auto Dye = [&](ELayer Layer, Tint Colour)
            {
                int32 Count = 0;
                const FColor Expected = Hot(Colour, 1).Colour;
                for (const auto& Point : Draw.Batches[Layer].Vertices)
                    Count += Point.Color.R == Expected.R && Point.Color.G == Expected.G && Point.Color.B == Expected.B;
                return Count;
            };
            const auto Has = [&](ESign K)
            {
                return Cache.Signs.ContainsByPredicate([&](const FSign& Cue) { return Cue.Kind == K; });
            };

            // Test the actual pole, not only the border or the field data.
            // Separate the original and final positions by four metres.
            Leader.Kind = TEXT("martim"); Leader.Boons = {TEXT("carry_standard")}; Leader.Yaw = 0;
            FVigilField Flag;
            Flag.Id = 71; Flag.By = Leader.Id; Flag.Kind = TEXT("standard");
            Flag.Start = 10; Flag.End = Flag.Until = 550;
            for (int32 Style : {0, 1, 2, 3})
            {
                Clear();
                Leader.DownUntil = Style == 2 ? 134 : 0;
                Flag.R = Style == 0 ? 5.f : 4.f;
                if (Style == 3) Leader.Act(116, TEXT("dodge"), 0, 30);
                Scene.Field(Flag);
                const bool Carried = Style == 1 || Style == 3;
                const V Post = Carried ? Leader.World() : Vigil::World(Flag.X, Flag.Z);
                const auto* Field = Cache.Fields.Find(Flag.Id);
                if (!Field || V::Dist2D(Field->P, Post) > .02 || Field->Radius != Flag.R * 100 ||
                    Draw.Batches[Solid].Vertices.Num() < 300 || !Sound(Draw))
                    return Fail(TEXT("Standard lost its physical pole, bearer or exact coverage"));
                float Bottom = 1.e5f;
                int32 Raised = 0;
                for (const auto& Point : Draw.Batches[Solid].Vertices)
                {
                    Bottom = FMath::Min(Bottom, Point.Position.Z);
                    if (V::Dist2D(V(Point.Position), Post) > (Carried ? 217 : 107))
                        return Fail(TEXT("Standard pole drifted away from its post or sling"));
                    if (Point.Position.Z > 210 && Point.Position.Y < -27) ++Raised;
                }
                if (Carried && (Bottom < 42 || Raised < 100)) return Fail(TEXT("Carried standard clipped the spine or floor"));
                if (!Carried && Bottom > Scene.Floor + .02f) return Fail(TEXT("Unattended standard levitated"));
            }
            Leader.Act(128, TEXT("locomotion")); Leader.DownUntil = 0;
            for (FName Set : {FName(), FName(TEXT("codex"))})
            {
                Leader.Kind = TEXT("kandelaptes"); Leader.Build.WeaponSet = Set;
                Leader.Boons = {TEXT("spare_oil")};
                for (int32 Uses = 0; Uses <= 2; ++Uses)
                {
                    Clear();
                    Leader.Combat.OilCharges = Uses; Leader.Combat.OilRecharge = Temple.Tick + 180;
                    auto& Track = Cache.Trails.FindOrAdd(Leader.Id);
                    Scene.Signature(Leader, Track, Leader.World(.48f), Leader.World(1.38f));
                    if (Dye(Glow, Honey) != Uses * 4 || !Sound(Draw))
                        return Fail(TEXT("Thekla's filled oil drops do not match the two charge slots"));
                }
            }
            Leader.Build.WeaponSet = NAME_None;
            for (const bool Mirror : {false, true})
            {
                Leader.Kind = Mirror ? TEXT("echo") : TEXT("alchemist");
                Leader.EchoOf = Mirror ? FName(TEXT("alchemist")) : NAME_None;
                Leader.Boons = {TEXT("two_tanks")}; Leader.Combat.bBrine = true;
                Leader.Act(116, TEXT("jet_1"), 12, 8, 18);
                if (!BrineSelected(Leader)) return Fail(TEXT("Brine selection missing on Yusuf or his Echo"));
                Clear();
                FVigilEvent Switch;
                Switch.Type = TEXT("impact"); Switch.By = Leader.Id; Switch.Move = TEXT("two_tanks"); Switch.On = true;
                Scene.Event(Switch);
                auto* Tank = Cache.Trails.Find(Leader.Id);
                if (!Tank || Tank->TankAt != Scene.Time || !Has(ESign::Arc) || Cache.Signs[0].Colour != Mint)
                    return Fail(TEXT("A tank change did not reach the selected valve"));
                if (Mirror)
                {
                    Draw.Reset();
                    Scene.Hero(Leader, *Tank, Leader.World(), Leader.World(1.13f), Leader.World(1.13f) + East * 148, 15);
                    if (!Dye(Veil, 0x23a5ba) || Dye(Glow, Fire) || !Sound(Draw))
                        return Fail(TEXT("The wet Echo fired a dry attack"));
                    FVigilWarning Lane;
                    Lane.By = Leader.Id; Lane.Shape = TEXT("line"); Lane.Move = TEXT("jet_1");
                    Lane.Length = 8; Lane.Width = .85f; Lane.Tick = 100; Lane.Lands = 146;
                    Draw.Reset(); Scene.Warning(FThreat(Lane, Scene.Floor + .9f, Temple.Tick));
                    if (!Dye(Glow, Mint) || !Dye(Veil, Milk) || !Sound(Draw))
                        return Fail(TEXT("The wet Echo lost its warning or guardable rim"));
                }
                Clear();
                FVigilEvent Water;
                Water.Type = TEXT("loose"); Water.By = Leader.Id; Water.Move = TEXT("jet_1");
                Water.Kind = TEXT("brine_jet"); Water.Y = 1.23f; Water.Z = 5.48f;
                Water.Projectile = 322; Water.Power = 1; Water.Dz = 1;
                Scene.Event(Water);
                Leader.Combat.bBrine = false;
                FVigilShot Stream;
                Stream.Kind = Water.Kind; Stream.Id = Water.Projectile; Stream.By = Leader.Id;
                Stream.Vz = 32; Stream.Y = Water.Y; Stream.Z = 8.1f;
                Scene.Travel(Stream); Scene.Trails();
                if (BrineSelected(Leader) || Dye(Glow, Fire) || !Dye(Glow, Mint) || !Dye(Veil, 0x23a5ba) || !Sound(Draw))
                    return Fail(TEXT("Changing tanks altered a brine jet already in flight"));
                Water.Type = TEXT("land"); Water.Z = Stream.Z;
                Scene.Event(Water);
                if (!Has(ESign::Pressure) || Has(ESign::Blast))
                    return Fail(TEXT("Brine landing used a fire explosion"));
            }
            Leader.Kind = TEXT("melodos"); Leader.EchoOf = NAME_None;
            Leader.Boons = {TEXT("call_response")};
            for (const FName Move : {FName(TEXT("hot_wine")), FName(TEXT("assay")), FName(TEXT("passing_bell")),
                                     FName(TEXT("backwash")), FName(TEXT("open_eye")), FName(TEXT("paid_back")),
                                     FName(TEXT("borrowed_blow")), FName(TEXT("call_response"))})
            {
                Clear();
                FVigilEvent E;
                E.By = Leader.Id; E.Type = TEXT("impact"); E.Move = Move;
                E.X = Leader.X; E.Z = Leader.Z; E.Y = 1.13f; E.Amount = 12;
                E.Radius = Move == TEXT("call_response") ? 8 : Move == TEXT("hot_wine") ? 3.5f : .53f;
                if (Move == TEXT("assay") || Move == TEXT("borrowed_blow") || Move == TEXT("open_eye"))
                {
                    E.Target = Victim.Id; E.Z = Victim.Z;
                    Victim.Conditions = VigilCondition::Marked;
                }
                Scene.Event(E);
                if (Cache.Signs.IsEmpty() || Has(ESign::Ring))
                    return Fail(TEXT("Boon trigger fell through to a generic impact ring"));
                if (Move == TEXT("call_response"))
                {
                    const int32 Before = Cache.Signs.Num();
                    Scene.Event(E);
                    if (Cache.Signs.Num() != Before || !Has(ESign::Answer))
                        return Fail(TEXT("Call and Response duplicated its answer"));
                }
                for (auto& Cue : Cache.Signs) Cue.Age = .34f * Cue.Life;
                Scene.UpdateSigns();
                if (Draw.Batches[Glow].Vertices.IsEmpty() || !Sound(Draw))
                    return Fail(TEXT("Invalid boon impact geometry"));
            }
            for (int32 Mode : {0, 1, 2})
            {
                Clear();
                FVigilEvent Contact;
                Contact.Type = TEXT("hit"); Contact.By = Leader.Id; Contact.Target = Victim.Id;
                Contact.Move = TEXT("mace_1"); Contact.Damage = Mode ? 13 : 0; Contact.On = Mode != 1;
                Contact.Y = 1.11f; Contact.Z = Victim.Z;
                Scene.Event(Contact);
                if (Has(ESign::Splinter) != (Mode == 2)) return Fail(TEXT("Thin Glass fracture without a valid hit"));
            }
            for (const bool Debt : {true, false})
            {
                Leader.Kind = Debt ? TEXT("varangian") : TEXT("spatharios");
                Leader.Boons = {Debt ? FName(TEXT("paid_back")) : FName(TEXT("borrowed_blow"))};
                Leader.Combat.PaidUntil = Leader.Combat.BorrowedUntil = Temple.Tick + 17;
                for (int32 Tick : {17, 0, -1})
                {
                    Clear();
                    Leader.Combat.PaidUntil = Leader.Combat.BorrowedUntil = Temple.Tick + Tick;
                    auto& Track = Cache.Trails.FindOrAdd(Leader.Id);
                    Scene.Signature(Leader, Track, Leader.World(.69f), Leader.World(1.36f) + East * 89);
                    if (Draw.Batches[Glow].Vertices.IsEmpty() != (Tick <= 0) || !Sound(Draw))
                        return Fail(TEXT("The axe or buckler retained a spent boon"));
                }
            }
        }
    }
