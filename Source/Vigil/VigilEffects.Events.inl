namespace VigilFX
{
    void FShow::Hit(const FVigilEvent& E)
    {
        const FVigilBody* Victim = Frame.Find(E.Target);
        const FVigilBody* Attacker = Frame.Find(E.By);
        V P = Vigil::World(E.X, E.Z, E.Y);
        const V F = Unit(V(E.Dz, -E.Dx, 0), Direction(Attacker ? Attacker->Yaw : E.Yaw));
        const FName Material = E.Material.IsNone() && Victim ? Matter(Victim->Kind) : E.Material;
        const bool Wood = Material == TEXT("wood");
        if (Wood && Victim && V::DistSquared2D(P, Victim->World()) < 23 * 23)
        {
            // Radial hits can report the body's centre. Start the response at
            // the actual striking face, clear of the post and its bindings.
            const V Board = Socket(Victim->Id, TEXT("strike"), Victim->World(1.27f) + Direction(Victim->Yaw) * 29);
            P = Board + Up * FMath::Clamp(P.Z - Board.Z, -19., 19.);
        }
        const bool Perfect = E.Weight == TEXT("perfect");
        if (Victim && WakeMove(E.Move) && !Perfect && E.Weight != TEXT("guarded") && E.Damage > 0)
        {
            // A gap-edge contact is easy to miss on a shoulder camera.
            // The wave travels 16.7 cm per tick. Keep spray attached to
            // the struck waist briefly once the crest has passed through.
            const V HitAt = Victim->World(.72f);
            Cue(ESign::Breakwater, HitAt, F, Moon, Victim->Radius * 100, .39f, E.Target);
            for (int32 Hand : {-1, 1})
            {
                const V Outward = Side(F) * Hand;
                const V At = HitAt + Outward * 21 + F * 9;
                for (int32 J = 0; J < 8; ++J)
                    Emit(EFragment::Splash, At, Outward * Between(72, 174) + F * Between(55, 178) +
                         Up * Between(117, 302), J % 2 ? Pearl : Moon, Between(1.7f, 3.7f), .42f, 949);
            }
        }
        if (Perfect || E.Weight == TEXT("guarded"))
        {
            const bool Ward = Victim && Victim->Kind == TEXT("kandelaptes");
            const V Facing = Victim ? Direction(Victim->Yaw) : -F;
            const V Shield = Ward ? Victim->World(1.03f) + Facing * 65 : Victim ? Brace(*Victim, P) : P;
            const Tint C = Ward ? Moon : Perfect ? Gold : Honey;
            Cue(Perfect ? ESign::Perfect : ESign::Guard, Shield, Facing, C, Perfect ? 75 : 44, Perfect ? .38f : .16f, E.Target);
            Sparks(Shield, -F, Perfect ? 72 : 20, Perfect ? .97f : .55f, C);
            Flare(Shield, C, Perfect ? 7.5f : 2.1f, Perfect ? .17f : .06f);
            if (Ward) Spray(Shield, Facing * .43, TEXT("glass"), Perfect ? 1.34f : .47f);
            return;
        }

        const bool Execution = E.Weight == TEXT("execution");
        const bool Heavy = E.Weight == TEXT("heavy") || E.Crit || Execution ||
                           E.Move == TEXT("sweep_3") || E.Move == TEXT("shield_rush");
        const bool FromAfar = E.Move == TEXT("rain") || E.Move == TEXT("wildfire") || E.Move == TEXT("great_bell");
        const float Power = (Execution ? 1.53f : Heavy ? 1.06f : .62f) * (FromAfar ? .55f : 1);
        const bool Ignition = E.Element == TEXT("fire") && !Execution;
        const Tint C = Execution ? Gold : Ignition ? Fire : Pigment(Material);
        if (E.On && E.Damage > 0)
            Cue(ESign::Splinter, P - F * 14, F, Moon, Heavy ? 47 : 34, .21f);
        if (FTrack* Mark = State.Trails.Find(E.Target); Mark && Mark->MarkAt >= 0 && Mark->Cracked < 0)
        {
            Mark->Cracked = Time;
            Spray(Mark->Eye, Up * .26f, TEXT("glass"), .62f);
            Sparks(Mark->Eye, -F * .41, 6, .43f, Moon);
        }
        if (Execution)
        {
            // The final execution has its own moment before the result.
            // Leave the weapon and the start of the collapse unobscured.
            const bool Closing = Frame.VictorySeconds >= 0.f;
            Cue(ESign::Corona, P, F, Gold, Closing ? 79 : 165, Closing ? .26f : .68f);
            if (!Wood)
            {
                Spray(P, F * .33, TEXT("gold"), Closing ? .71f : 1.3f, 83);
                Spray(P, F * .42, TEXT("glass"), Closing ? .53f : .93f, 82);
            }
        }
        if (E.Move == TEXT("harvest"))
        {
            Cue(ESign::Stream, P, F, Gold, 70, .47f, E.By, Tau, .16f);
            Sparks(P, Side(F), 11, .73f, Gold);
            return;
        }

        // Offset the near half of a spray off the target's surface, so a
        // thrust viewed along the shaft still shows its point of resistance.
        Flare(P - F * 13, C, Execution ? 10.f : Sq(Power) * 4.8f, Execution ? .2f : Heavy ? .11f : .06f);
        if (Ignition)
        {
            // Three jets can hit a single oarsman in one tick. Retain a few
            // drops at the outside, with hotter oil and soot on the surface.
            // A real steam reaction has its own separate event.
            const V Surface = P - F * 12;
            Cue(ESign::Sear, Surface, F, Fire, 24 + 17 * Power, .39f);
            Spray(Surface, -F * .31f + Up * .42f, TEXT("ash"), .49f * Power);
            if (Material != TEXT("ash") && Material != TEXT("fire"))
                Spray(P, F, Material, Power * (Material == TEXT("water") ? .14f : .37f));
        }
        else if (Wood || !E.Killed || !Heavy) Spray(P - F * 5, F * .78f, Material, Power);
        if (Heavy && !Wood)
        {
            Sparks(P - F * 12, -F * .48f, 14, Power * .82f, Ignition ? Fire : Milk);
            if (Material == TEXT("water") && !Ignition) Cue(ESign::Pressure, P, F, Moon, Power * 74, .26f);
        }
        if (Material == TEXT("bronze")) Cue(ESign::Arc, P, F, Copper, 92 * Power, .35f);
        if (E.Crit || E.Element == TEXT("glass"))
            Spray(P, F, TEXT("glass"), .56f * Power);
        if (Ignition) Sparks(P, F * .67, 5, .64f, Fire);
        if (E.Element == TEXT("light")) Sparks(P, -F * .4, 13, .82f, Gold);
        if (E.Move == TEXT("loose") || E.Move == TEXT("arrow") || E.Move == TEXT("glass_arrow")
            || E.Move == TEXT("shot_1") || E.Move == TEXT("shot_2") || E.Move == TEXT("shot_3"))
        {
            const Tint Tip = E.Move == TEXT("arrow") ? Fire : Moon;
            Sparks(P, -F, 12, .8f, Tip);
            Cue(ESign::Streaks, P, -F, Tip, 71 * Power, .155f);
        }
        Cue(ESign::Flare, P, F, C, 23 * Power, Heavy ? .131f : .086f);
    }

    void FShow::Event(const FVigilEvent& E)
    {
        using S = ESign;
        using K = EFragment;
        const FName Type = E.Type, Move = E.Move, Kind = E.Kind;
        if (Type == TEXT("hit")) { Hit(E); return; }
        const FVigilBody* Source = Frame.Find(E.By);
        const FVigilBody* Target = Frame.Find(E.Target);
        if (Type == TEXT("impact") && KeeperEvent(E)) return;
        if (Source && Source->Kind == TEXT("horologist") &&
            (Type == TEXT("impact") || Type == TEXT("hourBroken") || Type == TEXT("swing") ||
             Type == TEXT("bossPhase") || Type == TEXT("spawn") || Type == TEXT("telegraph")))
        {
            HourEvent(E, *Source);
            return;
        }
        if (Type == TEXT("impact") && (WakeMove(Move) || Move == TEXT("sounder_scull")))
        {
            OarContact(E);
            return;
        }
        if (Source && Source->Kind == TEXT("bellfounder") &&
            (Type == TEXT("swing") || Type == TEXT("bellOpen") || Type == TEXT("bellSilenced")))
        {
            FoundryEvent(E, *Source);
            return;
        }
        const V Here = Vigil::World(E.X, E.Z, E.Y), P = Ground(Here);
        const V ForwardDir = Direction(E.Yaw);
        const V F = Unit(V(E.Dz, -E.Dx, 0), ForwardDir);
        const float R = E.Radius * 100;
        if (Type == TEXT("spawn"))
        {
            // Sunder is a single split. Two extra entry splashes would
            // identify both decoys before the player looks at the floor.
            if (Source && Source->Kind == TEXT("porphyry_empress") && Source->Variant != 0) return;
            if (Kind == TEXT("bellfounder") || (Source && Source->Kind == TEXT("bellfounder")))
            {
                // Furnace draught first. The moving rim continues shedding
                // hot cinders through the rest of the entrance.
                for (int32 J = 0; J < 59 * Density; ++J)
                {
                    const V D = TurnXY(J * Turn);
                    const V Vent = P + D * Between(65, 111) + Up * Between(7, 39);
                    if (J % 3 == 0)
                        Emit(K::Mist, Vent, Up * Between(112, 166) + D * 52, 0x332523, Between(39, 83), 1.21f, 44);
                    else
                        Emit(K::Spark, Vent, Up * Between(102, 379) + D * Between(24, 153), J % 2 ? Fire : Honey,
                             Between(1.61f, 3.57f), Between(.69f, 1.41f), 236);
                }
                Flare(P + Up * 75, Fire, 3.61f, .41f, 289);
                return;
            }
            const bool Boss = Source && Source->IsBoss();
            Cue(S::Ripple, P, F, Moon, Boss ? 325 : 145, .96f);
            Cue(S::Splash, P, F, Moon, Boss ? 178 : 73, .74f, E.By, Tau, Frame.State == TEXT("drowned") ? 1.09f : .12f);
            Spray(P + Up * 7, .28 * Up, TEXT("water"), Boss ? .86f : .49f);
        }
        else if (Type == TEXT("death"))
        {
            if (const FTrack* Track = State.Trails.Find(E.Id); Track && Track->MarkAt >= 0)
            {
                State.TransferPoint = Track->Eye;
                State.TransferTime = Time;
            }
            const float Height = Source ? Source->Height * 100 : 183;
            const V Body = P + Up * (Height * .49f);
            const FName Material = E.Material.IsNone() ? Matter(Kind) : E.Material;
            const bool LastBlow = Frame.VictorySeconds >= 0.f;
            Spray(Body, F * .37f, Material, LastBlow ? .77f : 1.34f, Height);
            if (Kind == TEXT("gilt_hound")) Spray(Body, F, TEXT("glass"), .7f, Height);
            if (Vigil::Boss(Kind))
            {
                if (!LastBlow) Cue(S::Corona, Body, F, Pigment(Material), 229, .83f);
                Flare(Body, Gold, LastBlow ? 4.6f : 11.f, LastBlow ? .19f : .275f, 460);
            }
            if (Frame.Practice.IsNone() && !Vigil::Hero(Kind) && Frame.Local() && Frame.Local()->Live())
            {
                for (int32 I = 0; I < (Vigil::Boss(Kind) ? 23 : 4); ++I)
                    Emit(K::Loot, P + Up * 41, TurnXY(I * Turn) * Between(74, 167) + Up * Between(170, 281),
                         Gold, Between(2.1f, 4.35f), Between(.63f, 1.03f), 516, Frame.LocalId);
            }
        }
        else if (Type == TEXT("impact"))
        {
            if (BoonImpact(E, Source, Target)) return;
            const FName Action = !Move.IsNone() ? Move : Source ? Source->Action : NAME_None;
            if (Action == TEXT("mattock_heavy"))
            {
                const V Head = Socket(E.By, TEXT("weaponTip"), Here);
                const V Strike = Ground(V::DistSquared2D(Head, Here) < Sq(49) ? Head : Here, 1.1f);
                const float Energy = Sat(E.Power);
                Cue(S::Quake, Strike, F, Copper, R > 0 ? R : 220 + 60 * Energy, .58f, E.By);
                Sparks(Strike, Up * .82, 24, .76f + Energy * .37f, Honey);
                Spray(Strike, Up * .34, TEXT("marble"), .93f + Energy * .24f);
                Flare(Strike + Up * 29, Copper, 3.52f, .15f, 224);
            }
            else if (Action == TEXT("windlass"))
            {
                const V Latch = Socket(E.By, TEXT("boltNock"), Here);
                Sparks(Latch, Up * .49, 4, .18f, Honey);
                Cue(S::Streaks, Latch, F, Milk, 9, .077f, E.By);
            }
            else if (Action == TEXT("illuminate"))
            {
                Cue(S::Blast, P, F, Fire, R > 0 ? R : 240, .72f, E.By);
                Spray(P + Up * 21, Up * .87, TEXT("glass"), .91f);
                Flare(P + Up * 49, Fire, 5.2f, .24f, 324);
                for (int32 J = 0; J < 33 * Density; ++J)
                {
                    const V D = TurnXY(Turn * J);
                    Emit(K::Leaf, P + D * Between(29, 122) + Up * 17,
                         D * Between(65, 155) + Up * Between(103, 294), Gold, Between(1.67f, 4.22f), .81f, 435);
                }
            }
            else if (Action == TEXT("water_echo") || Action == TEXT("undertow_echo"))
            {
                const Tint Colour = Action == TEXT("undertow_echo") ? Iris : Moon;
                Cue(S::ReturnWater, P, F, Colour, R, .43f, E.By);
                Flare(P + Up * 39, Colour, 2.62f, .13f, 194);
                for (int32 I = 0; I < 22 * Density; ++I)
                {
                    const V D = TurnXY(Turn * I);
                    Emit(K::Splash, P + D * 9 + Up * 6, D * Between(106, 322) + Up * Between(71, 225),
                         Colour, Between(1.15f, 2.97f), .59f);
                }
            }
            else if (Action == TEXT("undertow"))
            {
                // Immovable creatures can still be soaked. Keep the water
                // at the struck region for a boss with separate hit boxes.
                const bool Mobile = Target && Target->Live() && !Target->IsBoss();
                const V Toward = Source ? Unit(Flat(Source->World() - P, 0), -F) : -F;
                Cue(S::Undertow, P, Toward, Moon, FMath::Clamp(R + 22, 52.f, 103.f), .46f, Mobile ? E.Target : 0);
                Spray(P + Up * 17, Up * .23, TEXT("water"), .47f);
            }
            else if (Action == TEXT("cool_blood"))
            {
                if (E.Amount > 0 && Source)
                {
                    const float Fraction = Sat(E.Amount / 8.f);
                    const V Grip = Socket(E.By, TEXT("handL"), Source->World(.95f));
                    Cue(S::Stream, Grip, F, Mint, 19 + 12 * Fraction, .48f, E.By);
                    Cue(S::Ripple, P, F, Mint, R + 27 * Fraction, .41f);
                    Flare(Grip, Mint, 1.34f * Fraction, .15f, 91);
                }
            }
            else if (Action == TEXT("steam"))
            {
                Cue(S::Evaporate, P, F, Moon, R + 34, .67f);
                for (int32 I = 0; I < 13; ++I)
                {
                    const V A = TurnXY(I * Turn);
                    Emit(K::Mist, P + A * 19 + Up * Between(37, 109), A * 168 + Up * 196, Moon, Between(23, 63), .55f, 19);
                }
            }
            else if (E.Material == TEXT("glass") && Source && Source->Kind == TEXT("toxotes") && FMath::Abs(R - 400) < 1)
            {
                Cue(S::Net, P, F, Gem, R, 1.6f, E.By);
                Flare(P + Up * 63, Gem, 4.87f, .21f);
            }
            else if (Source && Source->Kind == TEXT("echo") && (Action == TEXT("rain") || Action == TEXT("raise_dome")))
            {
                Cue(Action == TEXT("rain") ? S::EchoRain : S::EchoDome, P, F, Iris, R, .56f, E.By);
                Flare(P + Up * 111, Iris, 4.86f, .17f);
                Spray(P + Up * 34, F * .22, TEXT("glass"), .93f);
            }
            else if (Action == TEXT("anchor"))
            {
                Cue(S::Chain, P, F, Copper, R, .81f);
                Cue(S::Splash, P, F, Moon, R, .67f);
                Spray(P + Up * 31, Up, TEXT("water"), 1.37f);
            }
            else if (Action == TEXT("vein") || (Action == TEXT("shipbreaker") && Source && !Source->IsHero()))
            {
                // The simulation samples each branch of the three-way fan
                // at 4 m intervals. Its event yaw still faces the middle ray.
                const V Ray = Source ? Unit(Flat(P - Source->World(), 0), F) : F;
                Cue(S::Erupt, P, Ray, Action == TEXT("vein") ? Gold : Copper, R, .5f);
                Sparks(P + Up * 5, Up, 14, .82f);
                Flare(P + Up * 76, Honey, 4.5f, .21f);
            }
            else if (Action == TEXT("silk_cut"))
            {
                Cue(S::Spin, P + Up * 103, F, Silver, R, .33f, E.By);
                Sparks(P + Up * 95, F * .24, 18, .94f, Quartz);
            }
            else if (Action == TEXT("slam"))
            {
                Cue(S::Lance, P, F, Moon, R, .54f);
                for (int32 I = 1; I <= 10; ++I)
                {
                    const V A = P + F * (I * R / 10.f);
                    Spray(A, Up, TEXT("water"), .62f);
                }
            }
            else if (Action == TEXT("harvest"))
            {
                // Harvest owns a single full attack silhouette, even in a crowd.
            }
            else if (E.Material == TEXT("bronze") && R > 620)
            {
                Cue(S::Bell, P, F, Gold, R, .78f);
                Flare(P + Up * 125, Honey, 7.8f, .32f, 553);
            }
            else
            {
                const Tint C = Pigment(E.Material);
                Cue(S::Ring, P, F, C, R, R > 600 ? .58f : .39f, E.By);
                Spray(P + Up * 16, Up * .43f, E.Material, R > 180 ? 1.05f : .55f);
                if (Action == TEXT("column")) Spray(P + Up * 15, Up, TEXT("gold"), .98f);
                if (Action == TEXT("flashpoint")) Flare(P + Up * 123, Fire, 9, .18f, 478);
            }
        }
        else if (Type == TEXT("skill"))
        {
            auto& T = State.Trails.FindOrAdd(E.By);
            T.Target = Ground(Vigil::World(E.Tx, E.Tz));
            if (Kind == TEXT("mark") && Target && (Target->Conditions & VigilCondition::Marked))
            {
                auto& Mark = State.Trails.FindOrAdd(Target->Id);
                Mark.MarkAt = Time; Mark.Cracked = -1;
                Mark.Eye = Target->World(Target->Height + .61f);
                Cue(S::Mark, Target->World(Target->Height), F, Gold, 88, .38f, Target->Id);
                Flare(Target->World(1), Gem, 4.f, .18f);
            }
            if (Kind == TEXT("rain")) Flare(Socket(E.By, TEXT("weaponTip"), P + Up * 144), Gem, 5, .22f);
            if (Kind == TEXT("roll_shot")) Cue(S::Dodge, P + Up * 12, F, Gem, 490, .53f, E.By);
            if (Move == TEXT("pinning_roll")) Cue(S::Dodge, P + Up * 8, F, Moon, 400, .45f, E.By);
        }
        else if (Type == TEXT("swing") && Source)
        {
            auto& T = State.Trails.FindOrAdd(E.By);
            if (Move == TEXT("iron_oath")) T.Iron = Time + FMath::Max(6.f, E.Power);
            if (Move == TEXT("shoulder_break"))
                Cue(S::Dodge, P + Up * 19, F, Honey, 350, .32f, E.By);
            if (Move == TEXT("harvest") || Move == TEXT("peal") || Move == TEXT("brine")
                || Move == TEXT("mace_heavy") || Move == TEXT("shipbreaker") || Move == TEXT("mace_3")
                || Move == TEXT("shield_rush") || Move == TEXT("keel_splitter") || Move == TEXT("needle_step")
                || Move == TEXT("mirror_guard") || Move == TEXT("bell_check"))
                Launch(*Source, Move, P, Socket(E.By, TEXT("weaponTip"), Source->World(1)), F, E.Radius);
            if (E.Weight == TEXT("heavy") && T.Full > 0 && Time - T.Full < 1)
            {
                const V Tip = Socket(E.By, TEXT("weaponTip"), Source->World(1));
                Cue(S::Charge, Tip, F, HeroColour(Source->Kind), 57, .24f);
                Sparks(Tip, F, 31, .73f);
                T.Full = 0;
            }
        }
        else if (Type == TEXT("loose"))
        {
            auto& Track = State.Trails.FindOrAdd(E.By);
            V Muzzle = Here;
            if (Kind == TEXT("cinder_arrow") && Time - Track.MuzzleAt < .091f)
                Muzzle = Socket(E.By, TEXT("arrowTip"), Track.Muzzle);
            // The two chord boons originate at a struck body or parry,
            // including at melee range where muzzle correction would snap
            // the glass to a different point.
            const bool Secondary = Kind == TEXT("glass_shard") &&
                (Move == TEXT("starfall") || Move == TEXT("clear_pane"));
            if (Source && !Secondary && (Source->IsHero() || Source->Kind == TEXT("echo")) && Kind != TEXT("bronze_wave"))
            {
                if (Kind == TEXT("bolt") || Kind == TEXT("glass_script"))
                    Muzzle = Socket(E.By, TEXT("muzzle"), Time - Track.MuzzleAt < .091f ? Track.Muzzle : Here);
                else if (Kind == TEXT("fire_jet") || Kind == TEXT("brine_jet") || Kind == TEXT("fire_pot"))
                    Muzzle = Socket(E.By, TEXT("weaponTip"), Here);
                else if (Time - Track.MuzzleAt < .091f) Muzzle = Track.Muzzle;
                else if (Kind != TEXT("arrow") && Kind != TEXT("glass_arrow"))
                    Muzzle = Socket(E.By, TEXT("weaponTip"), Here);
            }
            if (Kind == TEXT("fire_jet") || Kind == TEXT("brine_jet")) Track.Ready = 0;
            if (V::DistSquared(Muzzle, Here) > 245 * 245) Muzzle = Here;
            auto& Shot = State.Flights.FindOrAdd(E.Projectile);
            Shot.Start = Muzzle; Shot.Position = Here; Shot.Offset = Muzzle - Here;
            Shot.Dir = F; Shot.Kind = Kind; Shot.Move = Move; Shot.Power = E.Power;
            Shot.Seeking = Secondary && E.Target > 0;
            Shot.Born = Shot.Last = Time;
            const bool Arrow = Kind == TEXT("arrow") || Kind == TEXT("glass_arrow");
            const bool Arcane = Kind == TEXT("glass_shard") || Arrow;
            if (Arrow || Kind == TEXT("great_fire") || Kind == TEXT("fire_pot"))
                Cue(S::Charge, Muzzle, F, Arrow ? Moon : Fire, 32 + 38 * E.Power, .22f);
            // The mechanical release is the sliding string and the two
            // feathers on the 38 cm quarrel. No flame or shock flash.
            if (Kind == TEXT("bolt")) return;
            if (Kind == TEXT("glass_script"))
            {
                const Tint Colour = BurningScript(Move, E.Power) ? Fire : Quartz;
                Flare(Muzzle, Colour, 1.61f + E.Power, .102f, 142);
                Cue(S::Arc, Muzzle, F, Colour, 23 + E.Power * 11, .152f);
            }
            else if (Secondary)
            {
                const Tint Colour = Shot.GlassTint(E.Projectile);
                Cue(S::Arc, Here, F, Colour, 27, .14f);
                Sparks(Here, F, 4, .44f, Colour);
                Flare(Here, Colour, 1.42f, .096f, 132);
            }
            else if (Kind == TEXT("brine_jet"))
                Flare(Muzzle, Moon, 1.69f + E.Power, .103f, 139);
            else if (Kind != TEXT("bronze_wave"))
                Flare(Muzzle, Arcane ? Gem : Fire, 2.3f + E.Power * 4.f, .133f, 180);
        }
        else if (Type == TEXT("land"))
        {
            V Velocity = F;
            if (auto* Shot = State.Flights.Find(E.Projectile))
            {
                Velocity = Shot->Dir;
                Shot->Position = Here;
                Shot->Last = Time - .001f;
            }
            if (Kind == TEXT("glass_script"))
            {
                const bool Last = BurningScript(Move, E.Power);
                const Tint Colour = Last ? Honey : Quartz;
                Spray(Here, -Velocity * .31 + Up * .39, TEXT("glass"), .51f + .47f * E.Power);
                Cue(S::Arc, Here, Velocity, Colour, 49 + E.Power * 27, .29f);
                Flare(Here, Colour, 1.84f, .14f);
                if (Last) Cue(S::Sear, Here, Velocity, Fire, 41, .42f);
            }
            else if (Kind == TEXT("brine_jet"))
            {
                const V Rebound = -Velocity * .52 + Up * .34;
                Cue(S::Pressure, Here, Rebound, Moon, 46 + E.Power * 16, .29f);
                Spray(Here, Rebound, TEXT("water"), .68f);
                Flare(Here, Moon, 1.36f, .11f, 133);
            }
            else if (Kind == TEXT("ember") || Kind == TEXT("great_fire") || Kind == TEXT("fire_pot") || Kind == TEXT("fire_jet"))
            {
                const bool Great = Kind == TEXT("great_fire") || Kind == TEXT("fire_pot");
                const float Splash = FMath::Max(Great ? 228.f : 52.f, E.Splash * 100);
                Cue(S::Blast, Here, F, Fire, Splash, Great ? 1.04f : .47f, E.By);
                Sparks(Here, Up * .59, Great ? 93 : 16, Great ? 1.36f : .69f, Fire);
                Flare(Here + Up * 33, Fire, Great ? 10.f : 3.6f, Great ? .32f : .14f, Splash + 185);
            }
            else if (Kind == TEXT("glass_shard") && (Move == TEXT("starfall") || Move == TEXT("clear_pane")))
            {
                const auto* Path = State.Flights.Find(E.Projectile);
                const Tint Colour = Path ? Path->GlassTint(E.Projectile) : Move == TEXT("starfall") ? Honey : Moon;
                Spray(Here, -Velocity * .4f, TEXT("glass"), .32f);
                Cue(S::Arc, Here, Velocity, Colour, 41, .22f);
                Flare(Here, Colour, 1.54f, .11f);
            }
            else if (E.Material == TEXT("glass"))
            {
                Spray(Here, -F * .55, TEXT("glass"), .78f);
                Cue(S::Arc, Here, F, Moon, 82, .35f);
                Flare(Here, Gem, 3.5f, .13f);
            }
            else if (E.Material == TEXT("marble"))
            {
                Sparks(Here, -F, 17, .53f);
                if (Kind == TEXT("arrow") || Kind == TEXT("cinder_arrow") || Kind == TEXT("bolt"))
                {
                    const float D = Sight(Here, 108, F);
                    const bool StoneHit = D < 107;
                    const V Tip = StoneHit ? Here + F * (D + 3) : Ground(Here);
                    const bool Bolt = Kind == TEXT("bolt");
                    Cue(Bolt ? S::Bolt : S::Arrow, Tip, StoneHit ? Velocity : Unit(F - Up * .36f),
                        Bolt ? 0x63727d : Kind == TEXT("arrow") ? Gem : Fire,
                        Bolt ? 38 : 77, 2.6f, 0, StoneHit ? 0 : float(Here.Z - Floor));
                }
                else Spray(Here, -F, TEXT("glass"), .49f);
            }
        }
        else if (Type == TEXT("dodge") || Type == TEXT("perfectDodge"))
        {
            const bool Perfect = Type == TEXT("perfectDodge");
            if (!Perfect && Move == TEXT("river_step"))
            {
                const float Tide = E.Power > 0 ? Sat(E.Power) : 1.f;
                const float Distance = Source && Source->Kind == TEXT("echo") ? 280 + 70 * Tide : 380 + 95 * Tide;
                Cue(S::RiverStep, P + Up * 13, F, Moon, Distance, .5f, E.By, Tide);
                Cue(S::Ripple, P, F, Mint, 93 * Tide, .49f);
            }
            else if (Perfect && Source && Source->Kind == TEXT("toxotes"))
            {
                Cue(S::Ghost, P, F, Gem, 179, .43f, E.By);
                Flare(P + Up * 104, Gem, 6.2f, .19f);
            }
            else
                Cue(Perfect ? S::Corona : S::Dodge, P + Up * (Perfect ? 72 : 23), F,
                    Perfect ? Gem : Moon, Perfect ? 102 : 320, Perfect ? .44f : .38f, E.By);
            if (!Perfect && Source && Source->Kind == TEXT("alchemist"))
                State.Trails.FindOrAdd(E.By).Ready = Time + (Source->Build.Talents.Contains(TEXT("quick_pump")) ? 6.f : 4.f);
        }
        else if (Type == TEXT("shatter"))
        {
            if (Kind == TEXT("quadriga") && E.Material == TEXT("bronze"))
            {
                // The bridle may break on either side, including both inner
                // polls. Use the simulation contact before it hides that neck.
                const V Dir = Side(F) * ((E.Id & 1) ? -.69 : .69) + F * .31;
                Cue(S::Break, Here, F, Copper, R, .41f);
                Spray(Here, Dir, TEXT("bronze"), 1.54f, 52);
                Sparks(Here, -Up * .53 + Dir, 51, 1.12f, Fire);
                for (int32 I = 0; I < 17; ++I)
                    Emit(K::Cinder, Here + TurnXY(I * Turn) * 23, (Dir + TurnXY(I * Turn)) * Between(111, 314)
                         + Up * Between(-114, 89), Coal, Between(3.5f, 9.6f), Between(.69f, 1.48f));
                Flare(Here, Fire, 8.42f, .24f, 352);
                return;
            }
            const bool Dome = E.Element == TEXT("glass") && R > 530;
            Cue(S::Ring, P, F, Dome ? Moon : Gold, R, .52f);
            Flare(P + Up * (Dome ? 219 : 97), Dome ? Moon : Gold, 8.91f, .25f, Dome ? 571 : 273);
            if (Dome)
            {
                for (int32 I = 0; I < 191 * Density; ++I)
                {
                    const float Phi = 1.5f * Rand();
                    const V N = TurnXY(I * Turn);
                    const V Start = P + N * (499 * Cos(Phi)) + Up * (499 * Sin(Phi));
                    Emit(K::Gemstone, Start, N * Between(110, 355) + Up * Between(-143, 191), Jewels[I % 6], Between(3, 10), Between(.59f, 1.11f));
                    if (I % 2 == 0) Emit(K::Spark, Start, N * 284, Gold, 1.94f, .64f);
                }
            }
            else
            {
                Spray(P + Up * 81, Up * .36, TEXT("gold"), 1.3f);
                Spray(P + Up * 87, F, TEXT("glass"), .68f);
            }
        }
        else if (Type == TEXT("leaf"))
        {
            const V At = Target ? Target->World(1) : P + Up * 89;
            if (E.On && Source && Target != Source)
                Cue(S::Stream, Source->World(1), F, Gold, 64, .48f, E.Target);
            if (E.Broken) Cue(S::Ring, P, F, Gold, 300, .46f);
            Spray(At, Up * .23, TEXT("gold"), E.Broken ? 1.27f : .59f);
            Flare(At, Gold, E.Broken ? 6.5f : 3.4f, .17f);
        }
        else if (Type == TEXT("ignite"))
        {
            Sparks(P + Up * 16, Up * .58, 42, .78f, Fire);
            Cue(S::Ignite, P, F, Fire, R, .37f, E.By);
            Flare(P + Up * 68, Fire, 6.4f, .26f, R + 167);
        }
        else if (Type == TEXT("bossPhase"))
        {
            const V Center = Source ? Source->World(Source->Height * .52f) : P + Up * 155;
            const Tint C = Pigment(Matter(Kind));
            Cue(S::Corona, Center, F, C, 216, .79f);
            Spray(Center, Up * .42f, Matter(Kind), 1.52f, 158);
            Flare(Center, C, 12, .38f, 585);
        }
        else if (Type == TEXT("anchor"))
        {
            const V End = P + F * 400;
            Cue(S::Splash, End, F, Moon, 150, .62f);
            if (E.Broken)
            {
                Cue(S::Break, End + Up * 21, F, Gold, 158, .49f);
                Spray(End + Up * 19, Up * .32f, TEXT("bronze"), 1.24f);
            }
        }
        else if (Type == TEXT("tickDamage"))
        {
            if (E.Element == TEXT("fire")) Sparks(Here, Up, 7, .33f, Fire);
            else Spray(Here, F * .22, Target && Target->Kind == TEXT("practice_post") ? TEXT("wood") : TEXT("flesh"), .29f);
        }
        else if (Type == TEXT("stagger") || Type == TEXT("guardBreak") || Type == TEXT("down"))
        {
            const V Chest = Target ? Target->World(Target->Height * .56f) : P + Up * 103;
            const bool Broken = Type != TEXT("stagger");
            if (Broken) Cue(S::Break, Chest, F, Copper, 88, .4f);
            Sparks(Chest, Up * .38, Broken ? 25 : 11, Broken ? .68f : .4f, Honey);
        }
        else if (Type == TEXT("watchStart") || Type == TEXT("waveStart"))
        {
            if (Type == TEXT("watchStart"))
                for (int32 I = 0; I < 12; ++I)
                    if (Frame.Lamps & (1 << I))
                    {
                        const V L = LampSite(I);
                        Cue(S::DawnLamp, L, Up, Honey, 147, .89f, 0, Tau, .024f * I);
                        Sparks(L, -Up * .23, 13, .55f);
                    }
        }
        else if (Type == TEXT("loot") || Type == TEXT("watchClear"))
        {
            if (Frame.Practice.IsNone() && Type == TEXT("loot") && E.By == Frame.LocalId)
                for (int32 I = 0; I < 24; ++I)
                    Emit(K::Loot, P + TurnXY(I * Turn) * 63 + Up * 19, Up * Between(155, 380), Gold, 3.2f, Between(.64f, 1.12f), 516, E.By);
        }
        else if (Type == TEXT("heal") || Type == TEXT("revived") || Type == TEXT("boon") ||
                 Type == TEXT("oath") || Type == TEXT("ringOut") || (Type == TEXT("over") && E.Result == TEXT("dawn")))
        {
            const bool Dawn = Type == TEXT("ringOut") || Type == TEXT("over");
            const bool Healing = Type == TEXT("heal") || Type == TEXT("revived");
            const bool Small = Type == TEXT("heal") && E.Amount < 15;
            const Tint Colour = Dawn ? Milk : Healing ? Mint : Type == TEXT("boon") ? Gold : Purple;
            if (!Small) Cue(Dawn ? S::Dawn : S::Gift, P, F, Colour, Dawn ? 3150 : Healing ? 86 : 245, Dawn ? 2.6f : .82f);
            if (!Small) Flare(P + Up * 89, Colour, Dawn ? 8.f : 3.3f, .49f, Dawn ? 581 : 239);
            for (int32 I = 0; I < (Small ? 6 : 33); ++I)
            {
                const V A = TurnXY(I * Turn);
                Emit(Healing ? K::GlowFly : K::Leaf, P + A * Between(21, 53), A * 17 + Up * Between(138, 297),
                     Colour, Between(1.18f, 3.3f), Between(.44f, 1.1f), 81);
            }
        }
    }
}
