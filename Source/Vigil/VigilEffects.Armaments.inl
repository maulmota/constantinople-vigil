namespace VigilFX
{
    // The two blue cabochons on the brass covers each sit inside eight
    // compass rays. Cast their pattern onto the paving under the writing
    // hand. No perimeter circle, so it cannot read as an area warning.
    static void PageRosette(FShow& FX, const V& P, const V& F, float R, float Gain, Tint Colour)
    {
        if (R < 2 || Gain < .01f) return;
        if (FX.WarningAt(P, .82f * R)) Gain *= .14f;
        const V X = Side(F);
        FX.Sheet(Hot(Colour, .42f * Gain, Halo), P, R * 1.31f);
        for (int32 J = 0; J < 8; ++J)
        {
            const V D = Rotate(F, X, J * (Tau / 8));
            const V Root = P + D * (.14f * R);
            const V Knee = P + D * (.39f * R);
            const V End = P + D * (J % 2 ? .79f * R : R);
            const V Edge = Side(D) * (.081f * R);
            FX.Patch(Glass(Colour, .49f * Gain, 1.47f), Root, Knee + Edge, End, Knee - Edge);
            FX.Beam(Hot(Milk, 1.69f * Gain, Stroke), Root, End, .115f * R, .016f * R, .82f, .16f, true);
        }
        FX.Panel(Glass(Lapis, .93f * Gain, 1.07f, Bead), P, X * (.26f * R), F * (.26f * R));
        FX.Sheet(Hot(Moon, 1.47f * Gain, Bead), P, .137f * R);
    }

    V FShow::Brace(const FVigilBody& B, const V& Default) const
    {
        if (B.Build.WeaponSet != TEXT("mattock")) return Socket(B.Id, TEXT("shield"), Default);
        const V Rear = Socket(B.Id, TEXT("handR"), Default);
        const V Front = Socket(B.Id, TEXT("handL"), Default);
        return Along(Rear, Front, .61f);
    }

    V FShow::Armament(const FVigilBody& B, FTrack& T, const V& Base, const V& Tip, int32 Age)
    {
        const FName A = B.Action, Set = B.Build.WeaponSet;
        const V F = Direction(B.Yaw), Across = Side(F);
        const int32 Elapsed = Age - B.Windup;
        const bool Active = Elapsed >= 0 && Elapsed < B.Active;
        const float Cast = Sat(Age / float(FMath::Max(1, B.Windup)));
        const float Charge = Sat(B.Charge);
        const bool Hold = A == TEXT("charge");
        if (Set == TEXT("mattock"))
        {
            if (A == TEXT("guard") || A == TEXT("guard_hit") || A == TEXT("perfect_guard"))
            {
                const V Aft = Socket(B.Id, TEXT("handR"), Along(Base, Tip, .3f));
                const V Fore = Socket(B.Id, TEXT("handL"), Along(Base, Tip, .6f));
                Beam(Hot(Honey, .76f, Foil), Aft, Fore, 5.3f, 6.3f, .31f, .93f);
            }
            if ((A == TEXT("mattock_heavy") && Elapsed < 0) || Hold)
            {
                const float Heat = Hold ? Charge : FMath::Max(Cast, Charge);
                const V Edge = Along(Tip, Base, .12f);
                Beam(Hot(Copper, 1.08f * Heat, Foil), Edge, Tip, 1.4f, 13.4f);
                if (Chance(19 * Heat)) Emit(EFragment::Spark, Tip, Up * 51 - F * 93, Gold, .95f, .28f, 328);
            }
            if (A == TEXT("shoulder_break") && Active)
            {
                const V Chest = Socket(B.Id, TEXT("chest"), B.World(1.29f));
                const V Shoulder = Along(Chest, Socket(B.Id, TEXT("handL"), Chest - Across * 22), .37f);
                const float Drive = Sat((B.Active - Elapsed) / 5.f);
                for (int32 J : {-1, 1})
                {
                    const V Root = Shoulder + Across * (24 * J);
                    Beam(Hot(Honey, 1.21f * Drive, Ribbon), Root, Root - F * 147 - Up * 25 + Across * J * 23,
                         18, .51f, 1, 0);
                }
                if (Chance(59 * Drive))
                    Emit(EFragment::MarbleChip, Ground(Shoulder, 7), -F * 199 + Up * 148, Marble, 2.24f, .47f);
            }
            return Tip;
        }

        const V Muzzle = Socket(B.Id, TEXT("muzzle"), Tip);
        if (Set == TEXT("crossbow"))
        {
            // String, latch and seated shaft belong to the moving weapon.
            // Only mark their line of travel. The separate 38 cm bolt is
            // created at the physical rail exit on the first free frame.
            T.Muzzle = Muzzle; T.MuzzleAt = Time;
            const V Latch = Socket(B.Id, TEXT("boltNock"), Muzzle - F * 38);
            if (Hold || (Elapsed < 0 && (A == TEXT("quarrel") || A == TEXT("pinning_roll"))))
            {
                const float Load = Hold ? Charge : Cast;
                const V Line = Unit(Muzzle - Latch, F);
                const V Sightline = Unit(V::CrossProduct(Up, Line), Across);
                for (int32 J : {-1, 1})
                {
                    const V Offset = Sightline * (J * 2.6) + Up * 1.25;
                    Beam(Hot(Moon, 1.4f * Load, Foil), Latch + Offset, Muzzle + Offset, 1.4f, 2.9f, .31f, 1);
                }
            }
            return Muzzle;
        }
        if (Set != TEXT("codex")) return Tip;
        T.Muzzle = Muzzle; T.MuzzleAt = Time;
        const bool Writing = A == TEXT("glyph_1") || A == TEXT("glyph_2") || A == TEXT("glyph_3") ||
                             A == TEXT("palimpsest") || A == TEXT("illuminate");
        const bool Ink = Hold || (Writing && Elapsed < 0);
        const bool Ignition = A == TEXT("illuminate") || BurningScript(Hold ? FName(TEXT("palimpsest")) : A, Charge);
        const Tint Colour = Ignition ? Honey : Moon;
        const V Left = Socket(B.Id, TEXT("pageL"), Tip - Across * 16);
        const V RightEdge = Socket(B.Id, TEXT("pageR"), Tip + Across * 16);
        const V Gutter = Along(Left, RightEdge, .5f);
        if (B.IsHero() && (Ink || (Writing && Elapsed < 20)))
        {
            const float Light = Ink ? .26f + .74f * (Hold ? Charge : Cast) : Sat(1 - Elapsed / 20.f);
            const V Projection = Ground(Gutter + F * 62 - Across * 17, .32f);
            PageRosette(*this, Projection, F, 31 + 22 * Light, Light, Colour);
        }
        if (A == TEXT("folio_check") && (Elapsed < 0 || Active))
        {
            FolioFan(B.World(), F, Left, RightEdge, Active ? 1.f : Sq(Cast), !B.IsHero());
        }
        if (Ink)
        {
            const float Strength = Hold ? Charge : Cast;
            const float Gain = .23f + .77f * Strength;
            for (int32 J = 0; J < 5; ++J)
            {
                const V Corner = (J & 1) ? Left : RightEdge;
                const V Start = Along(Corner, Gutter, .14f + .14f * J);
                const float S = Frac(Time * 1.87f + J * .2f);
                const V Node = Along(Start, Muzzle, S) + Up * (31 * S * (1 - S));
                Shard(Lit(J % 2 ? Gold : Colour, .57f, Gain * 1.76f), Node, Up * (2.23f * Gain),
                      Across * (1.16f * Gain), F * .65);
            }
            Billboard(Hot(Colour, 2.44f * Gain, Star), Muzzle, 5 + 4 * Strength, 8 + 7 * Strength, Time * 1.31f);
            if (Ignition) Flame(Muzzle, 11, 17, B.Id, Gain, 2.18f, Up * 2, .31f);
            Lamp(Muzzle + Up * 7, Colour, Gain * 1.86f, 119);
        }
        return Muzzle;
    }

    // The real boards stop at arm's length. Extend translucent leaves from
    // their moving corners to the 142 degree contact arc at the active tick.
    void FShow::FolioFan(const V& Origin, const V& F, const V& LeafA, const V& LeafB, float Opening, bool Hostile)
    {
        if (Opening < .015f) return;
        const V X = Side(F);
        const V Spine = Along(LeafA, LeafB, .5f);
        const bool Flipped = V::DotProduct(X, LeafB - LeafA) < 0;
        const V First = Flipped ? LeafB : LeafA, Last = Flipped ? LeafA : LeafB;
        const Tint Rim = Hostile ? Pearl : Moon;
        const Tint Pane = Hostile ? 0x7966b2 : 0x4c85bb;
        const float Half = FMath::DegreesToRadians(71.f);
        const V Root = Flat(Origin, float(Spine.Z));
        V Previous = V::ZeroVector, Above = Previous, Below = Previous;
        bool Joined = false;
        constexpr int32 FoldCount = 16;
        for (int32 J = 0; J <= FoldCount; ++J)
        {
            const float U = J / float(FoldCount);
            const V DirectionOfLeaf = Rotate(F, X, Half * (2 * U - 1));
            const float Length = Sight(Root, 135.f, DirectionOfLeaf);
            if (Length < 10) { Joined = false; continue; }
            const V Hinge = Along(First, Last, U);
            const V End = Along(Hinge, Root + DirectionOfLeaf * Length, Opening);
            const V Peak = End + Up * ((J & 1 ? 21 : 34) * Opening);
            const V Base = End - Up * ((J & 1 ? 35 : 45) * Opening);
            if (Joined)
            {
                const float Fill = Opening * (J & 1 ? .19f : .27f);
                Patch(Glass(Pane, Fill, 1.14f, Vein + (J & 3)), Above, Peak, Base, Below);
                Beam(Hot(Rim, 1.31f * Opening, Foil), Above, Peak, 2.54f);
                Beam(Hot(Rim, .93f * Opening, Stroke), Previous, End, 3.9f);
                Beam(Hot(Rim, .97f * Opening, Foil), Below, Base, 2.14f);
            }
            if (J % 4 == 0)
            {
                Beam(Hot(Rim, 1.34f * Opening, Foil), Peak, Base, 2.85f);
                Beam(Hot(Rim, .81f * Opening, Ribbon), Hinge, End, 1.8f, 6.1f);
            }
            Previous = End; Above = Peak; Below = Base; Joined = true;
        }
    }

    // Same dimensions and materials as the quarrel seated on the rail.
    // The point, two crimson-tipped flights and ferrule rotate with its path.
    void FShow::Quarrel(const V& Tip, const V& Dir, float Length, Tint Colour, float Charge)
    {
        if (Length < 1) return;
        const float Scale = Length / 38.f;
        const V U = Unit(V::CrossProduct(Up, Dir), Right), Nock = Tip - Dir * Length;
        const V Axis = Dir * Scale;
        Rod(Lit(0xb58550, .03f, .12f, Stone), Nock, Nock + Axis * 31.5, .65f * Scale, .65f * Scale);
        Rod(Lit(0xd3a15c, .83f, .37f, Metal), Nock + Axis * 29.8, Nock + Axis * 31.9, .9f * Scale, .9f * Scale);
        const FBrush Bodkin = Lit(Colour, .73f, .32f + Charge * 1.46f, Metal);
        Rod(Bodkin, Nock + Axis * 31.9, Nock + Axis * 32.9, .9f * Scale, 1.4f * Scale, 4);
        Rod(Bodkin, Nock + Axis * 32.9, Tip, 1.4f * Scale, 0, 4);
        for (int32 J : {-1, 1})
        {
            const V Outward = U * (Scale * J);
            const V A = Nock + Axis * 2.8, B = Nock + Axis * 10.1;
            const V C = A + Outward * 2.16 + Axis * .29;
            const V D = B + Outward * .94 - Axis * 1.76;
            Patch(Lit(0xefddb1, .03f, .23f, Linen), A, C, D, B);
            Patch(Lit(0xa32525, .03f, .21f, Linen), C, C + Outward * .44, D + Outward * .27, D);
        }
        if (Charge > .05f)
            Beam(Hot(Moon, Charge * .72f, Stroke), Tip, Nock + Axis * 30, 1.9f, .5f, 1, .27f);
    }

    void FShow::Script(const V& Tip, const V& Dir, FName Move, float Power, int32 Id)
    {
        // Twisted slivers of manuscript glass with a gilded calligraphic
        // stroke. Pairs travel around the quill on a charged palimpsest.
        const bool Charged = Move == TEXT("palimpsest");
        const bool Burning = BurningScript(Move, Power);
        const Tint Hue = Burning ? Honey : Charged ? Quartz : Moon;
        const float R = Charged ? 17 + Power * 9 : 12;
        const V U = Unit(V::CrossProduct(Up, Dir), Right), W = Unit(V::CrossProduct(Dir, U), Up);
        const float Twist = Id * Turn + Time * 7.6f;
        const V Cross = Rotate(U, W, Twist);
        const V Rise = Unit(V::CrossProduct(Dir, Cross), Up);
        const V Center = Tip - Dir * R;
        Shard(Lit(Burning ? Copper : Gem, .66f, 1.65f, Vein + (Id & 3)), Center, Dir * R,
              Cross * (R * .36f), Rise * (.25f * R), true);
        for (int32 J = 0; J < (Charged ? 2 : 1); ++J)
        {
            V Prev = Tip;
            for (int32 K = 1; K <= 13; ++K)
            {
                const float S = K / 13.f;
                const float Curl = S * 5.38f + UE_PI * J;
                const V D = Rotate(Cross, Rise, Curl);
                const V P = Tip - Dir * (S * 2.62f * R) + D * ((.27f + .78f * S) * R);
                Beam(Hot(J ? Gold : Hue, 1.78f, Foil), Prev, P, 2.4f, 1.9f);
                if ((K % 4) == 2)
                    Shard(Lit(Gold, .54f, 1.72f), P, D * (R * .22), Dir * (R * .11), Rise * .91);
                Prev = P;
            }
        }
        if (Burning) Flame(Center, R, 2 * R, Id, .91f, 2.33f, -Dir * 32, .45f);
        Shine(Center, R * 1.55f, Hue, .42f);
        Lamp(Center, Hue, Charged ? 1.69f : .78f, R * 7.4f);
    }

    void FShow::Inscription(const FVigilField& Zone, const V& P, float R)
    {
        const FVigilBody* Caster = Frame.Find(Zone.By);
        const bool Hostile = (Caster && !Caster->IsHero()) || Warnings.ContainsByPredicate([&](const FThreat& W)
        {
            return W.By == Zone.By && W.Move == TEXT("illuminate") && W.Red;
        });
        const float Progress = Sat((Frame.Tick - Zone.Start) / float(FMath::Max(1, Zone.Until - Zone.Start)));
        const float Rise = Out((Progress + 1.f / 30.f) * 5.1f);
        if (Rise <= 0 || R < 1) return;
        // The open vellum finishes writing from the spine outwards. Restrict
        // all lettering to the centre so a hostile warning stays readable.
        // Fix the page's orientation at placement. A dodge during the
        // half-second delay must not pivot the manuscript under the target.
        FResidue& Page = State.Fields.FindOrAdd(Zone.Id);
        if (Page.Kind != Zone.Kind || Page.Last < 0)
        {
            Page.Kind = Zone.Kind;
            Page.P = Caster ? Caster->World() : P - East;
        }
        Page.Last = Time;
        const V F = Unit(Flat(P - Page.P, 0), East);
        const V X = Side(F);
        const float Width = R * .62f, Height = R * .47f;
        const Tint Edge = Hostile ? Copper : Honey;
        const V Center = P + Up * .24;
        for (int32 Leaf : {-1, 1})
        {
            const V D = X * Leaf;
            const V First = Center + D * 4, Last = First + D * (Width * Rise);
            const V SideA = F * Height, SideB = SideA * .91;
            Patch(Glass(0x281a2c, Hostile ? .49f : .72f, .81f, Linen),
                  First - SideA, First + SideA, Last + SideB, Last - SideB);
            const FBrush Lead = Glass(Edge, Rise * .86f, 1.06f);
            Beam(Lead, First - SideA, First + SideA, 3.4f, -1, 1, 1, true);
            Beam(Lead, Last - SideB, Last + SideB, 3.4f, -1, 1, 1, true);
            for (int32 Sign : {-1, 1})
                Beam(Lead, First + SideA * Sign, Last + SideB * Sign, 2.5f, -1, 1, 1, true);
            // The miniature occupies the upper third of each leaf. Begin
            // the text underneath it instead of writing across the enamel.
            if (!Hostile)
                PageRosette(*this, Along(First, Last, .5f) + F * (Height * .48f), F,
                            Width * Rise * .313f, Rise, Honey);
            for (int32 I = 0; I < 7; ++I)
            {
                const float Ink = Sat(Progress * 9.5f - I - .63f);
                if (Ink <= 0) break;
                const V Base = First + F * (Height * (Hostile ? .69f - .23f * I : -.042f - .127f * I));
                const float Len = Width * Rise * (.77f + .11f * Sin(I * 5 + Leaf));
                for (int32 Word = 0; Word < 4; ++Word)
                {
                    const float StrokeAt = Sat(Ink * 4 - Word);
                    if (StrokeAt <= 0) break;
                    const V Start = Base + D * (Width * Rise * .094f + Len * Word * .25f);
                    const V Finish = Start + D * (Len * .198f * StrokeAt);
                    Beam(Hot(I == 0 ? Milk : Edge, (Hostile ? .83f : 1.58f) + .42f * Progress, Foil), Start, Finish,
                         I ? 3.1f : 5.7f, I ? 2.1f : 4.1f, 1, 1, true);
                    if (!Word && !I) Panel(Hot(Quartz, 1.36f, Foil), Start, D * 8, F * 8);
                }
            }
            if (Progress > .57f && Chance(62))
                Emit(EFragment::Spark, Along(First, Last, Rand()) + F * Between(-78, 78) + Up * 8,
                     D * Between(12, 59) + Up * Between(62, 133), Honey, 1.33f, .47f, 127);
        }
        if (!Hostile) BurningFootprint(Center, R, Rise);
        Lamp(Center + Up * 43, Honey, 1.13f + 2.13f * Sq(Progress), R);
    }

    void FShow::Quake(const FSign& S)
    {
        const float T = Sat(S.Age / S.Life);
        const float R = S.Radius * Out(T * 2.94f);
        if (R < .15f) return;
        const V Center = Ground(S.P, .74f);
        for (int32 J = 0; J < 15; ++J)
        {
            const V D = TurnXY(Tau * J / 15 + .11f * Sin(J * Turn));
            const V X = Side(D);
            const float Length = Sight(Center, R * (.83f + .17f * Cos(J * 5.8f)), D);
            if (Length < 1) continue;
            V Prev = Center;
            for (int32 K = 1; K <= 6; ++K)
            {
                const float U = K / 6.f;
                const V Q = Center + D * (U * Length) + X * (Length * .061f * Sin(K * 4 + J * 27));
                Beam(Glass(0x251614, .91f * (1 - T), .54f), Prev, Q, 7 - 4 * U, 6 - 5 * U, 1, 1, true);
                Beam(Hot(Copper, 1.97f * Sq(1 - T), Stroke), Prev, Q, 5 - 3 * U, 4 - 3 * U, 1, 1, true);
                Prev = Q;
            }
            const V End = Center + D * Length;
            const float Size = (2.4f + Sq(Sin(J * Turn)) * 5.2f) * (1 - T);
            const float Lift = (38 + 22 * Cos(J * 2.1f)) * Sin(UE_PI * T);
            const V Chip = End + Up * (Lift + Size * 1.4f);
            Shard(Lit(J % 3 ? Marble : Copper, .14f, .13f, Stone), Chip, Rotate(D, Up, T * 9 + J) * Size,
                  X * Size * .89, Rotate(Up, -D, T * 9 + J) * Size * .43);
        }
    }
}
