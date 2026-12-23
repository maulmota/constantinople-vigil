// This runs in the ordinary native rule suite (including -nullrhi). Data are
// fed through the same geometry, emitter and budgeting paths as the live view.
bool FVigilEffects::Check(FString& Error)
{
    using namespace VigilFX;
    const auto Fail = [&](const TCHAR* Text) { Error = Text; return false; };
    const auto Sound = [](const FPacket& Packet)
    {
        for (const auto& Mesh : Packet.Batches)
        {
            if (Mesh.Dropped || Mesh.Vertices.Num() > 65532 || Mesh.Indices.Num() % 3) return false;
            if (Mesh.ReflectFrom < 0 || Mesh.ReflectFrom > Mesh.Indices.Num() || Mesh.ReflectFrom % 3) return false;
            if (Mesh.ReflectTo >= 0 && (Mesh.ReflectTo < Mesh.ReflectFrom || Mesh.ReflectTo > Mesh.Indices.Num() || Mesh.ReflectTo % 3))
                return false;
            for (const auto& Vtx : Mesh.Vertices)
            {
                const auto& UV = Vtx.TextureCoordinate[0];
                const auto& Params = Vtx.TextureCoordinate[1];
                if (Vtx.Position.ContainsNaN() || UV.ContainsNaN() || Params.ContainsNaN() ||
                    UV.X < 0 || UV.Y < 0 || UV.X > 1 || UV.Y > 1 || Params.Y < 0 || Params.Y > 1) return false;
            }
            for (const auto Index : Mesh.Indices)
                if (Index >= uint32(Mesh.Vertices.Num())) return false;
        }
        return true;
    };

    #include "VigilEffects.HourCheck.inl"
    #include "VigilEffects.PolishCheck.inl"
    #include "VigilEffects.BoonCheck.inl"
    #include "VigilEffects.DawnCheck.inl"
    #include "VigilEffects.ReadabilityCheck.inl"
    #include "VigilEffects.KeeperCheck.inl"
    #include "VigilEffects.GearCheck.inl"
    #include "VigilEffects.FidelityCheck.inl"
    #include "VigilEffects.AfterglowCheck.inl"
    #include "VigilEffects.ClarityCheck.inl"

    {
        // Camera movement is visual only. Preserve every collision test and
        // restore the original opaque silhouette when the shoulder clears.
        FVigilFrame Room;
        Room.LocalId = 20;
        Room.Camera = V(-400, 0, 220);
        Room.View = (-Room.Camera).Rotation();
        auto& Viewer = Room.Bodies.AddDefaulted_GetRef();
        Viewer.Id = Room.LocalId; Viewer.Kind = TEXT("martim"); Viewer.Radius = .43f;
        auto& Ally = Room.Bodies.AddDefaulted_GetRef();
        Ally.Id = 30; Ally.Kind = TEXT("toxotes"); Ally.X = -5;
        FState CoverState;
        FPacket Cover;
        for (const int32 Quality : {0, 3})
        {
            Room.Quality = Quality;
            FShow Cut(Cover, CoverState, Room, nullptr, Vigil::Dt, 22);
            const V StoneFoot(-200, 0, 23.6);
            float Previous = 0;
            for (int32 Y = 0; Y <= 230; Y += 4)
            {
                const float See = Fracture::ColumnSight(Cut, StoneFoot + South * Y, 78);
                if (See < Previous || See - Previous > .097f)
                    return Fail(TEXT("Porphyry column faded discontinuously across the shoulder"));
                Previous = See;
            }
            if (Previous < .999f || Fracture::ColumnSight(Cut, Room.Camera, 78) != 0 ||
                Fracture::ColumnSight(Cut, StoneFoot + Up * 440, 78) != 1 ||
                Fracture::ColumnSight(Cut, V(100, 0, 23.6), 78) != 1)
                return Fail(TEXT("Column altitude or far-side clearance"));
            Cover.Reset();
            Cut.Column(StoneFoot, 78, 0, 1, 91);
            int32 Exposed = 0;
            for (const auto& Vertex : Cover.Batches[Veil].Vertices)
                if (Vertex.Position.Z > 72)
                {
                    ++Exposed;
                    if (Vertex.TextureCoordinate[1].Y > .031f)
                        return Fail(TEXT("Opaque porphyry still covers the player"));
                }
            if (!Sound(Cover) || !Cover.Batches[Solid].Vertices.IsEmpty() || Exposed < 40)
                return Fail(TEXT("Occluding column missing its translucent silhouette"));
            Cover.Reset();
            Cut.Column(StoneFoot + South * 250, 78, 0, 1, 91);
            if (!Sound(Cover) || Cover.Batches[Solid].Vertices.Num() < 200)
                return Fail(TEXT("A remote fighter faded local cover"));
        }
    }

    {
        FVigilFrame GlassScene;
        GlassScene.Camera = V(0, 0, 202);
        GlassScene.View = FRotator::ZeroRotator;
        auto& Sentinel = GlassScene.Bodies.AddDefaulted_GetRef();
        Sentinel.Id = 17; Sentinel.Kind = TEXT("bronze_sentinel");
        Sentinel.Z = 7.3f; Sentinel.Height = 2.2f; Sentinel.Radius = .74f;
        FState GlassState;
        GlassState.Report = false;
        FPacket PanelData;
        for (int32 Quality = 0; Quality < 4; ++Quality)
        {
            PanelData.Reset();
            GlassScene.Quality = Quality;
            FShow Ward(PanelData, GlassState, GlassScene, nullptr, Vigil::Dt, 0.f);
            const V Base = Ward.Ground(V::ZeroVector);
            Ward.Glasswork(Base, East, South, 500, 500, .9f, 1, true);
            const FBatch& Windows = PanelData.Batches[Veil];
            if (!Sound(PanelData) || Windows.Vertices.Num() != 1904 || Windows.Indices.Num() != 7776 ||
                PanelData.Batches[Glow].Vertices.Num() > 4000 || Ward.Candidates.Num() != 1)
                return Fail(TEXT("Thekla dome lost a course, exceeded its budget or changed its light count"));
            bool ClearAtFoe = false, RichAtSide = false;
            for (const auto& Vertex : Windows.Vertices)
            {
                const FVector3f& Location = Vertex.Position;
                if (Location.Z < 30 || Location.Z > 156) continue;
                const float Alpha = Vertex.TextureCoordinate[1].Y;
                if (Location.X > 470 && FMath::Abs(Location.Y) < 6 && Alpha < .08f) ClearAtFoe = true;
                if (Location.Y > 470 && FMath::Abs(Location.X) < 6 && Alpha > .34f) RichAtSide = true;
            }
            if (!ClearAtFoe || !RichAtSide)
                return Fail(TEXT("Thekla enamel must thin in front of an ordinary enemy and retain colour beside it"));
            PanelData.Reset();
            Ward.Glasswork(Base, East, South, 500, 500, .28f, 1, true);
            if (!Sound(PanelData) || Windows.Vertices.IsEmpty() || Windows.Vertices.Num() >= 1904)
                return Fail(TEXT("Thekla casting rows"));
            PanelData.Reset();
            Ward.Glasswork(Base, East, South, 500, 85, .75f, .17f, true);
            if (!Sound(PanelData) || Windows.Indices.Num() != 7776)
                return Fail(TEXT("Echo collapsing shell"));
            PanelData.Reset();
            Ward.Glasswork(Base + Up * 103, South, Up * 1.16, 66, 12, .17f, 1, false);
            if (!Sound(PanelData) || Windows.Vertices.Num() != 736 || Windows.Indices.Num() != 1056)
                return Fail(TEXT("Thekla six-rank hand ward"));
        }
    }

    FVigilFrame Frame;
    Frame.Phase = TEXT("wave"); Frame.State = TEXT("drowned"); Frame.Tick = 100;
    Frame.Camera = Vigil::World(-2, -8, 2.2f); Frame.View = (V(0, 0, 100) - Frame.Camera).Rotation();
    Frame.LocalId = 1; Frame.Quality = 3;
    FState State;
    State.Report = false;
    State.Clock = 1;
    auto& W = Frame.Warnings.AddDefaulted_GetRef();
    W.Tick = 83; W.Lands = 117; W.Move = TEXT("chariot_charge"); W.Shape = TEXT("line"); W.Red = true;
    W.X = -5; W.Z = 3; W.Length = 10; W.Width = 1.4f; W.Yaw = UE_HALF_PI;
    const FThreat Line(W, 9, Frame.Tick);
    if (!Line.Inside(Vigil::World(3, 3.69f), 0) || Line.Inside(Vigil::World(3, 3.71f), 0)
        || Line.Inside(Vigil::World(-5.1f, 3), 0) || Line.Inside(Vigil::World(5.1f, 3), 0)
        || FMath::Abs(Line.Progress - .5f) > 1.e-4f)
        return Fail(TEXT("Red line width, yaw, end caps and timing"));
    const auto Previous = W;
    auto& Fan = Frame.Warnings.Add_GetRef(Previous);
    Fan.Shape = TEXT("arc"); Fan.Length = 0; Fan.Angle = 95; Fan.Radius = 4;
    const FThreat Arc(Fan, 9, Frame.Tick);
    if (!Arc.Inside(Vigil::World(-3, 4.9f), 0) || Arc.Inside(Vigil::World(-3, 5.3f), 0)
        || Arc.Inside(Vigil::World(-.99f, 3), 0) || Arc.Inside(Vigil::World(-8, 3), 0))
        return Fail(TEXT("Arc half-angle and cover space"));
    auto& Ring = Frame.Warnings.AddDefaulted_GetRef();
    Ring.By = 9; Ring.Shape = TEXT("ring"); Ring.Move = TEXT("column");
    Ring.Tick = 20; Ring.Lands = 109; Ring.X = 3; Ring.Z = 3; Ring.Radius = 2.25f; Ring.Red = true;
    const FThreat Disk(Ring, 9, Frame.Tick);
    if (!Disk.Inside(Vigil::World(3, 1), 0) || Disk.Inside(Vigil::World(3, .7f), 0))
        return Fail(TEXT("Column landing radius"));

    FPacketPtr P = State.BeginPacket();
    FShow Initial(*P, State, Frame, nullptr, Vigil::Dt);
    Initial.Draw();
    if (Initial.Warnings.Num() != 3 || P->Batches[Veil].Indices.IsEmpty() || P->Batches[Glow].Indices.IsEmpty() || !Sound(*P))
        return Fail(TEXT("Incoming lines, fan and falling column"));
    const int32 Published = P->Batches[Veil].Indices.Num();
    auto Other = State.BeginPacket();
    if (P == Other || P->Batches[Veil].Indices.Num() != Published)
        return Fail(TEXT("Published packet changed before render thread retirement"));

    {
        FPacket Drawing;
        FShow Mosaic(Drawing, State, Frame, nullptr, Vigil::Dt);
        Mosaic.Warning(Line);
        const auto& Ink = Drawing.Batches[Veil].Vertices;
        // Test the actual centrelines of the tessellated V strokes and
        // second rim, even if the layer's taper/softness changes.
        const auto HasInk = [&](double AlongCm, double Inset)
        {
            const V Target = Line.P + Line.Facing * AlongCm + Side(Line.Facing) * (Inset - Line.Width);
            for (int32 I = 0; I + 3 < Ink.Num(); I += 4)
            {
                const V A = (V(Ink[I].Position) + V(Ink[I + 3].Position)) * .5;
                const V B = (V(Ink[I + 1].Position) + V(Ink[I + 2].Position)) * .5;
                if (Target.Equals(A, .012) || Target.Equals(B, .012)) return true;
            }
            return false;
        };
        if (!HasInk(22.5, 24.5) || !HasInk(67.5, 24.5) || !HasInk(8.8, 8.8) || !Sound(Drawing))
            return Fail(TEXT("Nave inlay repeat, apex or double danger rim"));
        FThreat Guardable = Line;
        Guardable.Red = false;
        Drawing.Reset();
        Mosaic.Warning(Guardable);
        if (HasInk(8.8, 8.8) || !HasInk(22.5, 24.5))
            return Fail(TEXT("Guardable lane gained a forbidden guard rim"));
    }

    {
        FVigilFrame Gallery;
        Gallery.Phase = TEXT("wave"); Gallery.Tick = 62;
        auto& Model = Gallery.Bodies.AddDefaulted_GetRef();
        Model.Kind = TEXT("porphyry_empress"); Model.Id = 7;
        Model.X = .84f; Model.Z = 1.31f;
        FPacket Drawing;
        FState Cache;
        for (const float WaterCm : {0.f, 9.f, 15.5f, 22.f})
            for (const V& Eye : {V(-580, 90, 191), V(612, 715, 347), V(-94, -827, 238)})
            {
                Gallery.State = WaterCm > 0 ? TEXT("drowned") : TEXT("ordinary");
                Gallery.Camera = Eye;
                Gallery.Quality = Eye.X > 0 ? 0 : 3;
                FShow Reflection(Drawing, Cache, Gallery, nullptr, Vigil::Dt, WaterCm);
                const V Root = Model.World(), Foot = Reflection.Ground(Root);
                const V Ray = Unit(Flat(Eye - Foot, 0));
                const double Depth = (Flat(Eye, 0) - Flat(Foot, 0)).Size();
                const auto ReflectedDistance = [&](double Height)
                {
                    return Depth * (Height + 1.94) / (Eye.Z - WaterCm + Height);
                };
                // Distortion is perpendicular to the ray. The centre crown
                // point and hem have exact, independently known projections.
                const double HemAt = ReflectedDistance(6.6);
                const double CrownAt = ReflectedDistance(Root.Z + 310. - WaterCm);
                Drawing.Reset();
                Model.Variant = 0;
                Reflection.QueenReflection(Model, Root, Foot, East);
                bool HemSeen = false, CrownSeen = false;
                for (const ELayer Layer : {Veil, Glow})
                    for (const auto& Vertex : Drawing.Batches[Layer].Vertices)
                    {
                        const V Surface(Vertex.Position);
                        if (FMath::Abs(Surface.Z - Foot.Z - .34) > .005)
                            return Fail(TEXT("Reflected Empress below or off the rendered tide plane"));
                        const double At = V::DotProduct(Surface - Foot, Ray);
                        HemSeen |= Layer == Veil && FMath::Abs(At - HemAt) < .01;
                        CrownSeen |= Layer == Glow && FMath::Abs(At - CrownAt) < .01;
                    }
                if (!HemSeen || !CrownSeen || !Sound(Drawing))
                    return Fail(TEXT("Reflected crown and hem do not match the eye and tide"));
                const int32 GoldCount = Drawing.Batches[Glow].Indices.Num();
                Drawing.Reset();
                Reflection.Draw();
                if (Drawing.Batches[Glow].ReflectFrom < GoldCount || !Sound(Drawing))
                    return Fail(TEXT("Projected Empress was reflected a second time"));
                for (int32 Copy : {1, 2})
                {
                    Model.Variant = Copy;
                    Drawing.Reset();
                    Reflection.Candidates.Reset();
                    Reflection.QueenReflection(Model, Root, Foot, East);
                    if (!Drawing.Batches[Veil].Vertices.IsEmpty() || !Drawing.Batches[Glow].Vertices.IsEmpty() ||
                        !Reflection.Candidates.IsEmpty())
                        return Fail(TEXT("An Empress double casts the true gold image or lamp"));
                }
            }
    }

    {
        // During the Drowned entrance the creature is still a reflection.
        // The entry ripple remains visible, but the marks and weapon stay down.
        FVigilFrame Stage;
        Stage.Phase = TEXT("wave"); Stage.State = TEXT("drowned"); Stage.Tick = 147;
        auto& Queen = Stage.Bodies.AddDefaulted_GetRef();
        Queen.Kind = TEXT("porphyry_empress"); Queen.Id = 19;
        Queen.Act(100, TEXT("spawn"), 120); Queen.Conditions = VigilCondition::Marked;
        FState Entrance;
        FPacket Drawing;
        FShow EntranceFX(Drawing, Entrance, Stage, nullptr, Vigil::Dt);
        EntranceFX.Body(Queen);
        if (Entrance.Trails.Num() || Drawing.Batches[Glow].Vertices.Num())
            return Fail(TEXT("Floating effects gave away a submerged spawn"));
        FVigilEvent Entry;
        Entry.Type = TEXT("spawn"); Entry.By = Queen.Id;
        EntranceFX.Event(Entry);
        if (Entrance.Signs.IsEmpty()) return Fail(TEXT("Missing Drowned entry warning"));
        ++Stage.Tick;
        EntranceFX.Body(Queen);
        if (Entrance.Trails.Num() != 1 || Drawing.Batches[Glow].Vertices.IsEmpty())
            return Fail(TEXT("Missing actor effects on emergence"));

        Queen.Act(146, TEXT("sunder"), 1, 20, 30);
        Queen.Conditions = 0; Queen.Variant = 1;
        Entrance.Clear(); Drawing.Reset();
        EntranceFX.Event(Entry);
        EntranceFX.Body(Queen);
        EntranceFX.SplashAt(Queen, Queen.World(), East, true);
        if (Entrance.Signs.Num() || Entrance.Fragments.Num() || Drawing.Batches[Glow].Vertices.Num())
            return Fail(TEXT("Empress double revealed by an extra splash or gold reflection"));
        FVigilEvent Branch;
        Branch.Type = TEXT("impact"); Branch.Move = TEXT("vein"); Branch.By = Queen.Id;
        Branch.X = 1.2f; Branch.Z = 1.6f; Branch.Radius = .81f;
        EntranceFX.Event(Branch);
        if (Entrance.Signs.Num() != 1 || !Entrance.Signs[0].Facing.Equals(V(.8, -.6, 0), .0001))
            return Fail(TEXT("Empress vein drifted away from its outer warning ray"));
        Entrance.Signs[0].Age = .25f;
        EntranceFX.Sign(Entrance.Signs[0]);
        if (!Sound(Drawing) || Drawing.Batches[Solid].Vertices.Num() < 48 || Drawing.Batches[Glow].Vertices.IsEmpty())
            return Fail(TEXT("Missing facets or molten seam on rising stone"));
    }

    {
        // Settled leaf must stop rotating even as the water draws down.
        FVigilFrame Stage;
        FState Debris;
        FPacket Rest;
        FShow Contact(Rest, Debris, Stage, nullptr, Vigil::Dt, 12.f);
        Contact.Emit(EFragment::Leaf, V(200, 0, Contact.Floor + .03f), V(35, 0, -15), Gold, 2, .86f);
        Contact.UpdateFragments();
        const auto& Leaf = Rest.Batches[Solid].Vertices;
        if (Leaf.Num() != 4 || Debris.Fragments.Num() != 1 || Debris.Fragments[0].LandedAt < 0)
            return Fail(TEXT("Gold leaf failed to settle on contact"));
        const auto Corner = Leaf[0].Position;
        Rest.Reset();
        FShow Receding(Rest, Debris, Stage, nullptr, Vigil::Dt, 10.f);
        Receding.UpdateFragments();
        if (Leaf.Num() != 4 || !Leaf[0].Position.Equals(Corner - FVector3f(0, 0, 2), 1.e-4f))
            return Fail(TEXT("Settled leaf spun in place or floated above receding water"));
    }

    {
        FVigilFrame River;
        River.State = TEXT("burning"); River.Phase = TEXT("wave"); River.Tick = 1200;
        auto& Zone = River.Fields.AddDefaulted_GetRef();
        Zone.Id = 91; Zone.Kind = TEXT("burning_river"); Zone.R = .7f; Zone.Z = -5;
        Zone.Warn = 1080; Zone.Start = 1170; Zone.End = Zone.Until = 1410;
        FShow Burning(*Other, State, River, nullptr, Vigil::Dt);
        Burning.Draw();
        const auto& VeilMesh = Other->Batches[Veil];
        if (Burning.Warnings.Num() != 1 || !Burning.Warnings[0].ActiveRiver ||
            !Burning.Warnings[0].Inside(Vigil::World(11, -5.63f), 0) ||
            Burning.Warnings[0].Inside(Vigil::World(11, -5.81f), 0) ||
            VeilMesh.Indices.IsEmpty() || VeilMesh.ReflectTo != 0 || !Sound(*Other))
            return Fail(TEXT("Burning lane must be marked through its full damage window without reflected graphics"));
        const auto JetAlpha = [&](FShow& Effect)
        {
            const int32 First = VeilMesh.Vertices.Num();
            const V Origin = Vigil::World(-7, -5);
            Effect.Jet(Origin, Origin - South * 146 + Up * 117, -South, 900, 4, 1, .63f);
            float Peak = 0;
            for (int32 I = First; I < VeilMesh.Vertices.Num(); ++I)
                Peak = FMath::Max(Peak, VeilMesh.Vertices[I].TextureCoordinate[1].Y);
            return Peak;
        };
        const float Dimmed = JetAlpha(Burning);
        River.Tick = Zone.End;
        FShow Expired(*Other, State, River, nullptr, Vigil::Dt);
        if (!Expired.Warnings.IsEmpty()) return Fail(TEXT("Expired river still marked"));
        if (Dimmed <= .01f || Dimmed > .1f || JetAlpha(Expired) < .9f)
            return Fail(TEXT("Wildfire obscures the burning lane or stays dim after it expires"));
        // The jet bends in mid-air, then spreads onto the floor. A gap in
        // position or UV at either join would make a bright horizontal cut.
        for (bool FloorBed : {false, true})
        {
            for (float Curl : {-.58f, 0.f, .58f})
            {
                Other->Reset();
                const V Base = Expired.Ground(V::ZeroVector, FloorBed ? 0.f : 32.f);
                Expired.Flame(Base, 97.f, 125.f, 1.67f, 1.f, 2.f, East * 55, .49f, FloorBed, Curl);
                const auto& Plume = Other->Batches[Veil].Vertices;
                const int32 Rows = 1 + int32(FloorBed) + int32(Curl != 0);
                if (!Sound(*Other) || Plume.Num() != Rows * 4)
                    return Fail(TEXT("Jet changed the folding budget or emitted invalid geometry"));
                for (int32 J = 4; J < Plume.Num(); J += 4)
                {
                    for (int32 K = 0; K < 2; ++K)
                    {
                        const auto& Last = Plume[J - 1 - K];
                        const auto& Next = Plume[J + K];
                        if (!Last.Position.Equals(Next.Position, .001f) ||
                            Last.TextureCoordinate[0].X != Next.TextureCoordinate[0].X ||
                            Last.TextureCoordinate[0].Y != Next.TextureCoordinate[0].Y)
                            return Fail(TEXT("A seam opened across the projected fuel"));
                    }
                }
                for (const auto& Vertex : Plume)
                    if (Vertex.Position.Z < Expired.Floor) return Fail(TEXT("Projected fuel beneath the floor"));
            }
        }
    }

    {
        FVigilFrame Team;
        Team.LocalId = 1; Team.Phase = TEXT("wave");
        auto& Me = Team.Bodies.AddDefaulted_GetRef();
        Me.Id = 1; Me.Kind = TEXT("martim");
        auto& Ally = Team.Bodies.AddDefaulted_GetRef();
        Ally.Id = 2; Ally.Kind = TEXT("varangian");
        FState Cache;
        FPacket Drawing;
        FShow Party(Drawing, Cache, Team, nullptr, Vigil::Dt);
        Party.PartyMarker();
        if (Drawing.Batches[Veil].Vertices.Num() || Drawing.Batches[Glow].Vertices.Num())
            return Fail(TEXT("A unique fighter should not have an identification ring"));
        Ally.Kind = TEXT("martim");
        Party.Draw();
        for (int32 Layer : {int32(Veil), int32(Glow)})
        {
            const auto& Mesh = Drawing.Batches[Layer];
            if (!Mesh.ReflectFrom || Mesh.ReflectFrom != Mesh.ReflectTo)
                return Fail(TEXT("Duplicate fighter needs one local marker clear of the mirror"));
        }
        Drawing.Reset();
        FVigilEvent Jet;
        Jet.Type = TEXT("hit"); Jet.Weight = TEXT("heavy"); Jet.Element = TEXT("fire");
        Jet.Move = TEXT("jet_3"); Jet.Material = TEXT("water"); Jet.Y = 1.2f; Jet.Dz = 1;
        for (int32 I = 0; I < 3; ++I) Party.Event(Jet);
        int32 Bursts = 0, Drops = 0;
        for (const auto& Effect : Cache.Signs)
        {
            if (Effect.Kind == ESign::Pressure) return Fail(TEXT("Water sheet hid the jet impact"));
            Bursts += Effect.Kind == ESign::Sear;
        }
        for (const auto& Particle : Cache.Fragments) Drops += Particle.Kind == EFragment::Splash;
        Party.UpdateSigns();
        if (Bursts != 3 || Drops > 24 || !Sound(Drawing) || Drawing.Batches[Veil].Vertices.IsEmpty())
            return Fail(TEXT("Overlapping jet contacts must retain their flame colour"));
    }

    {
        FVigilFrame Range;
        FState Motion;
        FPacket Drawing;
        FVigilShot Arrow;
        Arrow.Id = 81; Arrow.Kind = TEXT("arrow"); Arrow.Y = 1.15f; Arrow.Vz = 36;
        auto& Flight = Motion.Flights.FindOrAdd(Arrow.Id);
        Flight.Start = V(85, -12, 147);
        Flight.Offset = Flight.Start - Vigil::World(0, .3f, Arrow.Y);
        Flight.Born = 0;
        for (int32 I = 0; I < 9; ++I)
        {
            Arrow.Z = .3f + I * .6f;
            const V Before = Flight.Position;
            FShow First(Drawing, Motion, Range, nullptr, Vigil::Dt);
            First.Travel(Arrow);
            const V After = Flight.Position;
            Motion.Clock += .009f;
            FShow Repeated(Drawing, Motion, Range, nullptr, .009f);
            Repeated.Travel(Arrow);
            if ((I == 0 && !After.Equals(Flight.Start, .001)) || After.X <= Before.X ||
                !After.Equals(Flight.Position, .001) || !Flight.Dir.IsNormalized())
                return Fail(TEXT("A repeated simulation tick bent the projectile trail"));
        }
        if (!Flight.Position.Equals(Vigil::World(0, Arrow.Z, Arrow.Y), .001))
            return Fail(TEXT("Projectile did not converge to the simulated flight path"));
    }

    {
        FVigilFrame Yard;
        Yard.Phase = TEXT("wave"); Yard.Practice = TEXT("practice_post"); Yard.LocalId = 1;
        Yard.Bodies.Reserve(2);
        auto& Student = Yard.Bodies.AddDefaulted_GetRef();
        Student.Id = 1; Student.Kind = TEXT("martim");
        auto& Post = Yard.Bodies.AddDefaulted_GetRef();
        Post.Id = 2; Post.Kind = Yard.Practice; Post.Z = 12.5f; Post.Height = 1.82f;
        FState Cache;
        FPacket Drawing;
        FShow Rehearsal(Drawing, Cache, Yard, nullptr, Vigil::Dt);
        for (bool Overhead : {false, true})
        {
            FVigilBody Drill = Post;
            FTrack Arm;
            Drill.Act(0, Overhead ? TEXT("post_overhead") : TEXT("post_sweep"), Overhead ? 84 : 72, Overhead ? 1 : 9, 84);
            const V Axle = Drill.World(1.15f), End = Axle + East * 255;
            Rehearsal.PaddedArm(Drill, Arm, Axle, End, Drill.Windup, Overhead);
            if (Arm.Blade.Num() != 1 || !Arm.Blade[0].Tip.Equals(End, .01) ||
                Arm.Colour != (Overhead ? Danger : Pearl) || !Cache.Fragments.IsEmpty() || !Sound(Drawing))
                return Fail(TEXT("Defence post lost its padded end or faked an impact"));
            Drawing.Reset();
            Rehearsal.PaddedArm(Drill, Arm, Axle, End, Drill.Windup + Drill.Active, Overhead);
            if (!Drawing.Batches[Glow].Vertices.IsEmpty()) return Fail(TEXT("Post still signaling a folded arm"));
        }
        Rehearsal.Contacts(Post);
        if (Drawing.Batches[Veil].Vertices.Num() != 8)
            return Fail(TEXT("Practice post plinth contact"));
        FVigilEvent Blow;
        Blow.Type = TEXT("hit"); Blow.By = 1; Blow.Target = 2; Blow.Kind = Post.Kind;
        Blow.Z = Post.Z; Blow.Y = 1.27f; Blow.Dz = -1; Blow.Weight = TEXT("heavy"); Blow.Material = TEXT("wood");
        Rehearsal.Event(Blow);
        FVigilEvent Reward;
        Reward.Type = TEXT("loot"); Reward.By = 1;
        Rehearsal.Event(Reward);
        bool Straw = false, Splinter = false;
        for (const FFragment& Piece : Cache.Fragments)
        {
            Straw |= Piece.Kind == EFragment::Straw;
            Splinter |= Piece.Kind == EFragment::Splinter;
            if (Piece.Kind == EFragment::Ichor || Piece.Kind == EFragment::Loot || Piece.P.X < Post.World().X + 23)
                return Fail(TEXT("Practice target leaked blood, loot or buried debris"));
        }
        Rehearsal.UpdateFragments();
        if (!Straw || !Splinter || Drawing.Batches[Solid].Vertices.IsEmpty() || !Sound(Drawing))
            return Fail(TEXT("Missing straw and chips at practice target strike"));
        Yard.Phase = TEXT("choice");
        Yard.Events.Add(Blow);
        Drawing.Reset();
        FShow Cards(Drawing, Cache, Yard, nullptr, Vigil::Dt);
        Cards.Draw();
        if (!Drawing.Batches[Solid].Vertices.IsEmpty() || !Drawing.Batches[Veil].Vertices.IsEmpty() ||
            !Drawing.Batches[Glow].Vertices.IsEmpty() || !Cache.Fragments.IsEmpty() || !Cache.Signs.IsEmpty() ||
            !Cache.Flashes.IsEmpty() || !Cache.Trails.IsEmpty())
            return Fail(TEXT("Hidden fighter effects carried into intermission"));
    }

    {
        FVigilFrame Pool;
        Pool.Phase = TEXT("wave"); Pool.Camera = Vigil::World(0, -7, 2.2f);
        auto& Empress = Pool.Bodies.AddDefaulted_GetRef();
        Empress.Id = 6; Empress.Kind = TEXT("porphyry_empress"); Empress.Radius = .94f;
        FState Cache;
        FPacket Drawing;
        FShow FireBed(Drawing, Cache, Pool, nullptr, Vigil::Dt, 22.f);
        const V Point = Vigil::World(0, -1, .22f);
        if (FireBed.ClearView(Point, 23, true) > .01f || FireBed.ClearView(Point, 23) < .99f)
            return Fail(TEXT("Boss lost in fire or direct projectile obscured"));
        Empress.Variant = 1;
        if (FireBed.ClearView(Point, 23, true) > .01f ||
            FireBed.ClearView(Point + South * 170, 23, true) < .99f)
            return Fail(TEXT("Empress double fire clearance"));
        FireBed.Flame(Point, 79, 109, 3.f, 1, 2.33f, East * 12, .81f, true);
        const auto& Vertices = Drawing.Batches[Veil].Vertices;
        if (Vertices.Num() != 8 || Vertices[6].Position.Z <= 22 || Vertices[7].Position.Z <= 22 ||
            Vertices[3].Position != Vertices[4].Position || Vertices[2].Position != Vertices[5].Position ||
            Vertices[3].TextureCoordinate[0] != Vertices[4].TextureCoordinate[0] ||
            Vertices[2].TextureCoordinate[0] != Vertices[5].TextureCoordinate[0] || !Sound(Drawing))
            return Fail(TEXT("Broken flame seam or submerged wick"));
        Drawing.Reset();
        FireBed.Jet(Vigil::World(0, -6), Vigil::World(0, -4.6f, 1.17f), East, 900, 40, 1, .72f);
        bool Folded = false, Protected = false;
        for (const auto& Vertex : Vertices)
        {
            if (Vertex.Position.Z < 22)
                return Fail(TEXT("Wildfire lip clips the rendered tide"));
            Folded |= Vertex.Position.Z < 25;
            Protected |= Vertex.TextureCoordinate[1].Y < .14f && Vertex.Position.Z > 65;
        }
        if (!Protected || !Folded || !Sound(Drawing))
            return Fail(TEXT("Missing boss clearance or folded Wildfire lip"));
    }

    {
        FVigilFrame Bay;
        Bay.Phase = TEXT("wave"); Bay.Camera = Vigil::World(0, -7, 2.2f);
        FState Cache;
        FPacket Drawing;
        FShow Surf(Drawing, Cache, Bay, nullptr, Vigil::Dt, 9.f);
        for (const float Range : {7.f, 9.f})
        {
            FVigilBody Siphon;
            Siphon.Kind = TEXT("alchemist"); Siphon.Id = 1;
            Surf.Launch(Siphon, TEXT("brine"), V::ZeroVector, Up * 117, East, Range);
            if (Cache.Signs.IsEmpty() || Cache.Signs.Last().Radius != 100 * Range)
                return Fail(TEXT("Brine ignored replicated reach"));
            FSign Wash = Cache.Signs.Last();
            Wash.Age = .25f;
            for (ESign Form : {ESign::Brine, ESign::Splash})
            {
                Drawing.Reset();
                Wash.Kind = Form;
                if (Form == ESign::Splash) Wash.Radius = 153;
                Surf.Sign(Wash);
                int32 Fade = 0, Body = 0;
                for (const auto& Vertex : Drawing.Batches[Veil].Vertices)
                {
                    Fade += Vertex.TextureCoordinate[1].Y <= .001f;
                    Body += Vertex.TextureCoordinate[1].Y >= .08f;
                }
                if (Fade < 12 || Body < 12 || !Sound(Drawing))
                    return Fail(TEXT("Water sheets lost the tapered, translucent tips"));
            }
        }
        for (const float Range : {2.65f, 8.f})
        {
            Bay.Shots.Reset();
            for (int32 I : {-1, 0, 1})
            {
                auto& Dart = Bay.Shots.AddDefaulted_GetRef();
                const float Angle = FMath::DegreesToRadians(22.f * I);
                Dart.Kind = TEXT("bronze_wave"); Dart.Id = 12 + I; Dart.By = 1;
                Dart.Vx = 15 * Sin(Angle); Dart.Vz = 15 * Cos(Angle);
                Dart.X = Range * Sin(Angle); Dart.Z = Range * Cos(Angle);
            }
            Drawing.Reset();
            Surf.Travel(Bay.Shots[1]);
            const auto& Bronze = Drawing.Batches[Solid].Vertices;
            const int32 First = Bronze.Num();
            Surf.Travel(Bay.Shots[2]);
            bool Joined = false;
            for (int32 I = 0; I < First && !Joined; ++I)
                if (Bronze[I].Position.Z > 28)
                    for (int32 J = First; J < Bronze.Num(); ++J)
                        if (Bronze[I].Position.Equals(Bronze[J].Position, .02f)) { Joined = true; break; }
            if ((Range < 4) != Joined || First < 36 || !Sound(Drawing))
                return Fail(TEXT("Shipbreaker lost a bronze seam or bridged a real escape gap"));
        }
    }

    {
        // Reconstruct from the wire-visible field only. No animation,
        // target or local camera is allowed to move a released wake.
        FVigilFrame Dock;
        Dock.Phase = TEXT("wave");
        auto& Crest = Dock.Fields.AddDefaulted_GetRef();
        Crest.Id = 501; Crest.By = 31; Crest.Start = 73; Crest.End = Crest.Until = Crest.Start + 84;
        FState Cache;
        FPacket Drawing;
        for (int32 J = 0; J < 4; ++J)
        {
            auto& Fighter = Dock.Bodies.AddDefaulted_GetRef();
            Fighter.Id = 2 + J; Fighter.Kind = TEXT("martim");
        }
        for (int32 Setting = 0; Setting < 3; ++Setting)
        {
            Dock.State = Setting == 0 ? TEXT("gilded") : Setting == 1 ? TEXT("drowned") : TEXT("burning");
            const float Tide = Setting == 1 ? 22.f : 0.f;
            const float Yaw = Setting * 1.573f;
            const V Axis = Direction(Yaw), Port = -Side(Axis);
            Crest.X = -7 * Sin(Yaw); Crest.Z = -7 * Cos(Yaw);
            Crest.Tx = -Crest.X; Crest.Tz = -Crest.Z;
            const V Start = Vigil::World(Crest.X, Crest.Z);
            for (const int32 Hand : {-1, 1, 0})
            {
                Crest.Kind = Hand > 0 ? TEXT("sounder_port") : Hand < 0 ? TEXT("sounder_starboard") : TEXT("sounder_breaker");
                Crest.R = Hand ? 4.2f : 1.6f;
                for (const int32 Age : {0, 2, 15, 41, 63, 83, 84})
                {
                    Dock.Quality = Age & 3;
                    Dock.LocalId = 2 + (Age & 3);
                    Dock.Camera = Axis * 978 + Port * ((Age % 3 - 1) * 537) + Up * 238;
                    Dock.View = (-Dock.Camera).Rotation();
                    Dock.Tick = Crest.Start + Age;
                    const float Half = 100.f / 12;
                    const V Mid = Start + Axis * (Half * (2 * Age + 1));
                    for (int32 I = 0; I < Dock.Bodies.Num(); ++I)
                    {
                        const V Point = Mid + Port * (Hand ? Hand : 1) * (I * 110.f - 80.f);
                        Dock.Bodies[I].X = float(-Point.Y * .01); Dock.Bodies[I].Z = float(Point.X * .01);
                    }
                    Drawing.Reset();
                    FShow Crossing(Drawing, Cache, Dock, nullptr, Vigil::Dt, Tide);
                    if (Age == 84)
                    {
                        if (!Crossing.Warnings.IsEmpty()) return Fail(TEXT("Sounder wake lingered after travelling 14 m"));
                        continue;
                    }
                    if (Crossing.Warnings.Num() != (Hand ? 2 : 1)) return Fail(TEXT("Sounder dropped a rolling strip"));
                    const auto Covered = [&](const V& Point)
                    {
                        return Crossing.Warnings.ContainsByPredicate([&](const FThreat& T) { return T.Inside(Point, 0); });
                    };
                    if (Hand)
                    {
                        const V ToSide = Port * Hand;
                        if (!Covered(Mid + ToSide * 29) || Covered(Mid + ToSide * 31) || Covered(Mid + ToSide * 249) ||
                            !Covered(Mid + ToSide * 251) || Covered(Mid - ToSide * 421) || !Covered(Mid - ToSide * 419))
                            return Fail(TEXT("Sounder 2.2 m gate shifted, shrank or was mirrored"));
                    }
                    else if (Covered(Mid + Port * 161) || !Covered(Mid - Port * 159))
                        return Fail(TEXT("Sounder breaker width"));
                    if (!Covered(Mid) || Covered(Mid + Axis * 24) || Covered(Mid - Axis * 24))
                        return Fail(TEXT("Sounder crest drifted from this tick's swept contact"));
                    for (const auto& Wedge : Crossing.Warnings)
                    {
                        Crossing.Wake(Wedge, false);
                        Crossing.Wake(Wedge, true);
                    }
                    bool FoundInk = false, FoundLight = false;
                    for (const auto& Vertex : Drawing.Batches[Veil].Vertices)
                    {
                        const V Pos(Vertex.Position);
                        const double X = V::DotProduct(Pos - Mid, Port) * Hand;
                        if (Hand && X > 40 && X < 240) return Fail(TEXT("Lost clear water between the two forked banks"));
                        if (Pos.Z < Tide) return Fail(TEXT("Sounder wake below the rendered surface"));
                        const FColor Shade = Vertex.Color;
                        const int32 Luma = (54 * Shade.R + 183 * Shade.G + 19 * Shade.B) >> 8;
                        FoundInk |= Luma < 14 && Vertex.TextureCoordinate[1].Y > .92f;
                        FoundLight |= Luma > 168 && Vertex.TextureCoordinate[1].Y > .90f;
                    }
                    if (!FoundInk || (Hand && !FoundLight) || !Sound(Drawing))
                        return Fail(TEXT("Sounder lost monochrome separation, geometry bounds or budget"));
                }
            }
        }

        Dock.Quality = 3;
        Crest.Kind = TEXT("sounder_port"); Crest.R = 4.2f;
        Crest.X = 0; Crest.Z = -7; Crest.Tx = 0; Crest.Tz = 7;
        Dock.Bodies[0].X = 0; Dock.Bodies[0].Z = -4.25f;
        Dock.Tick = Crest.Start + 16;
        for (int32 Lane = 0; Lane < 2; ++Lane)
        {
            auto& Next = Dock.Warnings.AddDefaulted_GetRef();
            Next.Move = TEXT("sounder_starboard"); Next.By = Crest.By;
            Next.Tick = Crest.Start + 15; Next.Lands = Next.Tick + 75;
            Next.Shape = TEXT("line"); Next.Width = Lane ? 1.7f : 4.5f;
            Next.X = Lane ? -3.35f : 1.95f; Next.Z = Crest.Z; Next.Length = 14;
        }
        Drawing.Reset();
        FShow Pair(Drawing, Cache, Dock, nullptr, Vigil::Dt, 22);
        Pair.Draw();
        if (Pair.Warnings.Num() != 4 || !Sound(Drawing)) return Fail(TEXT("Paired Sounder wake and warning"));
        for (const FThreat& Lane : Pair.Warnings)
            if (!Lane.Rolling && (Lane.Length <= 0 || Lane.Length > 230))
                return Fail(TEXT("Second warning covers the first gate"));

        Dock.Warnings.Reset();
        Crest.Kind = TEXT("sounder_breaker"); Crest.R = 1.6f;
        // Launch between the pier's inner shoulder at -8.9 m and the
        // column at -6.6 m, then examine the surviving flanks beyond it.
        Crest.X = Crest.Tx = 14.6f; Crest.Z = -8; Crest.Tz = 6;
        // Keep a fighter on the exposed flank so the crest is still live.
        Dock.Bodies[0].X = 13.25f; Dock.Bodies[0].Z = -4.6f;
        Dock.Tick = Crest.Start + 20;
        Drawing.Reset();
        FShow Shelter(Drawing, Cache, Dock, nullptr, Vigil::Dt, 9);
        for (const FThreat& Lane : Shelter.Warnings) Shelter.Wake(Lane, true);
        if (Drawing.Batches[Veil].Vertices.IsEmpty()) return Fail(TEXT("Entire wake disappeared beside a pillar"));
        for (const auto& Vertex : Drawing.Batches[Veil].Vertices)
            if (FMath::Abs(Vertex.Position.Y + 1460) < 45)
                return Fail(TEXT("Sounder wake crossed the shadow of a protecting pillar"));
    }

    {
        FVigilFrame TestRange;
        TestRange.Phase = TEXT("wave"); TestRange.Camera = Vigil::World(0, -7, 2.2f);
        TestRange.Tick = 100;
        FState Cache;
        FPacket Drawing;
        auto& Wielder = TestRange.Bodies.AddDefaulted_GetRef();
        Wielder.Id = 1;
        FShow Workshop(Drawing, Cache, TestRange, nullptr, Vigil::Dt, 14);
        if (!FShow::BurningScript(TEXT("glyph_3"), 0) || !FShow::BurningScript(TEXT("palimpsest"), 1) ||
            FShow::BurningScript(TEXT("palimpsest"), .98f) || FShow::BurningScript(TEXT("glyph_1"), 1))
            return Fail(TEXT("Manuscript flame threshold does not match ignition"));
        // Inspect the physical projectile, including the narrow point and
        // the two opposing 2.6 cm feather tips of the seated crossbow model.
        Workshop.Quarrel(V(38, 0, 135), East, 38, 0x63727d, 0);
        float Rear = 100, Point = 0, Left = 0, RightEdge = 0;
        for (const auto& Vertex : Drawing.Batches[Solid].Vertices)
        {
            Rear = FMath::Min(Rear, Vertex.Position.X);
            Point = FMath::Max(Point, Vertex.Position.X);
            Left = FMath::Min(Left, Vertex.Position.Y);
            RightEdge = FMath::Max(RightEdge, Vertex.Position.Y);
        }
        if (FMath::Abs(Rear) > .001f || FMath::Abs(Point - 38) > .001f ||
            FMath::Abs(Left + 2.6f) > .001f || FMath::Abs(RightEdge - 2.6f) > .001f || !Sound(Drawing))
            return Fail(TEXT("Quarrel disagrees with the loaded crossbow"));
        for (bool Reflected : {false, true})
        {
            FTrack Stock;
            Wielder.Kind = Reflected ? TEXT("echo") : TEXT("toxotes");
            Wielder.EchoOf = TEXT("toxotes");
            Wielder.Act(90, TEXT("stock_strike"), 10, 6, 18);
            const V Shoe(82, 33, 102), Muzzle(48, -20, 155);
            Workshop.Trace(Wielder, Stock, Shoe, Muzzle, 10);
            if (Stock.Blade.Num() != 1 || !Stock.Blade[0].Tip.Equals(Shoe, .001))
                return Fail(TEXT("Crossbow strike followed the muzzle instead of the butt"));
        }
        Wielder.EchoOf = NAME_None;
        for (bool Hostile : {false, true})
        {
            Drawing.Reset();
            Workshop.FolioFan(V::ZeroVector, East, V(54, -9, 119), V(51, 21, 121), 1, Hostile);
            bool Middle = false, Port = false, Starboard = false;
            for (const auto& Vertex : Drawing.Batches[Veil].Vertices)
            {
                const V EdgePoint = Flat(V(Vertex.Position), 0);
                if (FMath::Abs(float(EdgePoint.Size()) - 135.f) > .02f)
                    return Fail(TEXT("Folio shove out of contact range"));
                Middle |= EdgePoint.X > 134.9;
                Port |= EdgePoint.Y < -127.6;
                Starboard |= EdgePoint.Y > 127.6;
            }
            if (!(Middle && Port && Starboard && Sound(Drawing)))
                return Fail(TEXT("Folio shove missed the centre or an edge"));
        }
        for (FName Set : {FName(TEXT("mattock")), FName(TEXT("crossbow")), FName(TEXT("codex"))})
        {
            Wielder.Kind = Set == TEXT("mattock") ? TEXT("martim") : Set == TEXT("crossbow") ? TEXT("toxotes") : TEXT("kandelaptes");
            Wielder.Build.WeaponSet = Set;
            Wielder.Charge = .91f;
            Wielder.Act(72, TEXT("charge"), 55);
            Drawing.Reset();
            Workshop.Body(Wielder);
            if (Drawing.Batches[Glow].Vertices.IsEmpty() || !Sound(Drawing))
                return Fail(TEXT("Alternate weapon charge materials"));
            if (Set == TEXT("codex"))
                for (const auto& Vertex : Drawing.Batches[Veil].Vertices)
                    if (Vertex.TextureCoordinate[0].Y < .5f) return Fail(TEXT("Codex retained a lit staff wick"));
        }
        for (int32 J = 0; J <= 1; ++J)
        {
            Wielder.Kind = J ? TEXT("echo") : TEXT("kandelaptes");
            FVigilField Page;
            Page.Id = 99 + J; Page.By = Wielder.Id; Page.Kind = TEXT("illuminate");
            Page.Start = 83; Page.Until = Page.End = 113; Page.R = 2.4f; Page.Z = 7;
            Drawing.Reset();
            Workshop.Field(Page);
            if (Drawing.Batches[Veil].Vertices.IsEmpty() || Drawing.Batches[Glow].Vertices.IsEmpty() || !Sound(Drawing))
                return Fail(TEXT("Illuminated Page did not resolve an allied or hostile field"));
            for (const auto& Vertex : Drawing.Batches[Veil].Vertices)
                if (Vertex.Position.Z < 14 || (J && V::Dist2D(V(Vertex.Position), Vigil::World(0, 7)) > 202))
                    return Fail(TEXT("Illuminated Page obscured the hostile rim or sank below the water"));
            const V Corner(Drawing.Batches[Veil].Vertices[0].Position);
            Wielder.X = 4;
            Drawing.Reset();
            Workshop.Field(Page);
            Wielder.X = 0;
            if (Drawing.Batches[Veil].Vertices.IsEmpty() ||
                !Corner.Equals(V(Drawing.Batches[Veil].Vertices[0].Position), .01))
                return Fail(TEXT("Illuminated Page moved with its caster"));
        }
        for (const FName Move : {FName(TEXT("mattock_heavy")), FName(TEXT("illuminate")), FName(TEXT("windlass"))})
        {
            Cache.Clear();
            Drawing.Reset();
            FVigilEvent Contact;
            Contact.Type = TEXT("impact"); Contact.By = Wielder.Id; Contact.Move = Move;
            Contact.Z = 1.65f; Contact.Radius = 2.4f; Contact.Power = .9f;
            Workshop.Event(Contact);
            if (Cache.Signs.IsEmpty()) return Fail(TEXT("Missing alternate weapon impact"));
            FSign Act = Cache.Signs[0];
            Act.Age = .31f * Act.Life;
            Workshop.Sign(Act);
            if (Drawing.Batches[Glow].Vertices.IsEmpty() || !Sound(Drawing))
                return Fail(TEXT("Alternate impact mesh or layer budget"));
        }
    }

    {
        FVigilFrame Forge;
        Forge.Phase = TEXT("wave"); Forge.Tick = 140;
        Forge.Camera = Vigil::World(0, -8, 2.2f); Forge.View = (V(0, 0, 100) - Forge.Camera).Rotation();
        auto& Smith = Forge.Bodies.AddDefaulted_GetRef();
        Smith.Id = 7; Smith.Kind = TEXT("bellfounder"); Smith.Height = 4.12f;
        Smith.Act(100, TEXT("foundry_echo"), 81, 6, 57);
        for (int32 J : {-1, 0, 1})
        {
            auto& Lane = Forge.Warnings.AddDefaulted_GetRef();
            Lane.By = Smith.Id; Lane.Shape = TEXT("line"); Lane.Move = Smith.Action;
            Lane.Length = 15; Lane.Width = 1.2f; Lane.Yaw = FMath::DegreesToRadians(42.f * J);
            Lane.Tick = 100; Lane.Lands = 181;
        }
        FState Cache;
        FPacket Drawing;
        FShow Chime(Drawing, Cache, Forge, nullptr, Vigil::Dt);
        FVigilEvent Strike;
        Strike.By = Smith.Id; Strike.Type = TEXT("spawn"); Strike.Kind = Smith.Kind;
        Chime.Event(Strike);
        bool Soot = false, Ember = false;
        for (const auto& Piece : Cache.Fragments)
        {
            Soot |= Piece.Kind == EFragment::Mist;
            Ember |= Piece.Kind == EFragment::Spark;
        }
        if (!Soot || !Ember || !Cache.Signs.IsEmpty())
            return Fail(TEXT("Bellfounder should arrive from a smoking furnace"));
        Cache.Clear();
        Strike.By = Smith.Id; Strike.Move = Smith.Action; Strike.Type = TEXT("bellOpen");
        Chime.Event(Strike);
        Chime.FoundryBody(Smith, 40);
        if (Drawing.Batches[Veil].Vertices.Num() < 200 || Drawing.Batches[Glow].Vertices.Num() < 128 ||
            !Sound(Drawing)) return Fail(TEXT("Bellfounder interruptible rim"));
        const auto& Band = Drawing.Batches[Veil].Vertices;
        const int32 Half = Band.Num() / 2;
        for (int32 I = Half; I < Band.Num(); I += 4)
        {
            const int32 Next = I + 4 == Band.Num() ? Half : I + 4;
            if (!Band[I + 1].Position.Equals(Band[Next].Position, .003f) ||
                !Band[I + 2].Position.Equals(Band[Next + 3].Position, .003f))
                return Fail(TEXT("Interruptible rim was divided into warning-like dashes"));
        }
        Drawing.Reset();
        for (const FThreat& Lane : Chime.Warnings) Chime.Warning(Lane);
        if (Chime.Warnings.Num() != 3 || Drawing.Batches[Glow].Vertices.IsEmpty() || !Sound(Drawing))
            return Fail(TEXT("Bellfounder missing second toll warning"));
        Strike.Type = TEXT("swing"); Strike.Move = TEXT("foundry_toll");
        Chime.Event(Strike);
        if (Cache.Signs.Num() != 1 || Cache.Signs[0].Kind != ESign::Toll)
            return Fail(TEXT("Bellfounder missing first shockwave"));
        Strike.Type = TEXT("bellSilenced"); Strike.Move = TEXT("foundry_echo");
        Chime.Event(Strike);
        Drawing.Reset();
        Chime.FoundryBody(Smith, 41);
        if (Chime.Warnings.Num() || Cache.Signs.Num() || Drawing.Batches[Glow].Vertices.Num() ||
            !Cache.Fragments.ContainsByPredicate([](const FFragment& Chip){ return Chip.Kind == EFragment::Flake; }))
            return Fail(TEXT("Bellfounder silencing left a warning or glowing rim"));
        Chime.UpdateFragments();
        Strike.Type = TEXT("swing");
        for (FName Move : {FName(TEXT("foundry_toll")), FName(TEXT("foundry_echo")), FName(TEXT("foundry_crush"))})
        {
            Strike.Move = Move; Chime.Event(Strike);
            if (Cache.Signs.IsEmpty()) return Fail(TEXT("Missing Bellfounder release"));
            FSign& Pulse = Cache.Signs.Last();
            Pulse.Age = .09f;
            Drawing.Reset();
            Chime.Sign(Pulse);
            if (Drawing.Batches[Glow].Vertices.IsEmpty() || !Sound(Drawing))
                return Fail(TEXT("Invalid Bellfounder release geometry"));
            Cache.Signs.Reset();
        }
    }

    {
        // A boon can release a shard less than 2 m from the player's last
        // muzzle. Neither a crit nor a parry should snap back to that tip.
        FVigilFrame Chamber;
        Chamber.Phase = TEXT("wave"); Chamber.Tick = 115; Chamber.LocalId = 1;
        auto& Caster = Chamber.Bodies.AddDefaulted_GetRef();
        Caster.Id = 1; Caster.Kind = TEXT("toxotes");
        FState Cache;
        FPacket Drawing;
        FShow Chords(Drawing, Cache, Chamber, nullptr, Vigil::Dt);
        auto& Track = Cache.Trails.FindOrAdd(1);
        Track.MuzzleAt = 0; Track.Muzzle = Vigil::World(0, 1.3f, 1.4f);
        FVigilEvent Shard;
        Shard.Type = TEXT("loose"); Shard.Kind = TEXT("glass_shard");
        Shard.By = 1; Shard.Y = 1.05f; Shard.Z = 2.38f; Shard.Dz = 1;
        for (FName Boon : {FName(TEXT("starfall")), FName(TEXT("clear_pane"))})
        {
            ++Shard.Projectile; Shard.Move = Boon;
            Shard.Target = Shard.Projectile > 1 ? 8 : 0;
            Chords.Event(Shard);
            const auto* Flight = Cache.Flights.Find(Shard.Projectile);
            if (!Flight || !Flight->Start.Equals(Vigil::World(Shard.X, Shard.Z, Shard.Y), .001) ||
                !Flight->Offset.IsNearlyZero() || Flight->Move != Boon || Flight->Seeking != (Shard.Target > 0))
                return Fail(TEXT("Chord shard snapped to a held weapon"));
            FVigilShot Shot;
            Shot.Id = Shard.Projectile; Shot.Kind = Shard.Kind; Shot.Z = 3.5f; Shot.Y = 1.05f; Shot.Vz = 22;
            Chords.Travel(Shot);
            FVigilEvent Land = Shard;
            Land.Type = TEXT("land"); Land.Z = Shot.Z; Land.Material = TEXT("glass");
            Chords.Event(Land);
        }
        Chords.Trails(); Chords.UpdateSigns();
        if (Drawing.Batches[Solid].Vertices.IsEmpty() || Drawing.Batches[Glow].Vertices.IsEmpty() || !Sound(Drawing))
            return Fail(TEXT("Missing glass chord flights"));

        Cache.Clear(); Drawing.Reset();
        FVigilEvent Current;
        Current.Type = TEXT("impact"); Current.By = Current.Target = 1; Current.Radius = .43f;
        Current.Move = TEXT("cool_blood");
        Chords.Event(Current);
        if (Cache.Signs.Num()) return Fail(TEXT("Cool Blood without stamina gain"));
        Current.Amount = 8;
        Chords.Event(Current);
        Current.Move = TEXT("undertow"); Current.Target = 0; Current.Z = 1.72f;
        Chords.Event(Current);
        Current.Type = TEXT("dodge"); Current.Move = TEXT("river_step");
        Chords.Event(Current);
        if (!Cache.Signs.ContainsByPredicate([](const FSign& S){ return S.Kind == ESign::Stream; }) ||
            !Cache.Signs.ContainsByPredicate([](const FSign& S){ return S.Kind == ESign::Undertow; }) ||
            !Cache.Signs.ContainsByPredicate([](const FSign& S){ return S.Kind == ESign::RiverStep; }))
            return Fail(TEXT("Missing stamina, undertow or empowered dash"));
        for (FSign& S : Cache.Signs) S.Age = .12f;
        Chords.UpdateSigns();
        if (Drawing.Batches[Glow].Vertices.IsEmpty() || !Sound(Drawing))
            return Fail(TEXT("Water boon geometry"));

        Cache.Clear(); Drawing.Reset();
        auto& Pond = Chamber.Fields.AddDefaulted_GetRef();
        Pond.Id = 6; Pond.By = 1; Pond.Kind = TEXT("water_echo"); Pond.Z = 4; Pond.R = 2.2f;
        Pond.Start = 100; Pond.End = Pond.Until = 130;
        Chords.Field(Pond);
        if (!Chords.Warnings.IsEmpty() || Drawing.Batches[Solid].Vertices.IsEmpty() ||
            Drawing.Batches[Veil].Vertices.IsEmpty() || !Sound(Drawing))
            return Fail(TEXT("Friendly water chord warning or missing bead"));
        Pond.End = Pond.Until = 160; Chamber.Tick = 130;
        Caster.Kind = TEXT("echo");
        auto& Undertow = Chamber.Warnings.AddDefaulted_GetRef();
        Undertow.Shape = TEXT("ring"); Undertow.Move = TEXT("undertow_echo"); Undertow.By = 1;
        Undertow.Z = Pond.Z; Undertow.Radius = Pond.R; Undertow.Tick = Pond.Start; Undertow.Lands = Pond.Until;
        FShow EnemyChords(Drawing, Cache, Chamber, nullptr, Vigil::Dt);
        Drawing.Reset();
        EnemyChords.Field(Pond);
        if (EnemyChords.Warnings.Num() != 1 || Drawing.Batches[Veil].Vertices.Num() ||
            Drawing.Batches[Glow].Vertices.IsEmpty() || !Sound(Drawing))
            return Fail(TEXT("Hostile and friendly water chord rims overlapped"));
        Chamber.Tick = Pond.Until;
        Drawing.Reset();
        EnemyChords.Field(Pond);
        if (Drawing.Batches[Glow].Vertices.Num()) return Fail(TEXT("Water chord remained after contact"));
        FVigilEvent Return;
        Return.Type = TEXT("impact"); Return.By = 1; Return.Radius = Pond.R; Return.Z = Pond.Z;
        for (FName Impact : {FName(TEXT("water_echo")), FName(TEXT("undertow_echo"))})
        {
            Return.Move = Impact;
            EnemyChords.Event(Return);
            if (Cache.Signs.IsEmpty() || Cache.Signs.Last().Kind != ESign::ReturnWater)
                return Fail(TEXT("Missing second water impact"));
            Cache.Signs.Last().Age = .14f;
            EnemyChords.Sign(Cache.Signs.Last());
        }
        if (Drawing.Batches[Veil].Vertices.IsEmpty() || Cache.Fragments.IsEmpty() || !Sound(Drawing))
            return Fail(TEXT("Broken water crown or missing droplets"));
    }

    // Hard cover uses the simulation's porphyry column. A gout behind it
    // would imply a direct damage path not present in the rules.
    auto& Pillar = Frame.Fields.AddDefaulted_GetRef();
    Pillar.Id = 301; Pillar.Start = 1; Pillar.Until = 119; Pillar.R = .78f;
    Pillar.Kind = TEXT("column"); Pillar.Z = 4;
    const float Clear = Initial.Sight(V::ZeroVector, 920, East);
    if (Clear < 310 || Clear > 338)
        return Fail(TEXT("Pillar failed to occlude a cone or telegraph"));
    int32 ID = 302;
    for (const TCHAR* Type : {TEXT("oil"), TEXT("fire"), TEXT("rain"), TEXT("dome"), TEXT("standard"),
                              TEXT("vespers"), TEXT("great_bell"), TEXT("wire"), TEXT("caltrops"), TEXT("tide")})
    {
        auto& Zone = Frame.Fields.AddDefaulted_GetRef();
        Zone.Id = ID++; Zone.By = 3; Zone.Kind = Type; Zone.Start = 14; Zone.Until = 147;
        Zone.R = Zone.Kind == TEXT("dome") ? 5 : 3;
        Zone.X = ID % 7 - 3.f; Zone.Z = ID % 5 - 3.f; Zone.Tz = 5;
        if (Zone.Kind == TEXT("oil")) Zone.Lit = 36;
    }
    const auto Populate = [&](FName Kind, FName Move)
    {
        auto& B = Frame.Bodies.AddDefaulted_GetRef();
        B.Id = Frame.Bodies.Num(); B.Kind = Kind; B.X = B.Id % 5 - 2; B.Z = B.Id % 7 - 3;
        B.Act(79, Move, 13, 47, 19);
    };
    Populate(TEXT("martim"), TEXT("shield_rush"));
    Populate(TEXT("toxotes"), TEXT("shot_3"));
    Populate(TEXT("kandelaptes"), TEXT("guard"));
    Populate(TEXT("varangian"), TEXT("keel_splitter"));
    Populate(TEXT("spatharios"), TEXT("mirror_guard"));
    Populate(TEXT("melodos"), TEXT("peal"));
    Populate(TEXT("alchemist"), TEXT("wildfire"));
    Populate(TEXT("chain_warden"), TEXT("anchor"));
    Populate(TEXT("porphyry_empress"), TEXT("vein"));
    Populate(TEXT("quadriga"), TEXT("furnace"));
    Populate(TEXT("marble_mourner"), TEXT("petrified"));
    Populate(TEXT("lamp_moth"), TEXT("enshroud"));
    Populate(TEXT("bronze_sentinel"), TEXT("chain_3"));
    Frame.Bodies.Last().Conditions = 4095;
    for (const TCHAR* Kind : {TEXT("arrow"), TEXT("cinder_arrow"), TEXT("glass_arrow"), TEXT("glass_shard"),
                              TEXT("great_fire"), TEXT("ember"), TEXT("fire_jet"), TEXT("fire_pot"),
                              TEXT("bronze_wave"), TEXT("light_furrow")})
    {
        auto& Shot = Frame.Shots.AddDefaulted_GetRef();
        Shot.Id = ID++; Shot.Kind = Kind; Shot.Y = 1.1f; Shot.Vz = 8; Shot.Power = .82f;
    }
    for (const TCHAR* Weight : {TEXT("perfect"), TEXT("guarded"), TEXT("execution")})
    {
        auto& E = Frame.Events.AddDefaulted_GetRef();
        E.Type = TEXT("hit"); E.By = 8; E.Target = 1; E.Weight = Weight;
        E.Material = TEXT("bronze"); E.Y = 1.2f; E.Dz = 1;
    }
    {
        auto& Dodge = Frame.Events.AddDefaulted_GetRef();
        Dodge.Type = TEXT("perfectDodge"); Dodge.By = 2;
        auto& Shatter = Frame.Events.AddDefaulted_GetRef();
        Shatter.Type = TEXT("shatter"); Shatter.By = 10; Shatter.Id = 2; Shatter.Kind = TEXT("quadriga");
        Shatter.Material = TEXT("bronze"); Shatter.Y = 3.69f; Shatter.Radius = 1.4f;
    }
    for (int32 Step = 0; Step < 12; ++Step)
    {
        Other->Reset();
        FShow Layer(*Other, State, Frame, nullptr, Vigil::Dt);
        Layer.Draw();
        if (!Sound(*Other) || Other->Batches[Solid].Indices.IsEmpty() || Other->Batches[Glow].Vertices.Num() < 500)
            return Fail(TEXT("Combined effects exceeded their budget, generated invalid geometry or are missing"));
        Frame.Events.Reset();
        Frame.Tick++; State.Clock += Vigil::Dt;
        for (auto& Shot : Frame.Shots) Shot.Z += Shot.Vz * Vigil::Dt;
    }
    if (State.Flights.Num() != 10 || State.Fragments.IsEmpty() || State.Trails.Num() != 13)
        return Fail(TEXT("Shot families, terrain or actor update skipped"));
    Frame.Bodies.Reset(); Frame.Fields.Reset(); Frame.Shots.Reset(); Frame.Warnings.Reset();
    // Advance beyond the longest one-shot, including the secondary ripples.
    for (int32 Step = 0; Step < 96; ++Step)
    {
        Other->Reset();
        FShow Layer(*Other, State, Frame, nullptr, .05f);
        Layer.Draw();
        if (!Sound(*Other)) return Fail(TEXT("Expired particle geometry"));
        Frame.Tick += 3; State.Clock += .05f;
    }
    if (State.Trails.Num() || State.Fields.Num() || State.Flights.Num() || State.Signs.Num() || State.Fragments.Num()
        || State.Flashes.Num() || Other->Batches[Glow].Vertices.Num() || Other->Batches[Solid].Vertices.Num())
        return Fail(TEXT("Effects or particles survived the encounter"));
    Error.Reset();
    return true;
}
