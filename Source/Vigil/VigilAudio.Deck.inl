// Private members of FDirector. The selection borrows a small gesture from
// the eventual action. Only the owner hears the card, the whole room votes.
    int LastBoon = -1, LastOath = -1;
    unsigned Chords = 0;

    void Chord(const FVigilBody& Owner, FName Move)
    {
        const FName Family=VigilDeck::Material(Move);
        if (Family==FName{} || VigilDeck::Count(Owner.Boons,Family)!=3) return;
        const unsigned Bit=Family==TEXT("flame") ? 1u : Family==TEXT("gold") ? 2u :
                           Family==TEXT("bronze") ? 4u : Family==TEXT("water") ? 8u :
                           Family==TEXT("glass") ? 16u : 0u;
        if (!Bit || (Chords&Bit)) return;
        Chords|=Bit;
        if (Packet.Ear.Effects<=0) return;
        // The question is the card. Put the answer clear of its attack.
        if (Family==TEXT("flame")) Play("ignite", {}, .56f, 1.09f, .435f);
        else if (Family==TEXT("gold")) Play("revive", {}, .55f, 1, .395f);
        else if (Family==TEXT("bronze")) Play("vespers", {}, .60f, 1, .425f);
        else if (Family==TEXT("water")) Play("hit_water_heavy", {}, .51f, 1.16f, .50f);
        else Play("mirror_guard", {}, .58f, 1, .39f);
    }

    void CardSound(FName Move)
    {
        if (Packet.Ear.Effects<=0) return;
        if (Move==TEXT("ember_step"))
        {
            Play("step_marble_soft", {}, 1.28f, 1.09f, .011f);
            Play("ember", {}, .79f, 1.34f, .107f);
        }
        else if (Move==TEXT("lit_edge")) Play("staff_wick", {}, 1.f, 1.21f, .047f);
        else if (Move==TEXT("kindling")) Play("ember", {}, 1.2f, .78f, .039f);
        else if (Move==TEXT("gold_answer")) Play("hit_gold_light", {}, .7f, 1.27f, .034f);
        else if (Move==TEXT("last_leaf")) Play("fleck_gold", {}, 1.58f, .82f, .087f);
        else if (Move==TEXT("gilders_hand"))
        {
            Play("fleck_gold", {}, 1.2f, 1.15f, .008f);
            Play("hit_gold_light", {}, .62f, .88f, .165f);
        }
        else if (Move==TEXT("toll")) Play("peal", {}, .60f, 1, .019f);
        else if (Move==TEXT("deep_voice")) Play("great_bell", {}, .43f, .75f, .052f, 1, EAccent::None, .32f);
        else if (Move==TEXT("aftersound"))
        {
            Play("fleck_bronze", {}, 1.12f, .88f, .007f);
            Play("fleck_bronze", {}, .72f, 1.32f, .18f);
        }
        else if (Move==TEXT("hot_wine"))
        {
            Play("flask", {}, 1.13f, 1.36f, .008f, 1, EAccent::None, .32f);
            Play("ember", {}, .92f, 1.084f, .185f);
        }
        else if (Move==TEXT("assay"))
        {
            Play("hit_gold_light", {}, .66f, .89f, .014f);
            Play("fleck_gold", {}, 1.21f, 1.34f, .125f);
        }
        else if (Move==TEXT("passing_bell")) Play("peal", {}, .72f, 1.5f, .142f);
        else if (Move==TEXT("backwash"))
        {
            Play("fleck_water", {}, 1.21f, 1.38f, .015f);
            Play("brine", {}, .55f, .93f, .145f, 1, EAccent::None, .18f);
        }
        else if (Move==TEXT("thin_glass")) Play("fleck_glass", {}, 1.55f, 1.45f, .085f);
        else if (Move==TEXT("carry_standard"))
        {
            Play("cloth", {}, 1.48f, .81f, .02f);
            Play("fleck_gold", {}, 1.46f, 1.19f, .17f);
        }
        else if (Move==TEXT("open_eye"))
        {
            Play("nock", {}, 1.28f, .98f, .007f);
            Play("wire", {}, 1.63f, 1.37f, .114f);
        }
        else if (Move==TEXT("spare_oil")) OilStop({},true,1.1f);
        else if (Move==TEXT("paid_back"))
        {
            Play("oath_brace", {}, .59f, .92f, .01f, 1, EAccent::None, .22f);
            Play("fleck_bronze", {}, 1.09f, 1.36f, .182f);
        }
        else if (Move==TEXT("borrowed_blow"))
        {
            Play("guard", {}, .52f, .84f, .016f);
            Play("fleck_glass", {}, 1.37f, 1.26f, .147f);
        }
        else if (Move==TEXT("call_response"))
        {
            Play("peal", {}, .64f, .75f, .007f, 1, EAccent::None, .155f);
            Play("peal", {}, .52f, 1.125f, .214f, 1, EAccent::None, .18f);
        }
        else if (Move==TEXT("two_tanks")) Valve({},true,.95f);
    }

    void Oath(FName Move)
    {
        const bool Escort=Move==TEXT("honour_guard"), Rush=Move==TEXT("all_at_once");
        Play("oath", {}, Escort || Rush ? .54f : .68f);
        Play("sting_oath", {}, .83f, 1, 0, 1, EAccent::Oath);
        // The elected oath is audible wherever the winner stood. Host
        // approaches in steps, Gift opens outward, Burden locks shut.
        if (Move==FName{} || Packet.Ear.Effects<=0) return;
        struct FTerm
        {
            FName Id;
            const char* Sound;
            float Pitch, Level;
        };
        static const FTerm Host[]={
            {TEXT("full_benches"),"step_marble_boot",1.04f,1.53f},
            {TEXT("two_captains"),"step_marble_giant",.84f,.78f},
            {TEXT("stone_nerves"),"step_marble_bronze",.82f,1.16f},
            {TEXT("quickening"),"step_marble_sandal",1.35f,1.7f},
            {TEXT("twin_hounds"),"step_marble_paw",1.16f,1.63f},
            {TEXT("long_draw"),"draw_creak",.92f,.72f},
            {TEXT("honour_guard"),"step_water_heavy",.92f,1.77f}
        };
        static const FTerm Gift[]={
            {TEXT("oil_on_water"),"oil",1.23f,.87f},
            {TEXT("second_breath"),"revive",.93f,.61f},
            {TEXT("short_wick"),"staff_wick",1.28f,.94f},
            {TEXT("all_at_once"),"armour",1.17f,1.94f}
        };
        static const FTerm Burden[]={
            {TEXT("dry_throat"),"flask",.86f,.92f},
            {TEXT("heavy_hands"),"thump",.72f,.68f},
            {TEXT("lamp_tithe"),"ember",.69f,.93f},
            {TEXT("shallow_cup"),"fleck_water",.87f,1.15f},
            {TEXT("narrow_choice"),"codex_clasp",.91f,.79f}
        };
        for (const FTerm& T : Host)
            if (Move==T.Id)
            {
                Play(T.Sound, {}, T.Level, T.Pitch, Escort ? .184f : .069f, 1, EAccent::None, .2f);
                Play(T.Sound, {}, T.Level*.88f, T.Pitch*.87f, Escort ? .493f : .289f, 1, EAccent::None, .18f);
                if (Escort)
                {
                    Play("step_water_light", {}, 1.61f, 1.14f, .297f);
                    Play("step_water_light", {}, 1.41f, 1.04f, .606f);
                }
                return;
            }
        for (const FTerm& T : Gift)
            if (Move==T.Id)
            {
                Play(T.Sound, {}, T.Level, T.Pitch, .072f, 1, EAccent::None, .28f);
                if (Rush) Play("sweep", {}, .72f, 1.23f, .064f, 1, EAccent::None, .28f);
                Play("fleck_bronze", {}, 1.04f, 1.31f, .19f);
                return;
            }
        for (const FTerm& T : Burden)
            if (Move==T.Id)
            {
                Play(T.Sound, {}, T.Level, T.Pitch, .029f, 1, EAccent::None, .19f);
                Play("charge_full", {}, 1.46f, .79f, .26f);
                return;
            }
    }

void OilStop(FPoint At, bool Full, float Level)
    {
        Play("charge_full", At, 1.42f*Level, Full ? 1.29f : .89f, .014f);
        if (Full) Play("charge_full", At, 1.22f*Level, .96f, .136f);
    }

    void OilGauge(const FVigilBody& B, FPerformer& P, bool Tracking)
    {
        const int Count=B.Combat.OilCharges, Due=B.Combat.OilRecharge;
        if (!B.Boons.Contains(TEXT("spare_oil")))
        {
            P.OilCount=-1;
            return;
        }
        // A refill is a witnessed one-step rise across the previously
        // announced due tick. Joining, being revived, cancelling a cast,
        // a correction or a missing packet must not create a free charge.
        if (Tracking && P.OilCount>=0 && Tick>P.LastOil && Tick-P.LastOil<=12 &&
            P.OilDue>P.LastOil && P.OilDue<=Tick && Count==P.OilCount+1 &&
            ((Count==1 && Due>Tick) || (Count==2 && !Due)))
            OilStop({},Count==2,.9f);
        P.OilCount=Count;
        P.OilDue=Due;
        P.LastOil=Tick;
    }

    void Valve(FPoint At, bool Wet, float Level)
    {
        // The lever reaches its stop before the tank breathes. High and
        // low remain distinct in mono even with both tanks off screen.
        Play("valve", At, 1.38f*Level, Wet ? 1.32f : .78f, .014f, 1.46f);
        if (Wet)
        {
            Play("fleck_water", At, 1.46f*Level, 1.24f, .102f, 1.54f);
            Play("hit_water_light", At, .59f*Level, 1.36f, .195f, 1.36f);
        }
        else Play("ignite", At, .78f*Level, .76f, .101f, 1.48f, EAccent::None, .25f);
    }

    void Spray(const FVigilEvent& E, FPoint At)
    {
        // Use the shot, never the current tank. The third stroke fans out
        // but the steam piston is shared by every jet in that same fan.
        if (At.Spatial) At={E.X,E.Z};
        const float Gain=At.Spatial ? .72f : 1.f;
        const float Pitch=E.Move==TEXT("jet_3") ? .81f : E.Move==TEXT("jet_2") ? 1.27f : 1.06f;
        Play("brine", At, Gain*(.83f+.23f*Unit(E.Power)), Pitch, .012f, 1.46f, EAccent::None, .28f);
        Play("fleck_water", {E.X+E.Dx*1.25f,E.Z+E.Dz*1.25f}, Gain*1.25f,
             Pitch*1.1f, E.Power>.5f ? .047f : .08f, 1.44f, EAccent::None, .19f);
    }

    bool DeckImpact(const FVigilEvent& E, FPoint At)
    {
        // Each confirmed action has its own throttle. A reply can coincide
        // with a resource gain, a shatter or a distant ally's defence.
        static const FName Actions[]={TEXT("hot_wine"),TEXT("assay"),TEXT("passing_bell"),TEXT("backwash"),
            TEXT("open_eye"),TEXT("paid_back"),TEXT("borrowed_blow"),TEXT("call_response"),TEXT("two_tanks")};
        static_assert(std::size(Actions)==FPerformer::NumDeckActions);
        bool Known=false;
        for (int I=0; I<static_cast<int>(std::size(Actions)); ++I)
        {
            if (E.Move!=Actions[I]) continue;
            Known=true;
            int& Next=Person(E.By).LastProc[I];
            if (E.Tick<Next) return true;
            Next=E.Tick+6;
            break;
        }
        if (!Known) return false;
        // The warm return also uses the sting bus. Muted effects must
        // neither spend its variation nor move the next room sound.
        if (Packet.Ear.Effects<=0) return true;
        const bool Local=E.By==LocalId;
        const float Gain=Local ? 1.f : .66f;
        const FPoint Hand=Local ? FPoint{} : At;
        if (E.Move==TEXT("two_tanks")) Valve(Hand,E.On,Gain);
        else if (E.Move==TEXT("hot_wine"))
        {
            Play("ember", At, Gain, 1.084f, .046f, 1.62f);
            Play("ignite", At, Gain*.56f, 1.34f, .141f, 1.54f, EAccent::None, .26f);
        }
        else if (E.Move==TEXT("open_eye"))
        {
            Play("wire", At, Gain*1.63f, 1.37f, .071f, 1.84f);
            Play("fleck_glass", At, Gain*1.12f, 1.15f, .143f, 1.6f, EAccent::None, .12f);
        }
        else if (E.Amount>0)
        {
            if (E.Move==TEXT("assay"))
            {
                Play("hit_gold_light", At, Gain*.65f, .89f, .081f, 1.65f);
                Play("fleck_gold", At, Gain*1.14f, 1.34f, .181f, 1.65f);
            }
            else if (E.Move==TEXT("passing_bell"))
                Play("peal", Hand, Gain*.76f, 1.5f, .194f, 1.67f, EAccent::None, .34f);
            else if (E.Move==TEXT("backwash") && Local)
            {
                Play("fleck_water", {}, 1.29f, 1.38f, .062f);
                Play("brine", {}, .53f, .93f, .19f, 1, EAccent::None, .143f);
            }
            else if (E.Move==TEXT("paid_back"))
            {
                Play("fleck_bronze", Hand, Gain*1.18f, 1.36f, .072f, 1.42f);
                Play("revive", Hand, Gain*.57f, 1.125f, .154f, 1.4f, EAccent::None, .46f);
            }
            else if (E.Move==TEXT("borrowed_blow"))
            {
                Play("guard", At, Gain*.52f, .84f, .068f, 1.58f, EAccent::None, .1f);
                Play("fleck_glass", At, Gain*1.58f, 1.26f, .177f, 1.58f);
            }
            else if (E.Move==TEXT("call_response"))
            {
                // One phrase at the ringer even for several allies.
                Play("peal", At, Gain*.61f, .75f, .104f, 1.88f, EAccent::None, .211f);
                Play("peal", At, Gain*.58f, 1.125f, .332f, 1.88f, EAccent::None, .28f);
            }
        }
        return true;
    }
