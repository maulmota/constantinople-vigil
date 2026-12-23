namespace VigilFX
{
    // Keep a low, open silhouette under the collapsing torso. The shadow is
    // submitted before the capture range, the resulting spray after it.
    void FShow::FallContacts(const FVigilBody& B, float Age, float Shade)
    {
        if (!Actors || Age < 0.f || (B.Kind == TEXT("porphyry_empress") && B.Variant)) return;
        const V P = B.World(), ForwardAxis = Direction(B.Yaw);
        const V Chest = Socket(B.Id, TEXT("chest"), B.World(B.Height * .62f));
        const V Skull = Socket(B.Id, TEXT("head"), B.World(B.Height * .9f));
        const float Surface = Floor - 1.6f;
        const float Size = FMath::Clamp(B.Radius * 100.f, 27.f, 118.f);
        const V LongAxis = Unit(Flat(Skull - P, 0), ForwardAxis);
        const float Reach = float(V::Dist2D(Skull, P));
        const float Close = Sat((Size * 2.9f - float(Chest.Z - Surface)) / (Size * 2.35f));
        const float Weight = .62f * Shade * Close * (Surface > 1 ? .68f : 1.f);
        if (Weight > .004f)
        {
            const V Centre = Flat((Chest * 2 + Skull + P) * .25, Surface + .45);
            Panel(Glass(0x100a08, Weight, .73f, Shadow), Centre,
                  Side(LongAxis) * (Size * 1.2f), LongAxis * (Reach * .55f + Size * 1.15f));
        }

        auto& Track = State.Trails.FindOrAdd(B.Id);
        Track.Last = Time;
        const bool Wet = Surface > 1 || B.Kind == TEXT("sounder");
        // Arm only above the contact band. A laden tool already on the
        // ground, a late join, or a second bounce cannot cause an impact.
        const auto Touch = [&](FName Name, uint8 Bit, float Clearance, float Scale)
        {
            if (Track.FallLanded & Bit) return;
            V Joint;
            if (!Actors->Socket(B.Id, Name, Joint) || Joint.ContainsNaN() ||
                V::DistSquared(Joint, P) > Sq(980)) return;
            const float Height = float(Joint.Z) - Surface - Clearance;
            if (Height > 10) Track.FallArmed |= Bit;
            if (Height > 1.5f || Age < 5 || !(Track.FallArmed & Bit)) return;
            Track.FallLanded |= Bit;
            const V Q = Ground(Joint, .15f);
            const V Away = Unit(Flat(Q - P, 0), ForwardAxis);
            const float Force = Scale * Shade;
            if (Wet)
            {
                Cue(ESign::Ripple, Q, Away, Moon, 114 * Force, .46f);
                for (int32 I = 0; I < FMath::RoundToInt(24 * Density * Force); ++I)
                {
                    const V DirectionOut = TurnXY(I * Turn) + Away * .46;
                    Emit(EFragment::Splash, Q + DirectionOut * 3,
                         (DirectionOut * Between(52, 137) + Up * Between(62, 167)) * Force,
                         Moon, Between(.92f, 1.78f), .43f);
                }
                return;
            }
            const FName Coat = Matter(B.Kind);
            if (Coat == TEXT("bronze") || B.Kind == TEXT("chain_warden"))
                Sparks(Q + Up * 4, Away + Up * .38, 20, .39f * Force, Honey);
            for (int32 I = 0; I < FMath::RoundToInt(13 * Density * Force); ++I)
            {
                const V Radial = TurnXY(I * Turn);
                const V Drift = (Radial * Between(51, 147) + Away * 30 + Up * Between(34, 105)) * Force;
                if (I % 3 == 0)
                    Emit(EFragment::Mist, Q + Radial * 8 + Up * 5, Drift * .62,
                         0xa99178, Between(8, 17), Between(.23f, .39f), 54);
                else
                    Emit(Coat == TEXT("glass") ? EFragment::Gemstone : EFragment::MarbleChip,
                         Q + Radial * 4 + Up, Drift, Coat == TEXT("glass") ? Quartz : Marble,
                         Between(.86f, 1.67f), Between(.27f, .52f));
            }
        };
        if (B.Kind == TEXT("sounder"))
        {
            Touch(TEXT("bladeR"), 1, 1, 1.08f);
            Touch(TEXT("bladeL"), 2, 1, 1.08f);
        }
        else if (B.Kind == TEXT("bellfounder")) Touch(TEXT("strike"), 1, 1, 1.18f);
        else if (B.Kind == TEXT("horologist")) Touch(TEXT("needle"), 1, 1, .68f);
        else if (B.Kind == TEXT("keeper")) Touch(TEXT("snuffTip"), 1, 1, .86f);
        else if (B.Kind == TEXT("gilt_hound")) Touch(TEXT("chest"), 1, 20, .67f);
        else if (B.Kind == TEXT("lamp_moth")) Touch(TEXT("chest"), 1, 30, .47f);
        else if (B.Kind != TEXT("quadriga"))
        {
            Touch(TEXT("handR"), 1, B.IsBoss() ? 22.f : 11.f, .77f);
            Touch(TEXT("handL"), 2, B.IsBoss() ? 22.f : 11.f, .53f);
        }
    }

    void FShow::Victory()
    {
        // The finite presentation clock is independent of the simulation.
        // Keep only the last strike and uncollected visual tiles. No cached
        // field, warning, weapon flight or hostile ribbon follows the kill.
        const bool Opening = State.VictoryTime < 0.f;
        State.VictoryTime = Frame.VictorySeconds;
        if (Opening)
        {
            State.Flights.Reset();
            State.Signs.Reset();
            State.Fields.Reset();
            State.Flashes.Reset();
            State.LastNoon = VigilNoon::FLayout{};
            State.TransferTime = -1;
            for (auto It = State.Trails.CreateIterator(); It; ++It)
            {
                const auto* Owner = Frame.Find(It.Key());
                if (!Owner || !Owner->IsHero() || !Owner->Live()) It.RemoveCurrent();
            }
            for (int32 I = State.Fragments.Num() - 1; I >= 0; --I)
            {
                const auto& Part = State.Fragments[I];
                if (Part.Kind != EFragment::Loot || !Frame.Practice.IsNone() ||
                    Part.Body != Frame.LocalId || Part.Age >= Part.Life)
                    State.Fragments.RemoveAtSwap(I, 1, EAllowShrinking::No);
            }
            for (const auto& E : Frame.Events)
            {
                if (E.Type == TEXT("loot"))
                {
                    if (Frame.Local() && Frame.Local()->Live()) Event(E);
                    continue;
                }
                const bool Death = E.Type == TEXT("death");
                if (!Death && E.Type != TEXT("hit") && E.Type != TEXT("tickDamage")) continue;
                const auto* Fallen = Frame.Find(Death ? E.By : E.Target);
                if (!Fallen || Fallen->IsHero() || Fallen->RungOut ||
                    (Fallen->Kind == TEXT("porphyry_empress") && Fallen->Variant)) continue;
                Event(E);
            }
            for (auto& Tile : State.Fragments)
            {
                if (Tile.Kind != EFragment::Loot) continue;
                // Preserve a piece in flight. Fresh pieces leave the purse
                // on distinct paths and all arrive before the reward cut.
                const float Deadline = Frame.Boss ? .79f + .38f * Tile.Twist : .36f + .14f * Tile.Twist;
                if (Tile.Age > 0)
                    Tile.Life = FMath::Min(Tile.Life, Tile.Age + Deadline);
                else
                {
                    Tile.Velocity.Z += Frame.Boss ? 184 : 237;
                    Tile.Life = Deadline;
                }
                Tile.Gravity = 0;
                Tile.LandedAt = -1;
            }
        }
        for (const auto& B : Frame.Bodies) Contacts(B);
        Packet.Batches[Veil].ReflectFrom = Packet.Batches[Veil].Indices.Num();
        Packet.Batches[Glow].ReflectFrom = Packet.Batches[Glow].Indices.Num();
        for (const auto& B : Frame.Bodies)
        {
            if (!B.IsHero() || !B.Live() || Frame.VictorySeconds > .38f) continue;
            const V Base = Socket(B.Id, TEXT("weaponBase"), B.World(1));
            const V Tip = Socket(B.Id, TEXT("weaponTip"), Base);
            auto& T = State.Trails.FindOrAdd(B.Id);
            T.Last = Time;
            Trace(B, T, Base, Tip, FMath::Max(Frame.Tick, B.FrozenUntil) - B.ActionTick);
        }
        Trails();
        UpdateSigns();
        UpdateFragments();
        Packet.Batches[Veil].ReflectTo = Packet.Batches[Veil].Indices.Num();
        Packet.Batches[Glow].ReflectTo = Packet.Batches[Glow].Indices.Num();
        SubmitLights();
    }
}
