// Private members of FDirector. Only the authority can move, take, return
// or lose a name. Local reminders follow committed fields, never a timer
// anticipating a pickup, release or hit.
    struct FKeeper
    {
        int Id=-1, Locked=0, Tell=-1, Phase=-1, Sweep=-1, Tamp=-1, Burst=-1;
        int Pour=-1, Oil=-1, Pours=0, Drops=0;
        int Names[7]{};
        int Field=-1, Start=-1, Hand=-1, Reminded=-1, Step=-1;
    } Keeper;
    int QuietLamps=0;

    void FindName(const FVigilFrame& F,const FVigilBody& B)
    {
        if (Keeper.Id!=B.Id) { Keeper=FKeeper{}; Keeper.Id=B.Id; }
        if (!F.Fighting()) return;
        for (int I=0; I<2; ++I)
        {
            const int Lamp=((B.Variant>>(4*I))&15)-1;
            if ((B.Variant&(1<<(8+I))) && Lamp>=0 && Lamp<12) Keeper.Locked|=1<<Lamp;
        }
        // On both reservation and restoration, keep the ordinary lamp
        // sound off those two sites only. An unrelated lamp may still light.
        QuietLamps|=Keeper.Locked;
        if (B.Action==TEXT("keeper_sweep"))
        {
            const int Age=Tick-B.ActionTick-72;
            if (Age>=0 && Age<22)
            {
                const float Yaw=B.Yaw+(-72.f+144.f*Age/21.f)*(TwoPi/360.f);
                Packet.Ear.Hood=FromHull(B,Yaw,-.25f,3.491281f);
            }
        }
        for (const FVigilField& Zone : F.Fields)
        {
            if (Tick<Zone.Warn || Tick>=Zone.Until) continue;
            if (Zone.Kind==TEXT("lost_name") && Zone.By==B.Id) Packet.Ear.LooseName=true;
            if (Zone.Kind==TEXT("carried_name") && Zone.By==FocusId && Keeper.Locked)
                Packet.Ear.Guiding=true;
        }
    }

    void KeeperTell(const FVigilFrame& F,const FVigilBody& B,const FVigilEvent& E)
    {
        if (Keeper.Tell>=E.Tick) return;
        const bool Sweep=E.Move==TEXT("keeper_sweep");
        const bool Tamp=E.Move==TEXT("keeper_tamp");
        const bool Oil=E.Move==TEXT("keeper_oil");
        if (!Sweep && !Tamp && !Oil && E.Move!=TEXT("keeper_loss")) return;
        Keeper.Tell=E.Tick;
        FPoint At=Point(B);
        if (Tamp)
        {
            At=FromHull(B,E.Yaw,-.25f,3.003769f);
            for (const auto& W : F.Warnings)
                if (W.Id==E.Id && W.By==B.Id) { At={W.X,W.Z}; break; }
        }
        if (Oil) Keeper.Pours=Keeper.Drops=0;
        const char* Cue=Sweep ? "warn_keeper_sweep" : Tamp ? "warn_keeper_tamp" :
                        Oil ? "warn_keeper_oil" : "warn_keeper_loss";
        Play(Cue,At,Tamp ? .95f : 1.13f,1,0,2.38f,EAccent::Tell);
        if (Tamp) Play("danger",At,1.31f,1,.008f,2.9f,EAccent::Danger);
    }

    bool KeeperEvent(const FVigilEvent& E,FPoint At)
    {
        if (E.Type==TEXT("bossPhase"))
        {
            if (E.Tick>Keeper.Phase) Play("keeper_open",At,1.01f,1,0,2.36f);
            Keeper.Phase=std::max(Keeper.Phase,E.Tick);
            return true;
        }
        const bool Swinging=E.Type==TEXT("swing");
        if (!Swinging && E.Type!=TEXT("impact")) return false;
        if (E.Move==TEXT("keeper_snuff") || E.Move==TEXT("keeper_open") || E.Move==TEXT("keeper_draw")) return true;
        // The host sends the translated tip. The swing follows its arc.
        // Tamp and loss send two events, only impact makes their contact.
        if (E.Move==TEXT("keeper_sweep"))
        {
            if (Swinging && E.Tick>Keeper.Sweep)
            {
                Keeper.Sweep=E.Tick;
                Play("keeper_sweep",At,1.08f,1,0,2.04f,EAccent::Cowl);
            }
        }
        else if (E.Move==TEXT("keeper_tamp"))
        {
            if (!Swinging && E.Tick>Keeper.Tamp)
            {
                Keeper.Tamp=E.Tick;
                Play("keeper_tamp",At,1.03f,1,0,2.21f);
            }
        }
        else if (E.Move==TEXT("keeper_loss"))
        {
            if (!Swinging && E.Tick>Keeper.Burst)
            {
                Keeper.Burst=E.Tick;
                Play("keeper_loss",At,1.05f,1,0,2.32f);
            }
        }
        else if (E.Move==TEXT("keeper_oil"))
        {
            int& Last=Swinging ? Keeper.Pour : Keeper.Oil;
            if (E.Tick<=Last) return true;
            Last=E.Tick;
            int& Number=Swinging ? Keeper.Pours : Keeper.Drops;
            const float Pitch=Number==0 ? 1.13f : Number==1 ? 1.f : .88f;
            ++Number;
            Play(Swinging ? "keeper_pour" : "keeper_oil",At,Swinging ? 1.02f : .93f,Pitch,0,2.08f);
        }
        else if (!Swinging)
        {
            int I=0;
            if (E.Move==TEXT("name_snuff")) I=E.On ? 1 : 0;
            else if (E.Move==TEXT("name_fall")) I=2;
            else if (E.Move==TEXT("name_catch")) I=3;
            else if (E.Move==TEXT("name_drop")) I=4;
            else if (E.Move==TEXT("name_home")) I=5;
            else if (E.Move==TEXT("name_lost")) I=6;
            else return false;
            if (Keeper.Names[I]>E.Tick || Packet.Ear.Dawn) return true;
            Keeper.Names[I]=E.Tick+1;
            static constexpr const char* Cues[]={"name_snuff","name_snuff","name_fall","name_catch",
                                                 "name_drop","name_home","name_lost"};
            static constexpr float Level[]={1.16f,1.02f,1.12f,1.07f,1.04f,1.12f,.85f};
            if (E.Id>=1 && E.Id<=12) QuietLamps|=1<<(E.Id-1);
            // Already dark gives just a soft touch. The inverted hood
            // closes a minor third lower, on the other physical lamp.
            const float Strength=I<2 && E.Amount<=0 ? .54f : 1.f;
            Play(Cues[I],At,Level[I]*Strength,I==1 ? .8408964f : 1.f,0,2.65f,EAccent::Name);
        }
        else return false;
        return true;
    }

    void Wick(const FVigilField& Zone)
    {
        const bool Held=Zone.Kind==TEXT("carried_name");
        if (Tick<Zone.Warn || Tick>=Zone.Until || !Keeper.Locked) return;
        if (Held ? (!Packet.Ear.Guiding || Zone.By!=FocusId) :
                   (!Packet.Ear.LooseName || Zone.By!=Keeper.Id)) return;
        const bool Fresh=Keeper.Field!=Zone.Id || Keeper.Start!=Zone.Start || Keeper.Hand!=Zone.By;
        Keeper.Field=Zone.Id; Keeper.Start=Zone.Start; Keeper.Hand=Zone.By;
        const int Age=Tick-Zone.Start, Previous=LastTick-Zone.Start;
        // Follow observed crossings. A late join never replays the fall,
        // missed steps, a catch, or a previous carrier's reminder.
        if (Fresh || LastTick<0 || Tick<=LastTick || Tick-LastTick>12 || Keeper.Reminded==Tick) return;
        auto Crossed=[Age,Previous](int First,int Period)
        {
            return Age>=First && (Previous<First || (Age-First)/Period>(Previous-First)/Period);
        };
        if (Held)
        {
            if (!Crossed(37,59)) return;
            Play("name_lamp",{Zone.Tx,Zone.Tz},1.13f,1,0,2.41f,EAccent::Guide);
        }
        else
        {
            const bool Down=Zone.Warn==Zone.Start && Zone.Start==Zone.End;
            if (Down ? !Crossed(37,54) : !(Previous<0 && Age>=0) && !Crossed(Zone.End-Zone.Start,25)) return;
            const int Step=Down ? 0 : std::max(0,Tick-Zone.End)/25;
            Play("name_step",{Zone.X,Zone.Z},Down ? .97f : 1.1f,Step&1 ? 1.125f : 1,0,2.18f,EAccent::Wick);
        }
        Keeper.Reminded=Tick;
    }

    void Retreat(const FVigilBody& B,FPerformer& P,bool Tracking)
    {
        if (B.Action!=TEXT("keeper_snuff") || !Tracking || Tick<=LastTick || Tick<=B.FrozenUntil) return;
        const int Age=Tick-B.ActionTick;
        if (Age<144 || Age>=228 || Tick-LastTick>12) return;
        const int N=(Age-144)/24;
        const int Contact=B.ActionTick+144+24*N;
        if (LastTick>=Contact || Keeper.Step>=Contact) return;
        Keeper.Step=P.Step=Contact; P.Distance=0;
        const FPoint Foot=FromHull(B,B.Yaw,N&1 ? -.31f : .31f,0);
        Play("keeper_sole",Foot,.96f,N&1 ? .93f : 1.03f,0,1.72f);
        if (WasFlooded) Play("step_water_light",Foot,.59f,.87f,.012f,1.58f,EAccent::None,.138f);
    }
