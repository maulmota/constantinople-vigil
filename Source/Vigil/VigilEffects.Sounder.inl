namespace VigilFX
{
    // Local +X in the pilot's frame points to port, opposite UE right.
    // The wider strip is always inboard of the open channel.
    static V ToGate(const FThreat& W)
    {
        return Side(W.Facing) * ((W.Move == TEXT("sounder_port")) == (W.Width > 150) ? -1. : 1.);
    }

    void FShow::PrepareWake(const FVigilField& Zone)
    {
        const V Origin = Ground(Vigil::World(Zone.X, Zone.Z), .92f);
        const V Target = Ground(Vigil::World(Zone.Tx, Zone.Tz), .92f);
        const float Run = float(V::Dist(Origin, Target));
        const int32 Ticks = Zone.Until - Zone.Start;
        if (Run < 1 || Ticks <= 0) return;
        const V Facing = Unit(Target - Origin);
        const V Port = -Side(Facing);
        const float Step = Run / Ticks;
        const int32 Age = Frame.Tick - Zone.Start;
        const float Near = FMath::Max(0.f, Age * Step - 15);
        const float Far = FMath::Min(Run, (Age + 1) * Step + 15);
        if (Far <= Near) return;

        // During the paired move a new windup begins while the first wave
        // is still in flight. Reveal its markings in the water already
        // passed, never across the opening that must be taken right now.
        for (FThreat& W : Warnings)
        {
            if (!W.Line || W.Rolling || W.By != Zone.By || !WakeMove(W.Move)) continue;
            if (W.Move == Zone.Kind) W.Length = 0;
            else W.Length = FMath::Min(W.Length, FMath::Max(0.f, Near - 61.f));
        }

        const bool Breaker = Zone.Kind == TEXT("sounder_breaker");
        const auto Lane = [&](float Low, float High)
        {
            if (High <= Low) return;
            const V Position = Origin + Port * ((Low + High) * .5f) + Facing * Near;
            FVigilWarning Shape;
            Shape.Move = Zone.Kind; Shape.Shape = TEXT("line"); Shape.Red = Breaker;
            Shape.By = Zone.By; Shape.Tick = Zone.Start; Shape.Lands = Zone.Until;
            Shape.Width = (High - Low) * .01f; Shape.Length = (Far - Near) * .01f;
            FThreat& W = Warnings.Emplace_GetRef(Shape, Floor + .92f, Frame.Tick);
            W.P = Position;
            W.Facing = Facing;
            W.Angle = FMath::Atan2(float(Facing.Y), float(Facing.X));
            W.TravelFrom = Near;
            W.Rolling = true;
        };
        const float Width = Zone.R * 100;
        if (Breaker) Lane(-Width, Width);
        else if (Zone.Kind == TEXT("sounder_port")) { Lane(-Width, 30); Lane(250, Width); }
        else { Lane(-Width, -250); Lane(-30, Width); }
    }

    // Low, broken lines of foam follow the attacking current, entirely
    // inside the guardable lane. The clear passage and pillar shadows
    // keep their real reflection. Age is the shared host clock, never the
    // render clock, so peers see the same advance at different frame rates.
    void FShow::Shoal(const FThreat& W)
    {
        const float Width = W.Width - 31;
        if (W.Length < 72 || Width <= 5) return;
        const V AlongLane = W.Facing, Sideways = Side(AlongLane);
        const float Clock = Frame.Tick * Vigil::Dt;
        const float Phase = Frac(Clock * (96.f / 132.f)) * 132.f;
        const int32 Cross = FMath::Clamp(FMath::CeilToInt(Width / 22), 3, 9);
        const float P = W.Progress;
        for (float Run = 34 + Phase; Run + 34 < W.Length; Run += 132)
        {
            const float Front = Sat((P * W.Length + 80 - Run) / 120);
            const float Fade = Sat((Run - 34) / 52) * Sat((W.Length - 34 - Run) / 61);
            const float Glint = Fade * (.23f + .49f * Front) * (.58f + .42f * P);
            if (Glint < .01f) continue;
            const float Seed = (Run - Phase) * .08f + W.Angle;
            V Last = V::ZeroVector;
            float Height = 0;
            bool Link = false;
            for (int32 J = 0; J <= Cross; ++J)
            {
                const float U = 2 * J / float(Cross) - 1;
                const float Eddy = Sin(U * 4.3f + Clock * 1.65f + Seed);
                const float Swell = Sin(U * 12.2f - Clock * 4.7f + Seed * .76f);
                const float D = Run + 9.8f * Eddy + 5.9f * Swell;
                const V Ray = W.P + Sideways * (Width * U);
                if (W.By && Sight(Ray, D + 17, AlongLane) < D + 16.9f) { Link = false; continue; }
                const V At = Ray + AlongLane * D;
                const float H = (1.f - Sq(U)) * (.23f + .77f * Sq(.5f + .5f * Swell));
                if (Link)
                {
                    Beam(Hot(0xb0edff, Glint, Ripple), Last, At, 32, 32, Height, H, true);
                    Beam(Hot(Pearl, Glint * .8f, Stroke), Last, At, 4.6f, 4.6f, Height, H, true);
                }
                Height = H; Last = At; Link = true;
            }
        }
    }

    void FShow::GateRail(const FThreat& W)
    {
        const V F = W.Facing, Gap = ToGate(W);
        const V Rail = W.P + Gap * (W.Width - 4);
        const float Run = Sight(Rail, W.Length, F);
        if (Run < 3) return;
        const FBrush Ink = Glass(0x100e18, .96f, .27f);
        const FBrush Light = Glass(Pearl, .99f, 1.27f);
        Beam(Ink, Rail - Gap * 2, Rail + F * Run - Gap * 2, 12, -1, 1, 1, true);
        Beam(Light, Rail, Rail + F * Run, 4.1f, -1, 1, 1, true);
        // A forked pennant repeats along both banks. Every mark remains
        // inside the dangerous strip and the open route stays unpainted.
        for (float Pos = 55; Pos + 23 < Run; Pos += 119)
        {
            const V Tip = Rail + F * Pos;
            const V Root = Tip - Gap * 37;
            for (int32 Pass = 0; Pass < 2; ++Pass)
            {
                const FBrush& Brush = Pass ? Light : Ink;
                const float Span = Pass ? 16.f : 22.f;
                const V Shoulder = Along(Root, Tip, .48f);
                Tri(Brush, Tip, Root - F * Span, Shoulder);
                Tri(Brush, Tip, Root + F * Span, Shoulder);
            }
        }
    }

    // W.P is the trailing edge of this tick's collision strip, including
    // the 15 cm sweep margin. Give the last fighter two more whole ticks
    // at full height, then collapse the aerated lip into the water. Use
    // every living ally, so changing client or crossing the channel never
    // hides a crest another fighter is about to meet.
    static float WakeStrength(const FVigilFrame& Scene, const FThreat& W)
    {
        float Behind = 0;
        bool HasCrew = false;
        for (const auto& Body : Scene.Bodies)
        {
            if (!Body.IsHero() || !Body.Live()) continue;
            const float Distance = float(V::DotProduct(W.P - Body.World(), W.Facing));
            if (Distance <= 36.f) return 1.f;
            if (!HasCrew || Behind > Distance) Behind = Distance;
            HasCrew = true;
        }
        return HasCrew ? 1.f - Ease(Sat((Behind - 36.f) / 114.f)) : 1.f;
    }

    void FShow::Wake(const FThreat& W, bool FloorOnly)
    {
        const float Strength = WakeStrength(Frame, W);
        if (Strength <= 0) return;
        auto& SurfaceVerts = Packet.Batches[Veil].Vertices;
        auto& SprayVerts = Packet.Batches[Glow].Vertices;
        const int32 SurfaceStart = SurfaceVerts.Num(), SprayStart = SprayVerts.Num();
        // A fixed sampling pitch across all quality levels protects
        // narrow slivers of cover. Every column tests its own longitudinal
        // ray against the very same obstacles that protect a fighter.
        const V F = W.Facing, X = -Side(F);
        const V Base = W.P - F * W.TravelFrom;
        const float Far = W.TravelFrom + W.Length;
        const bool Red = W.Red;
        const Tint Rim = Red ? Danger : Pearl;
        const Tint Dark = Red ? 0x401216 : 0x0d2634;
        const Tint Deep = Red ? 0xb51b20 : 0x276a81;
        const Tint Surf = Red ? 0xe94f32 : 0x7ac9db;
        const int32 N = FMath::Max(4, FMath::CeilToInt(2 * W.Width / 9.5f));
        const FBrush Ink = Glass(0x0d0a0d, .98f, .32f);
        const FBrush Foam = Glass(Rim, .94f, Red ? 1.18f : 1.29f);
        const FBrush Salt = Hot(Rim, Red ? 1.47f : 1.02f, Ripple);
        const V Gate = Red ? V::ZeroVector : ToGate(W);
        // Texture and geometry share the same transverse parameter. Each
        // strip samples one continuous piece of foam across its full span.
        // Repeating the atlas at every ray leaves a row of vertical seams.
        const auto SheetPart = [&](const FBrush& Brush, float First, float Last,
                                   const V& A, const V& B, const V& C, const V& D,
                                   float Top = 0.f, float Bottom = 1.f)
        {
            auto& Vertices = Packet.Batches[Brush.Layer].Vertices;
            const int32 Start = Vertices.Num();
            Patch(Brush, A, B, C, D, 1, 1, false, Top, Bottom);
            if (Start == Vertices.Num()) return;
            Vertices[Start].TextureCoordinate[0].X = Vertices[Start + 3].TextureCoordinate[0].X = Brush.UV(First, 0).X;
            Vertices[Start + 1].TextureCoordinate[0].X = Vertices[Start + 2].TextureCoordinate[0].X = Brush.UV(Last, 0).X;
        };
        struct FSection { V Foot, Toe, Face, Lip, Back; float Depth, UV; };
        struct FSurge { V Lip, Wash, Curl, Face, Toe, Foot; float UV, Eddy; bool Joined; };
        TArray<FSurge, TInlineAllocator<50>> Bank;
        FSection Prev{};
        bool Connected = false;
        for (int32 J = 0; J <= N; ++J)
        {
            const float U = J / float(N);
            const float Offset = W.Width * (U * 2 - 1);
            const V Ray = Base + X * Offset;
            const float Reach = Sight(Ray, Far, F);
            if (Reach <= W.TravelFrom + .75f) { Connected = false; continue; }
            const float Depth = Reach - W.TravelFrom;
            const V Foot = Ray + F * W.TravelFrom, Toe = Ray + F * Reach;
            const float Clock = Frame.Tick * Vigil::Dt;
            const float Swell = Sin(Offset * .032f - Clock * 7.7f);
            const float Break = Sin(Offset * .079f + Clock * 12.1f + Swell * .53f);
            const float Eddy = Sin(Offset * .178f - Clock * 15.6f + Swell * 1.9f + Break);
            const float Surge = .55f * Swell + .30f * Break + .15f * Eddy;
            const float H = (60 + 12 * Surge) * Sat(.52f + Depth / 33);
            const V Lip = Along(Foot, Toe, .65f + .16f * Surge) + Up * H;
            const V Face = Along(Foot, Toe, .73f + .15f * Break) + Up * (H * (.31f + .07f * Eddy));
            const V Back = Along(Foot, Toe, .18f + .10f * Surge) + Up * (H * .28f);
            const V Wash = Up * (12.1f + 4.f * Break + 4.7f * Eddy) - F * (7 + 4 * Surge);
            const V Curl = (Up - F * (.39f + .22f * Surge)) * (.89f + .36f * Eddy);
            const float UV = .045f + .91f * U;
            if (!FloorOnly) Bank.Add(FSurge{Lip, Wash, Curl, Face, Toe, Foot, UV, Eddy, Connected});
            if (Connected)
            {
                if (FloorOnly)
                {
                    // The floor pass follows all physical water. An opaque
                    // underprint here crops off the wave at a shallow view.
                    // Only the red breaker retains its double strike rail.
                    if (Red)
                    {
                        Beam(Ink, Prev.Toe - F * 5, Toe - F * 5, 11, -1, 1, 1, true);
                        Beam(Foam, Prev.Toe - F * 5, Toe - F * 5, 5, -1, 1, 1, true);
                        SheetPart(Salt, Prev.UV, UV, Prev.Toe - F, Toe - F, Toe - F * 9, Prev.Toe - F * 9);
                    }
                    if (Red && Depth > 18 && Prev.Depth > 18)
                        Beam(Foam, Prev.Toe - F * 14, Toe - F * 14, 3.6f, -1, 1, 1, true);
                    if (Red && J % 4 == 2 && Depth > 30)
                    {
                        const V Mid = Along(Foot, Toe, .39f);
                        for (int32 Sign : {-1, 1})
                        {
                            const V Arm = X * 11 + F * (9 * Sign);
                            Beam(Foam, Mid - Arm, Mid + Arm, 3.7f, -1, 1, 1, true);
                        }
                    }
                }
                else
                {
                    // A dark rolling hollow, a translucent shoulder and
                    // a torn pale comb give a readable profile from either side.
                    Patch(Glass(Dark, .77f, .62f), Prev.Foot, Foot, Toe, Prev.Toe);
                    Patch(Glass(Deep, .88f, .89f), Prev.Toe, Toe, Face, Prev.Face);
                    Patch(Glass(Deep, .66f, .73f), Prev.Face, Face, Lip, Prev.Lip);
                    SheetPart(Glass(Deep, .87f, 1.21f, Ripple), Prev.UV, UV, Prev.Face, Face, Lip, Prev.Lip, .12f, .69f);
                    SheetPart(Glass(Deep, .72f, .93f, Ripple), Prev.UV, UV, Prev.Lip, Lip, Back, Prev.Back, .69f, .91f);
                    Patch(Glass(Deep, .67f, .82f), Prev.Back, Back, Foot, Prev.Foot);
                    if (Break > .69f && J > 1 && J + 1 < N)
                        Beam(Hot(Red ? Copper : Moon, .49f, Ribbon), Lip, Along(Face, Prev.Face, .64f), 4, .32f, .87f, 0);
                    if (J > 1 && J + 1 < N && Strength > .68f && Chance(7))
                        Emit(EFragment::Splash, Lip, F * Between(93, 234) + Up * Between(59, 129),
                             Rim, Between(.91f, 2.6f) * Strength, .22f * Strength, 843);
                }
            }
            if (!Red && V::DotProduct(X * Offset, Gate) > W.Width - 1)
            {
                // Bracket the negative space at actual contact. The high
                // fork matches the pennant on the pilot's feathered oar.
                const V Mark = Lip - Gate * 7;
                if (FloorOnly)
                {
                    const V A = Foot - Gate * 7, B = Toe - Gate * 7;
                    Beam(Ink, A, B, 14, -1, 1, 1, true);
                    Beam(Foam, A, B, 6, -1, 1, 1, true);
                }
                else
                {
                    const V Pole = Along(Foot, Toe, .65f) - Gate * 7;
                    const V Cap = Mark + Up * 25;
                    Beam(Ink, Pole, Cap, 13, 11);
                    Beam(Foam, Pole, Cap, 5.3f, 4.7f);
                    const V Fin = Cap - Gate * 29;
                    const V Nick = Along(Cap, Fin, .48f);
                    Tri(Foam, Cap, Fin + Up * 6, Nick - Up * 5);
                    Tri(Foam, Cap - Up * 16, Fin - Up * 18, Nick - Up * 6);
                    Beam(Foam, Cap, Cap - Up * 16, 11, 9);
                    Lamp(Mark, Moon, .84f * Strength, 105);
                }
            }
            Prev = {Foot, Toe, Face, Lip, Back, Depth, UV};
            Connected = true;
        }
        // Blend the water, spindrift, dark edge and pale crest in whole
        // courses. Interleaving their translucent triangles by depth ray
        // clips the previous ray's foam into teeth at a grazing angle.
        // Omitted rays start a new run so no course can close a safe gap.
        for (int32 J = 1; J < Bank.Num(); ++J)
        {
            const auto& L = Bank[J - 1];
            const auto& R = Bank[J];
            if (!R.Joined) continue;
            // The plunging crest throws a skirt of aerated water against
            // the actual leading toe, over the full swept contact depth.
            // Anchor both courses to the same vertices. Vary their width
            // and froth along the crest rather than laying a straight rail.
            const auto Foaming = [&](const V& BaseL, const V& BaseR, float K)
            {
                const V A0 = Along(BaseL, L.Lip, .12f + .051f * L.Eddy);
                const V B0 = Along(BaseR, R.Lip, .12f + .051f * R.Eddy);
                SheetPart(Glass(Surf, .74f * K, 1.12f, Ripple), L.UV, R.UV,
                          A0, B0, BaseR, BaseL, .12f, .69f);
                SheetPart(Hot(Surf, .34f * K, Ripple), L.UV, R.UV,
                          Along(BaseL, A0, .65f), Along(BaseR, B0, .65f), BaseR, BaseL);
            };
            Foaming(L.Foot, R.Foot, .89f);
            Foaming(L.Toe, R.Toe, 1.f);
            const float Lace = Sat(.43f + .54f * L.Eddy + .28f * R.Eddy);
            if (Lace > .07f)
            {
                const V A1 = Along(L.Face, L.Lip, .39f - .33f * Lace);
                const V B1 = Along(R.Face, R.Lip, .42f - .23f * Lace);
                SheetPart(Glass(Surf, .63f * Lace, 1.26f, Ripple), L.UV, R.UV, L.Lip, R.Lip, B1, A1);
                Beam(Hot(Rim, .63f * Lace, Stroke), Along(A1, B1, .44f), Along(L.Toe, R.Toe, .78f),
                     3.1f, .4f, .83f, .05f);
            }
            const V A = L.Lip - Up * 6, B = R.Lip - Up * 6;
            SheetPart(Glass(Rim, .79f, 1.08f, Ripple), L.UV, R.UV,
                      A + L.Wash, B + R.Wash, B - R.Wash, A - L.Wash);
        }
        const auto Comb = [&](const FBrush& Brush, float Above, float Below)
        {
            for (int32 J = 1; J < Bank.Num(); ++J)
            {
                const auto& L = Bank[J - 1];
                const auto& R = Bank[J];
                if (!R.Joined) continue;
                SheetPart(Brush, L.UV, R.UV, L.Lip + L.Curl * Above, R.Lip + R.Curl * Above,
                          R.Lip - R.Curl * Below, L.Lip - L.Curl * Below);
            }
        };
        Comb(Ink, 1.9f, 3.7f);
        Comb(Foam, 2.82f, 2.23f);
        Comb(Salt, 5.9f, 4.2f);
        if (Strength < 1)
        {
            // Scale only vertices emitted by this strip, including the
            // fork and its reflection. Keep the toe seated on the mirror.
            const float Water = float(W.P.Z);
            for (int32 I = SurfaceStart; I < SurfaceVerts.Num(); ++I)
            {
                auto& Vertex = SurfaceVerts[I];
                Vertex.Position.Z = Water + Strength * (Vertex.Position.Z - Water);
                Vertex.TextureCoordinate[1].Y *= Strength;
            }
            for (int32 I = SprayStart; I < SprayVerts.Num(); ++I)
            {
                auto& Vertex = SprayVerts[I];
                Vertex.Position.Z = Water + Strength * (Vertex.Position.Z - Water);
                Vertex.TextureCoordinate[1].X *= Strength;
            }
        }
    }

    void FShow::SounderBody(const FVigilBody& B, int32 Age)
    {
        const V Root = B.World(), F = Direction(B.Yaw), Port = -Side(F);
        const bool Scull = B.Action == TEXT("sounder_scull");
        const bool Breaker = B.Action == TEXT("sounder_breaker");
        const int32 Open = B.Action == TEXT("sounder_port") ? 1 : B.Action == TEXT("sounder_starboard") ? -1 : 0;
        const int32 Elapsed = Age - B.Windup;
        const bool Live = Elapsed >= 0 && Elapsed < B.Active;
        const float Lift = Sat(Age / 18.f) * Sat((B.Active + 6 - Elapsed) / 6.f);
        const float Wind = Sat(float(Age) / FMath::Max(1, B.Windup));
        const float Speed = Sat(FMath::Sqrt(Sq(B.Vx) + Sq(B.Vz)) / 2.4f);
        const V Prow = Socket(B.Id, TEXT("bow"), Root + F * 139 + Up * 31);
        const V Bow = Ground(Prow, 1);
        for (int32 Hand : {-1, 1})
        {
            const V Outboard = Port * Hand;
            if (Speed > .05f)
            {
                const V Meet = Bow + Outboard * 72 - F * 79;
                const V End = Bow + Outboard * 114 - F * 219;
                Beam(Hot(Moon, .72f * Speed, Ripple), Bow, Meet, 5, 21, .42f, .86f, true);
                Beam(Hot(Sea, .68f * Speed, Ripple), Meet, End, 21, 1, .86f, 0, true);
                if (Chance(13 * Speed))
                    Emit(EFragment::Splash, Along(Bow, Meet, Rand()),
                         Outboard * Between(49, 116) - F * 95 + Up * 94, Moon, 1.43f, .37f, 668);
            }
            if ((!Scull && !Breaker && !Open) || Lift <= 0) continue;
            const bool Left = Hand > 0;
            const V Lock = Socket(B.Id, Left ? TEXT("lockL") : TEXT("lockR"), Root + Outboard * 82.5 + F * 18 + Up * 104);
            const V Tip = Socket(B.Id, Left ? TEXT("bladeL") : TEXT("bladeR"), Root + F * 131.590272 + Outboard * 260);
            const V Heel = Socket(B.Id, Left ? TEXT("heelL") : TEXT("heelR"), Along(Lock, Tip, .67f) - Up * 9.2);
            const V Ridge = Socket(B.Id, Left ? TEXT("ridgeL") : TEXT("ridgeR"), Along(Lock, Tip, .677f) + Up * 23.7);
            const V Top = Socket(B.Id, Left ? TEXT("topL") : TEXT("topR"), Along(Lock, Tip, .94f) + Up * 31.5);
            if (Hand == Open)
            {
                // The raised blade feathers dry. The pale forked pennant
                // is plain cloth and carries no glow or impact spray.
                const float Strength = Lift * (.92f + .13f * Cos(Time * 8));
                Beam(Glass(0x102338, .79f * Lift, .46f), Ridge, Top, 5.3f, 6.1f);
                Beam(Glass(Pearl, .93f * Lift, Strength), Ridge, Top, 3.9f, 4.3f);
            }
            else if (!Scull && Live)
            {
                // Follow the physical oar toe where it cuts the rendered
                // surface. The dry grip and the signaling blade stay clean.
                const V Contact = Ground(Tip, 1.8f);
                const float Bite = Sat((B.Active - Elapsed) / 5.f);
                const Tint Foam = Breaker ? Danger : Moon;
                const V Cut = Along(Tip, Heel, .51f);
                const V Inner = Flat(Cut, FMath::Max(float(Cut.Z), Floor + 2));
                Beam(Hot(Foam, 2.12f * Bite, Ripple), Contact, Inner, 18, 6);
                Shine(Contact + Up * 9, 37, Foam, 1.72f * Bite);
                Lamp(Contact + Up * 23, Foam, 2.21f * Bite, 152);
                for (int32 J : {-1, 1})
                {
                    const V Fan = F * 58 + Outboard * (J * 41);
                    const V Edge = Unit(Side(Fan)) * 21;
                    const V Curl = Contact + Fan * .73 + Up * (26 + 16 * Bite);
                    WetSheet(Contact, Curl, Edge * .32, Edge, .09f, .68f * Bite, Foam);
                    WetSheet(Curl, Contact + Fan + Up * 61, Edge, Edge * .03, .68f * Bite, 0, Foam);
                    if (Chance(68 * Bite))
                        Emit(EFragment::Splash, Along(Contact, Inner, Rand()), Fan * Between(1.4f, 3.8f) + Up * Between(155, 347),
                             Pearl, Between(1.03f, 2.61f), .56f, 941);
                }
            }
            else if (Scull && Live)
            {
                // Follow both measured edges as they rotate around separate
                // locks. The wet cut on the floor follows their swept radii.
                const V Start = Ground(Lock, .4f), End = Ground(Tip, .4f);
                const float Radius = float(V::Dist(Start, End));
                const float Phase = FMath::DegreesToRadians(135.f) * Sat(float(Elapsed + 1) / FMath::Max(1, B.Active));
                const float Trail = FMath::Min(.73f, Phase);
                const V Spoke = Unit(End - Start, F);
                Beam(Hot(Moon, 1.23f, Ripple), Heel, Tip, 8, 13);
                Beam(Glass(0x0c1a24, .87f), Start, End, 9, 13, 1, 1, true);
                Beam(Hot(Pearl, 1.65f, Ripple), Start, End, 3.4f, 8.3f, 1, 1, true);
                Circle(Hot(Moon, 1.68f, Ripple), Start, Radius, 16, 0, Trail, Spoke, Side(Spoke) * Hand, .95f, 13);
                if (Chance(93))
                    Emit(EFragment::Splash, Along(Heel, Tip, Rand()), -Side(Spoke) * (421 * Hand) + Up * 137,
                         Moon, 2.13f, .64f, 854);
            }
            else if (Elapsed < 0)
            {
                const Tint Warn = Breaker ? Danger : Moon;
                Beam(Hot(Warn, (.42f + 1.42f * Sq(Wind)) * Lift, Ripple), Heel, Tip, 4.1f, 8.3f);
                if (Breaker) Beam(Hot(Danger, Wind * Lift, Stroke), Ridge, Top, 4.7f);
            }
        }
    }

    void FShow::WaveContact(const FSign& S, const FVigilBody* Victim)
    {
        const float T = Sat(S.Age / S.Life), L = 1 - T;
        const V F = S.Facing;
        const V Chest = Victim ? Socket(S.By, TEXT("chest"), Victim->World(1.24f)) : S.P + Up * 52;
        const V Anchor = Victim ? Along(Victim->World(.72f), Chest - Up * 52, .33f) : S.P;
        // Follow the coat for the first instant only. A subsequent dash
        // cannot tow a body of water around the room.
        const V Hip = V::DistSquared(Anchor, S.P) < 132 * 132 ?
            Along(S.P, Anchor, Sat(1.34f - 2.4f * T)) : S.P;
        const V Base = Ground(Hip, 3.f);
        const float Force = Sat(L * 1.7f), Raise = 1 - Sq(Sat((T - .28f) / .72f));
        const float Radius = FMath::Clamp(S.Radius, 31.f, 53.f);
        for (int32 J : {-1, 1})
        {
            const V Outboard = Side(F) * J;
            for (int32 I = 0; I < 4; ++I)
            {
                const float A = -.64f + I * .53f;
                const V D = Outboard * Cos(A) + F * Sin(A);
                const V Width = Side(D);
                const V Toe = Base + D * 17;
                const V Knee = Along(Toe, Hip, .64f) + D * (23 + 6 * T) + F * (12 + 11 * T);
                const V Lip = Hip + D * (Radius * .77f + 49 * T) + F * (22 + 54 * T) +
                    Up * (Raise * (28 + 25 * Sin(I * 2.6f + J)) - 42 * Sq(T));
                const V Crest = Lip + (D * (11 + I * 3) + Up * (17 + 8 * Cos(A * 7))) * L;
                WetSheet(Toe, Knee, Width * 12, Width * 23, .11f * Force, .76f * Force, 0x65b7dc);
                WetSheet(Knee, Lip, Width * 23, Width * 9, .85f * Force, .71f * Force, Moon);
                WetSheet(Lip, Crest, Width * 11, Width * 2, .89f * Force, 0, Milk);
                Beam(Hot(Moon, .77f * Force, Ripple), Knee, Lip, 19, 9, .11f, .64f);
                Beam(Hot(Pearl, 1.4f * L, Stroke), Lip - Width * 9, Lip + Width * 9, 3.6f, 1.7f);
            }
        }
        Lamp(Hip + F * 41, Moon, 1.61f * L, 135);
    }

    void FShow::OarContact(const FVigilEvent& E)
    {
        // Impact coordinates are authoritative. They remain available
        // after a dropped pose packet or an interrupted follow-through.
        const bool Scull = E.Move == TEXT("sounder_scull");
        const bool Breaker = E.Move == TEXT("sounder_breaker");
        const V Strike = Vigil::World(E.X, E.Z, E.Y), F = Direction(E.Yaw);
        const V At = Flat(Strike, FMath::Max(float(Strike.Z), Floor + 1.4f));
        const float R = E.Radius > 0 ? 100 * E.Radius : Scull ? 46.f : 84.f;
        Cue(ESign::Ripple, Ground(Strike), F, Moon, R * 1.32f, .45f, E.By);
        if (!Scull) Cue(ESign::Splash, At, F, Moon, R * .93f, .47f, E.By);
        Spray(At, F * .39 + Up * .48, TEXT("water"), Scull ? .41f : .78f);
        if (!Scull) Flare(At + Up * 21, Breaker ? Danger : Moon, 1.61f, .16f, 148);
    }
}
