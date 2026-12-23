// Standalone checks use the real director, request packet, allocator and mix.
namespace Arsenal
{
FPacket Inspect(FScene& S,bool Reset=false)
{
    FPacket Result;
    int Received=0;
    S.Director.Update(S.M->Bank,S.F,1.f/60,Reset,S.M->Queue);
    S.M->Queue.Drain([&](const FPacket& Data) { Result=Data; ++Received; });
    Require(Received==1,"missing Deck packet");
    S.F.Events.clear(); S.F.Warnings.clear();
    return Result;
}

int Count(const FScene& S,const FPacket& Packet,const char* Name)
{
    const int Key=S.M->Bank.Find(Name);
    Require(Key>=0,"missing Deck take");
    int Found=0;
    for (int I=0; I<Packet.Count; ++I) Found+=Packet.Requests[I].Key==Key;
    return Found;
}

void Catalogue()
{
    FScene S;
    auto& F=S.F;
    F.Phase="boon"; F.Online=true;
    auto& A=F.Bodies[0];
    S.Add("martim",3,-5);
    const auto& Cards=VigilDeck::Cards;
    static_assert(std::size(Cards)==27);
    for (const auto& C : Cards)
    {
        A.Boons={C.Id};
        S.Emit("boon",1).Move=C.Id;
        auto Data=Inspect(S,true);
        Require(Count(S,Data,"boon")==1 && Count(S,Data,"sting_boon")==1 && Data.Count>=3,
                "card lacks a gesture");
        for (int I=0; I<Data.Count; ++I) Require(Data.Requests[I].Delay<.39f,"single card answered");
        S.Emit("boon",1).Move=C.Id;
        Require(!Inspect(S).Count,"double selection on repeated packet");
        S.Emit("boon",2).Move=C.Id;
        Require(!Inspect(S,true).Count,"remote card played in local menu");
    }
    int All=0, Complete=0;
    for (int I=0; I<27; ++I) for (int J=I+1; J<27; ++J) for (int K=J+1; K<27; ++K)
    {
        const auto& C=Cards[K];
        const bool Third=Cards[I].Group==C.Group && Cards[J].Group==C.Group;
        const FName Names[]={Cards[I].Id,Cards[J].Id,C.Id};
        const char* Name=C.Group=="flame" ? "ignite" : C.Group=="gold" ? "revive" :
                         C.Group=="bronze" ? "vespers" : C.Group=="water" ? "hit_water_heavy" : "mirror_guard";
        for (int Order=0; Order<(Third ? 6 : 1); ++Order)
        {
            const int Last=Order%3;
            A.Boons={Names[(Last+(Order<3 ? 1 : 2))%3],Names[(Last+(Order<3 ? 2 : 1))%3],Names[Last]};
            S.Emit("boon",1).Move=Names[Last];
            const auto Data=Inspect(S,true);
            Require(Count(S,Data,Name)==(Third ? 1 : 0),"false or missing material resolution");
            if (Third)
            {
                ++F.Tick;
                S.Emit("boon",1).Move=Names[Last];
                Require(!Count(S,Inspect(S),Name),"third sounded twice");
            }
        }
        ++All;
        Complete+=Third;
    }
    Require(All==2925 && Complete==70,"unexpected material combinations");
    for (const auto& C : Cards)
    {
        A.Boons={C.Id,C.Id,"unlisted"};
        S.Emit("boon",1).Move=C.Id;
        auto Data=Inspect(S,true);
        for (int I=0; I<Data.Count; ++I) Require(Data.Requests[I].Delay<.39f,"duplicates made a trio");
        for (const auto& B : Cards) if (B.Group==C.Group && B.Id!=C.Id) A.Boons.push_back(B.Id);
        S.Emit("boon",1).Move=C.Id;
        Data=Inspect(S,true);
        for (int I=0; I<Data.Count; ++I) Require(Data.Requests[I].Delay<.39f,"late card repeated chord");
    }
    constexpr FName Terms[]={"full_benches","two_captains","oil_on_water","second_breath","dry_throat",
        "heavy_hands","short_wick","lamp_tithe","stone_nerves","quickening","twin_hounds","long_draw",
        "shallow_cup","all_at_once","honour_guard","narrow_choice"};
    F.Phase="choice";
    for (const FName Term : Terms)
    {
        S.Emit("oath",2).Move=Term;
        S.Emit("oath",2).Move=Term;
        const auto Data=Inspect(S,true);
        Require(Count(S,Data,"oath")==1 && Count(S,Data,"sting_oath")==1 && Data.Count>=4,
                "one elected oath must serve the whole party");
    }
    std::cout<<"Deck: 27 local/remote cards, 2925 triples, all 70 chords in all six orders, "
             <<"duplicates, fourth cards and 16 shared votes passed\n";
}

void Signals()
{
    FScene S;
    auto& F=S.F;
    F.Online=true;
    auto& A=F.Bodies[0];
    S.Add("bronze_sentinel",1,-2);
    S.Add("alchemist",-3,1);
    struct FCase { FName Name,Family; const char* Sound; int Copies; bool Resource; };
    constexpr FCase Cases[]={
        {"hot_wine","fire","ignite",1,false},{"assay","light","hit_gold_light",1,true},
        {"passing_bell","bronze","peal",1,true},{"backwash","water","brine",1,true},
        {"open_eye","glass","wire",1,false},{"paid_back","bronze","revive",1,true},
        {"borrowed_blow","glass","fleck_glass",1,true},{"call_response","bronze","peal",2,true},
        {"two_tanks","water","valve",1,false}
    };
    for (const auto& C : Cases)
    {
        F.Tick+=12;
        const int Target=C.Name=="borrowed_blow" || C.Name=="assay" || C.Name=="open_eye" ? 2 : 0;
        Trigger(S,C.Name,C.Family,8,Target); Trigger(S,C.Name,C.Family,8,Target);
        const auto Data=Inspect(S);
        Require(Count(S,Data,C.Sound)==C.Copies,"action missed or repeated for the same owner");
        F.Tick+=10;
        if (C.Resource)
        {
            Trigger(S,C.Name,C.Family,0,Target);
            Require(!Inspect(S).Count,"unearned resource cue");
        }
    }
    F.Tick+=13;
    Trigger(S,"backwash","water",1,0,3);
    Require(!Inspect(S).Count,"ally heard a private cooldown");
    Trigger(S,"two_tanks","water",0,0,3);
    auto Data=Inspect(S);
    Require(Data.Count && Data.Requests[0].At.Spatial && Data.Requests[0].At.X==-3,"lost ally valve position");
    F.Tick+=30;
    S.Hit("thrust_1","bronze"); F.Events.back().On=true;
    Require(!Count(S,Inspect(S),"fleck_glass"),"Thin Glass false without damage");
    ++F.Tick;
    S.Hit("thrust_1","bronze"); F.Events.back().Damage=7;
    Require(!Count(S,Inspect(S),"fleck_glass"),"Thin Glass false without flag");
    ++F.Tick;
    for (int I=0; I<4; ++I)
    {
        S.Hit("thrust_1","bronze");
        F.Events.back().On=true; F.Events.back().Damage=7;
    }
    Require(Count(S,Inspect(S),"fleck_glass")==1,"Thin Glass should answer a fan once");
    A.Boons={"carry_standard"};
    Standard(S,5);
    Require(!Count(S,Inspect(S,true),"cloth"),"anchored standard carried");
    F.Fields.clear(); Standard(S);
    Require(Count(S,Inspect(S,true),"cloth")==1,"moving standard had no banner");
    F.Fields[0].X=3; F.Tick+=2;
    Require(!Count(S,Inspect(S),"cloth"),"motion replayed standard");
    F.Tick+=30;
    Require(!Count(S,Inspect(S,true),"cloth"),"late join replayed standard");
    std::cout<<"Deck: nine impact actions, real gains, spatial owners, Thin Glass and banner edges passed\n";
}

void Oil()
{
    FScene S;
    auto& F=S.F;
    auto& A=F.Bodies[0];
    A.Kind="kandelaptes"; A.Boons={"spare_oil"}; F.Online=true;
    auto Charges=[&](int Tick,int Actual,int Due,bool New,int Clicks)
    {
        F.Tick=Tick; A.Combat.OilCharges=Actual; A.Combat.OilRecharge=Due;
        Require(Count(S,Inspect(S,New),"charge_full")==Clicks,"late, missing or false oil refill");
    };
    Charges(96,0,100,true,0); Charges(99,0,100,false,0);
    Charges(102,1,460,false,1); Charges(102,1,460,false,0);
    Charges(458,1,460,false,0); Charges(461,2,0,false,2);
    Charges(466,1,826,false,0); Charges(470,2,0,false,0); // cancellation
    Charges(477,0,480,true,0); Charges(482,1,840,true,0);
    Charges(825,1,840,false,0); Charges(844,2,0,false,0); // missing updates
    Charges(850,0,851,false,0); Charges(853,2,0,false,0); // jump of two
    Charges(862,1,863,false,0); A.Hp=0; Charges(863,2,0,false,0);
    A.Hp=100; Charges(864,2,0,false,0);
    std::cout<<"Oil: 20 Hz crossings, single and double stops, cancel, rejoin, skip and revival passed\n";
}

void Tanks()
{
    FScene S;
    auto& F=S.F;
    F.Online=true; F.Tick=50;
    auto& A=F.Bodies[0];
    A.Kind="alchemist"; A.Boons={"two_tanks"}; A.Combat.bBrine=true;
    S.Add("bronze_sentinel",0,-2);
    Require(Inspect(S,true).Count==0,"join sounded tank state");
    Switch(S,true);
    const auto Wet=Inspect(S);
    Require(Count(S,Wet,"valve")==1 && Count(S,Wet,"fleck_water")==1 &&
            !Count(S,Wet,"ignite"),"brine switch");
    F.Tick+=24;
    Jet(S,"jet_3",true,1,5);
    const auto SprayPacket=Inspect(S);
    Require(Count(S,SprayPacket,"valve")==1 && Count(S,SprayPacket,"brine")==1 &&
            Count(S,SprayPacket,"fleck_water")==1 && !Count(S,SprayPacket,"siphon"),"fan sounded per projectile");
    F.Tick+=14;
    Switch(S,false);
    const auto Fire=Inspect(S);
    Require(Count(S,Fire,"valve")==1 && Count(S,Fire,"ignite")==1 &&
            !Count(S,Fire,"fleck_water"),"fire switch");
    const int Key=S.M->Bank.Find("valve");
    auto Pitch=[&](const FPacket& Packet){
        for (int I=0; I<Packet.Count; ++I) if (Packet.Requests[I].Key==Key) return Packet.Requests[I].Pitch;
        return 0.f;
    };
    Require(Pitch(Wet)>1.5f*Pitch(Fire),"near-identical tank stops");
    F.Tick+=6;
    for (int I=0; I<5; ++I) Land(S,"jet_3",true,2,1);
    const auto Landing=Inspect(S);
    Require(Count(S,Landing,"hit_water_light")==1 && !Count(S,Landing,"ember"),
            "oil switch changed an airborne brine fan");
    F.Tick+=15;
    Jet(S,"jet_2",false);
    Require(Count(S,Inspect(S),"siphon")==1,"fire lost its siphon");
    F.Tick+=14;
    Switch(S,true); Land(S,"jet_2",false,2);
    Require(Count(S,Inspect(S),"ember")==1,"brine switch extinguished an airborne fire shot");
    F.Tick+=21;
    S.Swing("brine");
    Require(Count(S,Inspect(S),"brine")==1,"fixed brine skill changed with tank");
    F.Tick+=25;
    for (int I=0; I<120; ++I) Trigger(S,"assay","light",5,2,10+I);
    S.Hit("heavy","bronze","perfect",2,1);
    S.Tell(2,"heavy",true);
    S.Advance();
    Require(Playing(*S.M,"perfect_guard") && Playing(*S.M,"danger"),"Deck pressure stole parry or red tell");
    std::cout<<"Tanks: join, wet/dry stops, fan, airborne switches, fixed skill and full packet parry passed\n";
}

void Silence()
{
    FScene A,B;
    for (FScene* S : {&A,&B})
    {
        S->F.Effects=0; S->F.Online=true; S->F.Bodies[0].Kind="alchemist";
        S->F.Bodies[0].Boons={"two_tanks"};
    }
    for (int T=0; T<339; ++T)
    {
        if (T==25) Switch(A,true);
        if (T==55) Jet(A,"jet_3",true,1,3);
        if (T==74) Land(A,"jet_3",true,2);
        if (T==104) Trigger(A,"call_response","bronze",8);
        if (T==138) Trigger(A,"paid_back","bronze",12);
        if (T==175) Trigger(A,"passing_bell","bronze",9);
        if (T==202) Switch(A,false);
        if (T==314) A.F.Effects=B.F.Effects=1;
        A.Advance(); B.Advance();
        if (std::memcmp(A.Stereo,B.Stereo,sizeof(A.Stereo)))
            throw std::runtime_error("muted action shifted music or room at tick "+std::to_string(T));
    }
    std::cout<<"Deck: 339 ticks of silent actions and unmute matched the reference mix\n";
}
}

void VerifyDeck()
{
    Arsenal::Catalogue();
    Arsenal::Signals();
    Arsenal::Oil();
    Arsenal::Tanks();
    Arsenal::Silence();
}
