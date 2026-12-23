    {
        using namespace LostNames;
        FVigilFrame Rehearsal;
        Rehearsal.LocalId = 3; Rehearsal.Phase = TEXT("wave");
        auto& Pupil = Rehearsal.Bodies.AddDefaulted_GetRef();
        Pupil.Id = 3; Pupil.Kind = TEXT("martim"); Pupil.Radius = .43f;
        auto& Warden = Rehearsal.Bodies.AddDefaulted_GetRef();
        Warden.Id = 7; Warden.Kind = TEXT("keeper"); Warden.Height = 4; Warden.Radius = .9f;
        if (VigilKeeperStudy::Frame(Rehearsal, TEXT("keeper_walk"), 0))
            return Fail(TEXT("Keeper study touched a non-rehearsal night"));
        Rehearsal.Practice = TEXT("keeper");
        Rehearsal.Online = true;
        if (VigilKeeperStudy::Frame(Rehearsal, TEXT("keeper_pair"), 0))
            return Fail(TEXT("Keeper study reached a network game"));
        Rehearsal.Online = false;
        FPacket Paper;
        FState Memory;
        const FName Views[] = {TEXT("keeper_pair"), TEXT("keeper_smoke"), TEXT("keeper_walk"),
            TEXT("keeper_carry"), TEXT("keeper_drop"), TEXT("keeper_marker")};
        for (const int32 Quality : {0, 3})
        for (const FName Hall : {FName(TEXT("gilded")), FName(TEXT("burning")), FName(TEXT("drowned"))})
        for (const FName Angle : Views)
        for (const int32 At : {0, 9, 18, 24, 48, 69, 120})
        {
            auto Scene = Rehearsal;
            Scene.Quality = Quality; Scene.State = Hall; Scene.Tick = 610 + At;
            const bool Deep = Hall == TEXT("drowned");
            Scene.Flood = Deep ? .14f : 0;
            const float Plane = Deep ? 17.46f : 0;
            float Fov = 0;
            if (!VigilKeeperStudy::Frame(Scene, Angle, At) ||
                !VigilKeeperStudy::Camera(Scene, Angle, Fov) || Fov < 50 || Fov > 90)
                return Fail(TEXT("Keeper study omitted a marked view"));
            Paper.Reset(); Memory.Clear();
            FShow View(Paper, Memory, Scene, nullptr, Vigil::Dt, Plane);
            if (!View.Keeper || VigilKeeper::LockedLamps(Scene) != (4095 ^ Scene.Lamps))
                return Fail(TEXT("Keeper smoke and dark lamp mask diverged"));
            if (Angle == TEXT("keeper_marker"))
            {
                const V Goal = View.Ground(Pendant(10), .34f) - Scene.Camera;
                if (Scene.Watch != 12 || !Scene.Keeper || Scene.Phase != TEXT("wave") ||
                    !Scene.Local() || !Scene.Local()->Live() || VigilKeeper::LockedLamps(Scene) != (1 << 10) ||
                    V::DotProduct(Goal, View.Forward) >= 0 || V::DotProduct(Goal, View.Right) > -30 ||
                    !View.NameField || View.NameField->Kind != TEXT("carried_name") ||
                    View.NameField->Tx != VigilKeeper::Lamps[10].X || View.NameField->Tz != VigilKeeper::Lamps[10].Z)
                    return Fail(TEXT("Off-screen return study lost its single rear-left lamp"));
            }
            View.KeeperLights();
            if (!Sound(Paper)) return Fail(TEXT("Invalid Keeper smoke or carrier mesh"));
            if (Angle == TEXT("keeper_pair"))
            {
                if (View.NameField || !View.Candidates.IsEmpty())
                    return Fail(TEXT("Keeper lit a missing voice before its fall"));
                Paper.Reset();
                View.MirrorHook(Pendant(11), At);
                const auto& Iron = Paper.Batches[Veil];
                if (At > 46)
                {
                    if (!Iron.Vertices.IsEmpty()) return Fail(TEXT("Reflected snuffer persisted past withdrawal"));
                }
                else
                {
                    if (Iron.Vertices.Num() < 784 || !Sound(Paper))
                        return Fail(TEXT("Reflected snuffer lost the hood mesh"));
                    double Top = 0, Near = 5000;
                    for (const auto& Point : Iron.Vertices)
                    {
                        Top = FMath::Max(Top, double(Point.Position.Z));
                        Near = FMath::Min(Near, double((V(Point.Position) - Pendant(11)).Size()));
                        if (Point.Position.Z < Plane - .01f)
                            return Fail(TEXT("Reflected snuffer sank below the floor"));
                    }
                    if ((At == 0 && Top < Plane + 100) || (At == 18 && Near > 2.1))
                        return Fail(TEXT("Reflected snuffer missed the pendant at tick 126"));
                }
                continue;
            }
            if (!View.NameField || View.Candidates.Num() != 1 || Paper.Batches[Solid].Vertices.Num() < 100 ||
                View.Candidates[0].Score < 20)
                return Fail(TEXT("Keeper flame lost its silhouette or priority light"));
            const auto& Name = *View.NameField;
            const V Core = View.NamePoint(Name, *View.Keeper);
            if (Name.Kind == TEXT("carried_name"))
            {
                if (Core.Z < 80 || V::Dist2D(Core, Scene.Local()->World()) > 68)
                    return Fail(TEXT("Carried name left the hero's shoulder"));
                if (At == 0)
                {
                    FVigilWarning Trap;
                    Trap.Move = TEXT("keeper_oil"); Trap.Shape = TEXT("ring");
                    Trap.X = VigilKeeper::Lamps[10].X; Trap.Z = VigilKeeper::Lamps[10].Z;
                    Trap.Radius = VigilKeeper::Home + .25f;
                    const auto Foil = Glass(0xc9d7d6, 1).Colour;
                    for (int32 Pass = 0; Pass < 3; ++Pass)
                    {
                        Paper.Reset(); View.Warnings.Reset();
                        if (Pass == 1) Trap.X += VigilKeeper::Home;
                        if (Pass == 2) Trap.X -= VigilKeeper::Home;
                        if (Pass) View.Warnings.Emplace(Trap, View.Floor + .9f, Scene.Tick);
                        View.LampSmoke(10, 90);
                        int32 Marks = 0;
                        for (const auto& Vtx : Paper.Batches[Veil].Vertices)
                        {
                            if (Vtx.Color.R != Foil.R || Vtx.Color.G != Foil.G || Vtx.Color.B != Foil.B) continue;
                            const V Point(Vtx.Position);
                            if (View.WarningAt(Point, 0) ||
                                FMath::Abs(V::Dist2D(Point, Pendant(10)) - 100 * VigilKeeper::Home) > 1)
                                return Fail(TEXT("Return thread overlaps a threat or misses the lamp"));
                            ++Marks;
                        }
                        if (!Sound(Paper) || (Pass == 0 && Marks != 288) ||
                            (Pass == 1 && (Marks <= 0 || Marks >= 288)) || (Pass == 2 && Marks))
                            return Fail(TEXT("Return thread failed to yield to the oil warning"));
                    }
                }
            }
            else
            {
                const float U = Name.Start > Name.Warn ? Sat((Scene.Tick - Name.Warn) / float(Name.Start - Name.Warn)) : 1.f;
                const float Height = FMath::Lerp(722.f, Plane + Centre, U * U);
                if (FMath::Abs(Core.Z - Height) > .05 || (U >= 1 && V::Dist2D(Core, Vigil::World(Name.X, Name.Z)) > .02))
                    return Fail(TEXT("Falling name failed to meet the visible water"));
                Paper.Reset(); View.Candidates.Reset();
                View.LivingWick(Core - Up * Centre, East, At * .041f, 1, 1);
                bool Tip = false;
                for (const auto& Vtx : Paper.Batches[Veil].Vertices)
                    if (FMath::Abs(Vtx.Position.Z - float(Core.Z + Peak - Centre)) < .02f) Tip = true;
                if (!Tip || !Sound(Paper)) return Fail(TEXT("Walking wick changed height"));
            }
            if (Angle == TEXT("keeper_drop") && (At >= 24) != (Name.Kind == TEXT("lost_name")))
                return Fail(TEXT("A dropped name still follows its carrier"));
            if (Angle == TEXT("keeper_drop") && At >= 24 &&
                (Scene.Local()->Action != TEXT("down") || Scene.Local()->Live()))
                return Fail(TEXT("Drop study did not present the fallen fighter"));
            Scene.Bodies[1].Hp = 0;
            Paper.Reset();
            FShow End(Paper, Memory, Scene, nullptr, Vigil::Dt, Plane);
            End.KeeperLights();
            if (!Paper.Batches[Veil].Vertices.IsEmpty() || !End.Candidates.IsEmpty())
                return Fail(TEXT("Orphaned Keeper smoke after victory"));
        }
        {
            auto Scene = Rehearsal;
            Scene.Tick = 208;
            Scene.Camera = Vigil::World(3, 4, 1.75f);
            Scene.View = (-Scene.Camera).Rotation();
            FShow View(Paper, Memory, Scene, nullptr, Vigil::Dt, 22);
            // Pale and shadowed wisps span the full height. The smoke itself
            // must remain soft and unlit against a dark or sunlit apse.
            for (int32 Index = 0; Index < 12; ++Index)
            {
                Paper.Reset();
                View.LampSmoke(Index, 12);
                if (!LowLamp(Index))
                {
                    if (!Paper.Batches[Veil].Vertices.IsEmpty())
                        return Fail(TEXT("Smoke issued from an unreachable lamp"));
                    continue;
                }
                uint32 Dark = 0, Bright = 0;
                const auto SootRGB = Glass(Soot, 1).Colour;
                const auto WhiteRGB = Glass(Porcelain, 1).Colour;
                for (const auto& Vtx : Paper.Batches[Veil].Vertices)
                {
                    const float U = (Vtx.Position.Z - View.Floor) / (659.8f - View.Floor);
                    if (U < 0 || U > 1.001f) continue;
                    const uint32 Mask = 1u << FMath::Clamp(int32(U * 16), 0, 15);
                    if (Vtx.Color.R == SootRGB.R && Vtx.Color.G == SootRGB.G && Vtx.Color.B == SootRGB.B)
                        Dark |= Mask;
                    if (Vtx.Color.R == WhiteRGB.R && Vtx.Color.G == WhiteRGB.G && Vtx.Color.B == WhiteRGB.B)
                        Bright |= Mask;
                }
                if (!Sound(Paper) || Dark != 65535 || Bright != 65535 || !Paper.Batches[Glow].Vertices.IsEmpty())
                    return Fail(TEXT("Keeper smoke has a gap or an emissive strip"));
            }
            FVigilField OilCast;
            OilCast.Start = 208; OilCast.End = 256; OilCast.X = -1.162f; OilCast.Z = .994f; OilCast.Tz = 7;
            for (int32 Tick : {207, 208, 232, 255, 256})
            {
                Scene.Tick = Tick; Paper.Reset();
                View.KeeperOil(OilCast);
                if (!Sound(Paper) || Paper.Batches[Solid].Vertices.IsEmpty() != (Tick < 208 || Tick >= 256))
                    return Fail(TEXT("Keeper oil detached from the release clock"));
            }
        }
    }
