namespace VigilFX
{
    enum class EFragment : uint8
    {
        Spark, Leaf, Flake, Gemstone, Splash, Mist, Cinder, Ichor, Loot, Oar, GlowFly, MarbleChip,
        Straw, Splinter
    };
    struct FFragment
    {
        V P, Velocity;
        Tint Colour;
        EFragment Kind;
        float Size, Life, Gravity, Twist;
        float Age = 0;
        int32 Body = 0;
        float LandedAt = -1;
    };

    enum class ESign : uint8
    {
        Guard, Perfect, Break, Pressure, Ripple, Splash, Ring, Gift, Harvest, Stream, Dawn, Corona,
        Dodge, Mark, Charge, Lance, Chain, Erupt, Blast, Bell, Arc, Brine, Arrow, Flare,
        Spin, Ignite, Evaporate, Streaks, DawnLamp, Wick, Ghost, Relay, Net, EchoRain, EchoDome, Sear,
        Toll, ReturnToll, BellCrush, ReturnWater, Undertow, RiverStep, Quake, Bolt,
        Wine, Answer, Splinter, Assay, Snuff, Restore, Lost, Tamped, Spill, Breakwater
    };

    struct FSign
    {
        ESign Kind;
        V P, Facing;
        Tint Colour;
        float Radius, Life;
        int32 By;
        float Age = 0;
        float Span = Tau;
    };

    struct FLux
    {
        V P;
        Tint Colour;
        float Bright, Radius, Score;
        float Age = 0;
        bool FighterOnly = false;
    };

    struct FNearFighter
    {
        V Position;
        float Weight;
    };

    struct FSample
    {
        V Base, Tip;
        float Time;
    };

    struct FTrack
    {
        TArray<FSample, TInlineAllocator<28>> Blade;
        int32 Steps = 0, Grounded = 0;
        float WakeAt = -1;
        float Last = -10, Wake = 0, Iron = 0, Ready = 0, Full = 0;
        V LastPos = V::ZeroVector, Muzzle = V::ZeroVector, Target = V::ZeroVector;
        V SweepCentre = V::ZeroVector;
        float SweepProgress = -1;
        V Eye = V::ZeroVector;
        float MarkAt = -1, Cracked = -1;
        float MuzzleAt = -1, Charge = 0;
        float MutedUntil = -1, TankAt = -1;
        int32 LastPeal = -120;
        uint8 FallArmed = 0, FallLanded = 0;
        Tint Colour = Milk;
        float Width = 14, Tail = .12f;
    };

    struct FFlight
    {
        TArray<FSample, TInlineAllocator<20>> Path;
        V Start = V::ZeroVector, Offset = V::ZeroVector, Position = V::ZeroVector, Dir = East;
        float Born = -1, Last = -1;
        FName Kind, Move;
        float Power = 0;
        bool Seeking = false;

        Tint GlassTint(int32 Id) const
        {
            if (Move == TEXT("starfall")) return (Id & 1) ? Honey : Quartz;
            if (Move == TEXT("clear_pane")) return (Id & 1) ? Moon : Mint;
            return Jewels[uint32(Id) % UE_ARRAY_COUNT(Jewels)];
        }
    };

    struct FResidue
    {
        V P = V::ZeroVector, HeatSource = V::ZeroVector;
        FName Kind;
        float Last = -1, Radius = 0;
        int32 Pulse = -1, Ignition = -1;
    };

    struct FState
    {
        TWeakObjectPtr<UVigilEffectSurface> Surface;
        TWeakObjectPtr<UPointLightComponent> Lights[6];
        FPacketPtr Packets[3];
        TArray<FFragment> Fragments;
        TArray<FSign> Signs;
        TArray<FLux> Flashes;
        TMap<int32, FTrack> Trails;
        TMap<int32, FFlight> Flights;
        TMap<int32, FResidue> Fields;
        FRandomStream RNG{1150};
        int32 LastTick = -1, LastSpawn = -1;
        float Clock = 0, ProfileTime = 0, VictoryTime = -1;
        VigilNoon::FLayout LastNoon;
        float LastPlate = -10, LastChime = -10;
        bool Arrested = false;
        bool WasDawn = false;
        int32 Peak[3] = {};
        int32 PeakParticles = 0, Dropped = 0;
        FName LastPhase;
        FString Night;
        V TransferPoint = V::ZeroVector;
        float TransferTime = -1;
        bool Report = FParse::Param(FCommandLine::Get(), TEXT("VigilFXStats"));

        FPacketPtr BeginPacket()
        {
            // Only write to a retired slot. The render thread may still be
            // accessing last frame's packet in one or more views.
            for (FPacketPtr& Packet : Packets)
            {
                if (!Packet) Packet = MakeShared<FPacket, ESPMode::ThreadSafe>();
                if (Packet.IsUnique()) { Packet->Reset(); return Packet; }
            }
            return MakeShared<FPacket, ESPMode::ThreadSafe>();
        }
        void Clear()
        {
            Clock = 0;
            VictoryTime = -1;
            Fragments.Reset();
            Signs.Reset();
            Flashes.Reset();
            Trails.Reset();
            Flights.Reset();
            LastNoon = VigilNoon::FLayout{};
            LastPlate = LastChime = -10;
            Arrested = false;
            Fields.Reset();
            TransferTime = -1;
            RNG.Reset();
        }
    };

    inline Tint Pigment(FName Material)
    {
        if (Material == TEXT("water")) return Moon;
        if (Material == TEXT("glass")) return Gem;
        if (Material == TEXT("ash") || Material == TEXT("fire")) return Fire;
        if (Material == TEXT("marble")) return Marble;
        if (Material == TEXT("bronze")) return 0xf5a766;
        if (Material == TEXT("flesh")) return Milk;
        if (Material == TEXT("wood")) return 0xd4ab73;
        return Gold;
    }

    inline FName Matter(FName Kind)
    {
        if (Kind == TEXT("chain_warden") || Kind == TEXT("drowned_oarsman") || Kind == TEXT("sounder")) return TEXT("water");
        if (Kind == TEXT("cinder_archer") || Kind == TEXT("lamp_moth")) return TEXT("ash");
        if (Kind == TEXT("bronze_sentinel") || Kind == TEXT("quadriga")) return TEXT("bronze");
        if (Kind == TEXT("porphyry_empress") || Kind == TEXT("marble_mourner")) return TEXT("marble");
        if (Kind == TEXT("gilt_hound")) return TEXT("gold");
        if (Kind == TEXT("echo")) return TEXT("glass");
        if (Kind == TEXT("practice_post")) return TEXT("wood");
        if (Kind == TEXT("bellfounder") || Kind == TEXT("horologist") || Kind == TEXT("keeper")) return TEXT("bronze");
        return TEXT("flesh");
    }

    inline Tint HeroColour(FName Hero)
    {
        if (Hero == TEXT("varangian")) return 0xffae65;
        if (Hero == TEXT("spatharios")) return Silver;
        if (Hero == TEXT("melodos")) return Mint;
        if (Hero == TEXT("alchemist") || Hero == TEXT("kandelaptes")) return Fire;
        if (Hero == TEXT("toxotes")) return Gem;
        return Gold;
    }

    inline bool WakeMove(FName Move)
    {
        return Move == TEXT("sounder_port") || Move == TEXT("sounder_starboard") || Move == TEXT("sounder_breaker");
    }

    struct FThreat
    {
        V P, Facing;
        float Length, Width, Angle, Sweep, Progress;
        bool Line, Red;
        FName Move;
        int32 By;
        bool ActiveRiver = false;
        bool Rolling = false;
        float TravelFrom = 0;

        FThreat(const FVigilWarning& W, float Ground, int32 Tick)
            : P(Flat(Vigil::World(W.X, W.Z), Ground)), Facing(Direction(W.Yaw))
            , Length((W.Shape == TEXT("line") ? W.Length : W.Radius) * 100.f)
            , Width(W.Width * 50.f)
            , Angle(-W.Yaw)
            , Sweep(W.Shape == TEXT("arc") ? FMath::DegreesToRadians(W.Angle) : Tau)
            , Progress(Sat((Tick - W.Tick) / float(FMath::Max(1, W.Lands - W.Tick))))
            , Line(W.Shape == TEXT("line")), Red(W.Red), Move(W.Move), By(W.By)
        {
        }

        bool Inside(const V& Candidate, float Margin) const
        {
            if (Length <= 0) return false;
            const V Delta = Flat(Candidate - P, 0);
            const double AlongRay = V::DotProduct(Delta, Facing);
            if (Line)
                return AlongRay >= -Margin && AlongRay <= Length + Margin &&
                       FMath::Abs(V::DotProduct(Delta, Side(Facing))) <= Width + Margin;
            const double D = Delta.Size();
            return D <= Length + Margin && (Sweep >= Tau - .001f || AlongRay + Margin >= D * Cos(Sweep * .5f));
        }
    };

    // Constructed once per displayed frame; persistent objects live in FState.
    struct FShow : FDeck
    {
        FState& State;
        const FVigilFrame& Frame;
        const FVigilActors* Actors;
        const FVigilBody* Keeper = nullptr;
        const FVigilField* NameField = nullptr;
        float Dt, Flash;
        int32 ParticleCap;
        TArray<FLux, TInlineAllocator<48>> Candidates;
        TArray<FNearFighter, TInlineAllocator<4>> Melee;
        TArray<FLux, TInlineAllocator<2>> ShoulderLights;
        bool ReserveShoulder = false;
        TArray<FThreat, TInlineAllocator<32>> Warnings;
        VigilNoon::FLayout Noon;

        FShow(FPacket& Data, FState& Cache, const FVigilFrame& Scene, const FVigilActors* Rigs, float Step, float RenderedSurfaceCm = -1.f)
            : FDeck(Data, Scene, (RenderedSurfaceCm >= 0 ? RenderedSurfaceCm : FVigilNave::SurfaceCm(Scene)) + 1.6f, Cache.Clock)
            , State(Cache), Frame(Scene), Actors(Rigs), Dt(Step), Flash(Sat(Scene.Flash))
            , ParticleCap(FMath::RoundToInt(1850.f * Density))
        {
            if (Scene.VictorySeconds >= 0.f || Scene.DawnSeconds >= 0.f) return;
            for (const auto& B : Frame.Bodies)
                if (B.Kind == TEXT("keeper") && B.Live()) { Keeper = &B; break; }
            if (Keeper) NameField = VigilKeeper::NameField(Frame);
            for (const auto& W : Frame.Warnings)
            {
                if (W.Tick > Scene.Tick || W.Lands < Scene.Tick || (W.Radius <= 0 && W.Length <= 0)) continue;
                if (W.Move == TEXT("hour_noon"))
                {
                    if (!Noon.Count) Noon = VigilNoon::Describe(Scene, Floor - 1.6f);
                    continue;
                }
                Warnings.Emplace(W, Floor + .9f, Scene.Tick);
            }
            // A river remains dangerous after the pre-warning expires. Keep
            // its red edge and spacing through the full four-second burn.
            for (const auto& Zone : Frame.Fields)
            {
                if (Zone.Kind != TEXT("burning_river") || Scene.Tick < Zone.Start ||
                    Scene.Tick >= (Zone.End ? Zone.End : Zone.Until)) continue;
                if (Warnings.ContainsByPredicate([](const FThreat& W){ return W.Move == TEXT("burning_river"); })) continue;
                FVigilWarning Lane;
                Lane.Move = Zone.Kind; Lane.Shape = TEXT("line"); Lane.Red = true;
                Lane.Yaw = UE_HALF_PI; Lane.X = -16; Lane.Z = Zone.Z;
                Lane.Width = 2 * Zone.R; Lane.Length = 32;
                Lane.Tick = Zone.Warn; Lane.Lands = Zone.Start;
                Warnings.Emplace_GetRef(Lane, Floor + .9f, Scene.Tick).ActiveRiver = true;
            }
            for (const auto& Zone : Frame.Fields)
                if (WakeMove(Zone.Kind) && Zone.Start <= Scene.Tick && Scene.Tick < Zone.Until)
                    PrepareWake(Zone);
        }

        float Rand() const { return State.RNG.FRand(); }
        float Between(float A, float B) const { return A + (B - A) * Rand(); }
        bool Chance(float Rate) const { return Rand() < Dt * Rate * Density; }
        V Socket(int32 Id, FName Name, const V& Fallback) const
        {
            V P;
            if (!Actors || !Actors->Socket(Id, Name, P) || P.ContainsNaN() || V::DistSquared(P, Fallback) > 1200. * 1200.) return Fallback;
            return P;
        }

        V Ground(const V& P, float Offset = 0) const { return Flat(P, Floor + Offset); }
        // Preserve the whole instruction, including its dark crescent.
        // Only treatment of competing friendly effects uses this envelope.
        bool WarningAt(const V& P, float Pad) const
        {
            for (int32 I = 0; I < Noon.Count; ++I)
                if (V::DistSquared2D(P, Noon.Dials[I].D) <= Sq(100 * VigilHour::DialRadius + Pad)) return true;
            for (const FThreat& W : Warnings) if (W.Inside(P, Pad)) return true;
            return false;
        }
        float Sight(const V& P, float Length, const V& Dir) const;
        float ClearView(const V& P, float Margin, bool IncludeBosses = false) const;
        void PrepareMelee(bool Edge);
        float MeleeAt(const V& Point) const;
        float FireHeight(const V& Point, float Height, float Variation) const;
        void SleeveFire(const V& Foot, V& Root, float& Height, float& Width, float& Opacity) const;
        // In the Burning hall the reflection, the rim on the armour and the
        // foreground flames share a narrow range of hot colours. Shorten
        // only nearby tongues around the fighters, keeping their roots and
        // the shape of every attack in place.
        float ForegroundFire(const V& Point) const
        {
            if (Frame.State != TEXT("burning")) return 1;
            const float Depth = float(V::Dist2D(Camera, Point));
            if (Depth >= 930) return 1;
            float Closest = Sq(245);
            for (const auto& Fighter : Frame.Bodies)
                if (Fighter.IsHero() && Fighter.Live())
                    Closest = FMath::Min(Closest, float(V::DistSquared2D(Point, Fighter.World())));
            const float Overlap = Ease(Sat((245 - FMath::Sqrt(Closest)) / 150));
            return 1 - .36f * Overlap * Ease(Sat((930 - Depth) / 480));
        }
        void Warning(const FThreat& T);
        void Border(const V& P, float Radius, float TimeLeft, Tint Colour, int32 Count = 24);
        void Column(const V& P, float R, float Drop, float Fade, int32 Seed);
        void Erupt(const FSign& S);
        void QueenReflection(const FVigilBody& B, const V& P, const V& G, const V& F);
        void Link(const V& P, float Size, const V& Axis, float Twist, Tint Colour);
        void Glasswork(const V& P, const V& X, const V& Y, float R, float Depth, float Age, float Fade, bool Dome);
        void Standard(const V& P, float Rise, float Fade, const FVigilBody* Bearer);
        void BrineJet(const V& From, const V& To, float Power, int32 Seed);
        void Signature(const FVigilBody& B, FTrack& T, const V& Base, const V& Tip);
        bool BoonImpact(const FVigilEvent& E, const FVigilBody* Source, const FVigilBody* Target);
        void BoonSign(const FSign& S);
        void LampSmoke(int32 Index, int32 Age);
        void Walker(const V& P, const V& F, float Step, float Travel, float Scale);
        void LivingWick(const V& Base, const V& F, float Step, float Travel, float Scale);
        V NamePoint(const FVigilField& Field, const FVigilBody& B) const;
        void KeeperLights();
        void KeeperBody(const FVigilBody& B, int32 Age);
        void MirrorHook(const V& Pendant, int32 Age);
        void KeeperOil(const FVigilField& Field);
        bool KeeperEvent(const FVigilEvent& E);
        void KeeperSign(const FSign& S);
        void Field(const FVigilField& Zone);
        void WaterEcho(const FVigilField& Zone, const V& P, float Radius);
        void EndFields();
        void Hit(const FVigilEvent& E);
        void Event(const FVigilEvent& E);
        void Travel(const FVigilShot& Shot);
        void BronzeCrest(const FVigilShot& Shot, const V& At, const V& F, float Reach);
        void Trails();
        void Sign(const FSign& S);
        void UpdateSigns();
        void UpdateFragments();
        void PartyMarker();
        void FoundryBody(const FVigilBody& B, int32 Age);
        void HourBody(const FVigilBody& B, int32 Age);
        void HourEvent(const FVigilEvent& E, const FVigilBody& B);
        void NoonFloor();
        void PlateFurniture(const VigilNoon::FLayout& Layout, const FNoonMask& Mask, float Fade, bool Done);
        void Latch(const VigilNoon::FDial& Dial, float Fade, bool Done);
        void FoundryEvent(const FVigilEvent& E, const FVigilBody& B);
        void FoundryWave(const FSign& S);
        void BurningFootprint(const V& P, float R, float Strength);
        void PrepareWake(const FVigilField& Zone);
        void SounderBody(const FVigilBody& B, int32 Age);
        void OarContact(const FVigilEvent& E);
        void WaveContact(const FSign& S, const FVigilBody* Victim);
        void GateRail(const FThreat& W);
        void Shoal(const FThreat& W);
        void Wake(const FThreat& W, bool FloorOnly);
        V Brace(const FVigilBody& B, const V& Default) const;
        V Armament(const FVigilBody& B, FTrack& T, const V& Base, const V& Tip, int32 Age);
        void FolioFan(const V& Origin, const V& F, const V& LeafA, const V& LeafB, float Opening, bool Hostile);
        void Quarrel(const V& Tip, const V& Dir, float Length, Tint Colour, float Charge);
        static bool BurningScript(FName Move, float Power)
        {
            return Move == TEXT("glyph_3") || (Move == TEXT("palimpsest") && Power >= .999f);
        }
        void Script(const V& Tip, const V& Dir, FName Move, float Power, int32 Id);
        void Inscription(const FVigilField& Zone, const V& P, float R);
        void Quake(const FSign& S);
        void Contacts(const FVigilBody& B);
        void SplashAt(const FVigilBody& B, const V& At, const V& Dir, bool Fast);
        void Body(const FVigilBody& B);
        void Stagger(const FVigilBody& B, const V& Chest, const V& Head, int32 Age);
        void PaddedArm(const FVigilBody& B, FTrack& T, const V& Axle, const V& Tip, int32 Age, bool Overhead);
        void Trace(const FVigilBody& B, FTrack& T, const V& Base, const V& Tip, int32 Age);
        void Conditions(const FVigilBody& B, FTrack& T, const V& P, const V& Chest, const V& Head, float H);
        void Creature(const FVigilBody& B, const V& P, const V& Chest, const V& Head, int32 Age);
        void Hero(const FVigilBody& B, FTrack& T, const V& P, const V& Base, const V& Tip, int32 Age);
        void Launch(const FVigilBody& B, FName Move, const V& P, const V& Tip, const V& F, float RadiusM);
        void Jet(const V& Base, const V& Nozzle, const V& F, float Range, float Spread, float Pressure, float Age);
        void SubmitLights();
        void Victory();
        void FallContacts(const FVigilBody& B, float Age, float Shade);
        void Draw();

        void Lamp(const V& P, Tint Colour, float Bright, float Radius, bool FighterOnly = false)
        {
            if (Bright <= .01f || Radius <= 0) return;
            const float Score = Bright * Radius * Radius / (60000.f + float(V::DistSquared(Camera, P)));
            Candidates.Add(FLux{P, Colour, Bright, Radius, Score * (FighterOnly ? 2.6f : 1.f), 0, FighterOnly});
        }

        void Flare(const V& P, Tint Colour, float Bright, float Life, float Radius = 245)
        {
            if (Flash <= .005f || State.Flashes.Num() >= 56) return;
            State.Flashes.Add(FLux{P, Colour, Bright * Flash, Radius, Life});
        }

        void Cue(ESign Kind, V P, V Aim, Tint Colour, float Radius, float Life, int32 By = 0, float Span = Tau,
                 float Delay = 0)
        {
            if (State.Signs.Num() >= 230) return;
            State.Signs.Add(FSign{Kind, P, Aim, Colour, Radius, Life, By, -Delay, Span});
        }

        void Emit(EFragment Kind, const V& P, const V& Velocity, Tint Colour, float Size, float Life,
                  float G = 980, int32 BodyId = 0)
        {
            if (State.Fragments.Num() >= ParticleCap) return;
            State.Fragments.Add(FFragment{P, Velocity, Colour, Kind, Size, Life, G, Rand(), 0, BodyId});
        }
        void Sparks(const V& P, const V& Facing, int32 Count, float Force, Tint Colour = Honey);
        void Spray(const V& P, const V& Facing, FName Material, float Size, float Height = 0);
        void Fireball(const V& P, float R, const V& F);
    };
}
