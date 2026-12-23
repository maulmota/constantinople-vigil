// Offline Water and Glass fixtures. Every launch, warning, contact and
// reward uses the public event fields, including the authority's positions.
constexpr FName Choices[]={"undertow","river_step","cool_blood","cut_glass","starfall","clear_pane"};

void Wet(FScene& S, FName Move, int By, float X, float Z, int Target=0, float Amount=0)
{
    auto& E=S.Emit("impact",By,Target);
    E.Move=Move; E.Element=E.Material="water"; E.X=X; E.Z=Z; E.Amount=Amount;
    E.Radius=Move=="water_echo" || Move=="undertow_echo" ? 2.2f : .51f;
}

void WetTell(FScene& S, int By, float X, float Z)
{
    S.Tell(By,"undertow_echo");
    auto& W=S.F.Warnings.back(); auto& E=S.F.Events.back();
    E.Id=W.Id+=4;
    E.Kind=W.Shape="ring";
    E.X=W.X=X; E.Z=W.Z=Z; E.Radius=W.Radius=2.2f;
    W.Lands=S.F.Tick+60;
}

void Shards(FScene& S, FName Move, int By, int Target, float X, float Z, float Direction=1)
{
    const int Count=Move=="clear_pane" ? 3 : 2;
    for (int I=0; I<Count; ++I)
    {
        auto& E=S.Emit("loose",By,Target);
        E.Kind="glass_shard"; E.Move=Move; E.Element="glass";
        E.X=X; E.Z=Z;
        E.Yaw=Direction*TwoPi*.25f+(I-(Count-1)*.5f)*(Target ? 14.f : 5.f)*TwoPi/360.f;
        E.Dx=std::sin(E.Yaw); E.Dz=std::cos(E.Yaw);
    }
}

int CopiesOf(const FMixer& M, const char* Name)
{
    const int Key=M.Bank.Find(Name);
    Require(Key>=0,"missing voice");
    int Count=0;
    for (int I=0; I<M.Live; ++I) Count+=M.Playing[I].Cue.Key==Key;
    return Count;
}

void TestChoices()
{
    constexpr const char* Colour[]={"brine","scuff_water","charge_full","wire","fleck_glass","hit_glass_light"};
    for (int I=0; I<6; ++I)
    {
        for (int Full=0; Full<=1; ++Full)
        {
            FScene S;
            auto& P=S.F.Bodies[0];
            const int Group=I<3 ? 0 : 3;
            if (Full) for (int J=Group; J<Group+3; ++J) if (J!=I) P.Boons.push_back(Choices[J]);
            P.Boons.push_back(Choices[I]);
            S.F.Phase="boon"; S.Emit("boon",1).Move=Choices[I]; S.Advance();
            const auto* Sting=Playing(*S.M,"sting_boon");
            const auto* Reply=Playing(*S.M,I<3 ? "hit_water_heavy" : "mirror_guard");
            Require(Playing(*S.M,"boon") && Sting && Sting->Cue.Accent==EAccent::Boon &&
                    Playing(*S.M,Colour[I]) && bool(Reply)==bool(Full),"lost choice, sting or trio");
            if (Reply) Require(Reply->Start==Frames(I<3 ? .5f : .39f),"wrong trio timing");
        }
    }
    FScene S;
    S.F.Online=true; S.Add("martim",-2,-1).Boons={"undertow","river_step","cool_blood"};
    S.Emit("boon",2).Move="undertow";
    Wet(S,"cool_blood",2,-2,-1,2,8); Wet(S,"cool_blood",1,0,0,1,0); S.Advance();
    Require(!Playing(*S.M,"boon") && !Playing(*S.M,"brine") && !Playing(*S.M,"charge_full"),
            "foreign choice or zero stamina sounded");
    int Credits=0;
    for (int I=1; I<=241; ++I)
    {
        Wet(S,"cool_blood",1,0,0,1,I==1 ? 2.f : 8.f);
        const auto Clock=S.M->Clock;
        S.Advance();
        if (S.M->LastStart[S.M->Bank.Find("charge_full")]==Clock+Frames(.142f))
        {
            const auto* V=Playing(*S.M,"charge_full");
            Require(V && !V->Cue.At.Spatial && (I==1 ? V->Cue.Gain<.65f : V->Cue.Gain>.85f),
                    "stamina amount lost");
            ++Credits;
        }
    }
    Require(Credits==3,"stamina cooldown");
    std::cout << "Choices: all six first/last, private reward, partial grant and 120-tick cooldown passed\n";
}

void TestWet()
{
    FScene S;
    S.Add("gilt_hound",3,-2); S.Add("echo",-6,-2).EchoOf="toxotes";
    S.F.Fields.push_back({93,"water_echo",3,-2,0,30});
    Wet(S,"undertow",1,3,-2,2); S.Hit("sweep_3","gold");
    S.Advance();
    const auto* Splash=Playing(*S.M,"brine"); const auto* Pull=Playing(*S.M,"fleck_water");
    Require(Splash && Pull && Splash->Cue.At.X==3 && Pull->Cue.At.X<3 && Pull->Cue.At.X>1.79f &&
            Pull->Start>Splash->Start && Playing(*S.M,"contact_light"),"wrong pull or contact");
    while (S.F.Tick<30) S.Advance();
    Require(!Playing(*S.M,"hit_water_heavy"),"premature ring");
    S.F.Fields.clear();
    Wet(S,"water_echo",1,3,-2);
    for (int I=0; I<4; ++I) S.Hit("water_echo","gold");
    S.Advance();
    const auto* Impact=Playing(*S.M,"hit_water_heavy");
    Require(Impact && Impact->Start==Rate/2 && Impact->TargetR>Impact->TargetL &&
            CopiesOf(*S.M,"hit_water_heavy")==1 && !Playing(*S.M,"contact_light") &&
            !Playing(*S.M,"spear_edge") && !Playing(*S.M,"thump"),"wrong friendly ring");
    S.Emit("dodge",1); S.Advance();
    Require(Playing(*S.M,"dodge") && !Playing(*S.M,"scuff_water"),"ordinary dodge sounded wet");
    while (S.F.Tick<70) S.Advance();
    auto& Dodge=S.Emit("dodge",1); Dodge.Move="river_step"; Dodge.Dx=-1;
    S.Advance();
    const auto* End=Playing(*S.M,"fleck_water");
    Require(End && End->TargetL>End->TargetR && Playing(*S.M,"scuff_water") &&
            Playing(*S.M,"dodge"),"lost moving dodge");
    const auto Start=S.M->Clock;
    WetTell(S,3,2,-1); WetTell(S,3,2,-1); S.Advance();
    const auto* Rise=Playing(*S.M,"rise_water");
    Require(Rise && Rise->Start==Start && Rise->Cue.Accent==EAccent::Tell && Rise->TargetR>Rise->TargetL &&
            CopiesOf(*S.M,"rise_water")==1 && !Playing(*S.M,"danger") && !Playing(*S.M,"warn_echo"),
            "hostile ring placed at attacker, red or doubled");
    S.Tell(3,"loose",true); S.Advance();
    Require(Playing(*S.M,"danger") && Playing(*S.M,"warn_echo"),"ring consumed a separate red tell");
    while (S.M->Clock<Start+Rate) S.Advance();
    Require(!Playing(*S.M,"eruption"),"premature hostile ring");
    Wet(S,"undertow_echo",3,2,-1); S.Hit("undertow_echo","bronze","perfect",3,1);
    S.Advance();
    Impact=Playing(*S.M,"eruption");
    const auto* Guard=Playing(*S.M,"perfect_guard");
    Require(Impact && Impact->Start==Start+Rate && Impact->TargetR>Impact->TargetL &&
            CopiesOf(*S.M,"eruption")==1 && Guard && Guard->Cue.Accent==EAccent::Perfect &&
            !Playing(*S.M,"hit_water_heavy"),"lost hostile impact or parry");
    FScene Cancel;
    Cancel.Add("echo",4,-1).EchoOf="martim"; WetTell(Cancel,2,0,0); Cancel.Advance();
    Cancel.F.Bodies[1].Hp=0;
    for (int I=0; I<72; ++I) Cancel.Advance();
    Require(Cancel.M->LastStart[Cancel.M->Bank.Find("eruption")]<0,"cancelled ring landed");
    std::cout << "Water: pull, directional dodge, rings at 24000/48000 frames, cancellation and red overlap passed\n";
}

void TestGlass()
{
    for (bool Pane : {false,true}) for (bool Guided : {false,true})
    {
        FScene S;
        auto& P=S.F.Bodies[0]; P.Kind="toxotes";
        S.Add("gilt_hound",-3,-2); S.Add("bronze_sentinel",3,-2);
        P.Boons={"cut_glass","starfall","clear_pane"};
        const auto Name=Pane ? "clear_pane" : "starfall";
        Shards(S,Name,1,Guided ? 3 : 0,-3,-2);
        if (Pane) S.Hit("overhead","bronze","perfect",3,1);
        else
        {
            S.Hit("shot_3","gold","light",1,2,true);
            S.Loose("arrow",0); S.F.Events.back().Move="shot_1";
        }
        S.Advance();
        const auto* Main=Playing(*S.M,Pane ? "perfect_guard" : "critical");
        const auto* First=Playing(*S.M,"hit_glass_light");
        const auto* Wire=Playing(*S.M,"wire");
        Require(Main && First && (Pane ? Main->Cue.Accent==EAccent::Perfect :
                Main->Cue.Pitch>1.1f && Playing(*S.M,"bow_release")) &&
                First->Start==Frames(Pane ? .091f : .041f) && First->TargetL>First->TargetR &&
                CopiesOf(*S.M,"hit_glass_light")==1+int(Pane) && CopiesOf(*S.M,"fleck_glass")==1,
                "volley replaced a bow/guard or repeated a gesture");
        Require(bool(Wire)==Guided && (!Wire || Wire->Cue.At.X>First->Cue.At.X),"false or missing guidance");
        while (S.F.Tick<22) S.Advance();
        for (int I=0; I<(Pane ? 3 : 2); ++I)
        {
            S.Hit(Name,"bronze","light",1,3);
            auto& E=S.Emit("land",1); E.Kind="glass_shard"; E.Move=Name; E.Material="bronze";
        }
        S.Advance();
        Require(CopiesOf(*S.M,"fleck_bronze")==1 && !Playing(*S.M,"contact_light") &&
                !Playing(*S.M,"arrow_wood"),"shards repeated a body or weapon");
        for (int I=0; I<3; ++I)
        {
            auto& E=S.Emit("land",1); E.Kind="glass_shard"; E.Move=Name; E.Material="marble";
        }
        S.Advance();
        Require(CopiesOf(*S.M,"fleck_marble")==1 && !Playing(*S.M,"hit_marble_light"),
                "paving skitter repeated");
    }
    FScene Old;
    Old.Loose("glass_shard",0); Old.F.Events.back().Move="glass_shard"; Old.Advance();
    const auto* V=Playing(*Old.M,"hit_glass_light");
    Require(V && V->Start==0 && V->Cue.Pitch==1.16f && !Playing(*Old.M,"fleck_glass"),
            "original glassfall changed");
    FScene Miss;
    Miss.Add("drowned_oarsman",3,-2);
    Miss.Move(1,"thrust_1",0,4,24); Miss.Swing("thrust_1"); Miss.Advance();
    Miss.Hit("water_echo","water"); Miss.Hit("starfall","water");
    for (int I=0; I<6; ++I) Miss.Advance();
    Require(Playing(*Miss.M,"miss"),"a delayed hit consumed a whiff");
    std::cout << "Glass: single falling pair, rising triple, launch origin, guided flight, guard, bow and misses passed\n";
}

void TestChordMix()
{
    FScene Muted, Reference;
    for (auto* S : {&Muted,&Reference})
    {
        S->F.Effects=0;
        S->Add("echo",2,-2).EchoOf="martim";
        S->F.Bodies[0].Boons={"cut_glass","starfall","clear_pane"};
    }
    for (int T=0; T<146; ++T)
    {
        if (T==1)
        {
            Wet(Muted,"undertow",1,2,-2,2);
            Wet(Muted,"cool_blood",1,0,0,1,8);
            WetTell(Muted,2,0,0);
        }
        if (T==20) Shards(Muted,"starfall",1,2,0,0);
        if (T==31) Wet(Muted,"water_echo",1,2,-2);
        if (T==61)
        {
            Wet(Muted,"undertow_echo",2,0,0);
            Muted.Hit("undertow_echo","flesh","light",2,1);
        }
        if (T==75) Shards(Muted,"clear_pane",1,2,0,0);
        if (T==83)
        {
            Muted.Emit("dodge",1).Move="river_step";
            Reference.Emit("dodge",1);
        }
        if (T==98)
        {
            Muted.Emit("boon",1).Move="clear_pane";
            Reference.Emit("boon",1).Move="kindling";
        }
        Muted.Advance(); Reference.Advance();
        Require(std::equal(Muted.Stereo,Muted.Stereo+2*Quantum,Reference.Stereo),
                "muted boon changed the underlying mix");
    }
    FScene Crowd;
    Crowd.Add("echo",2,-2).EchoOf="martim";
    for (int I=0; I<48; ++I)
    {
        Shards(Crowd,"clear_pane",1,2,0,0);
        Crowd.Hit("clear_pane","glass");
        Wet(Crowd,"water_echo",1,2,-2); Crowd.Hit("water_echo","glass");
    }
    WetTell(Crowd,2,0,0); Crowd.Tell(2,"heavy",true);
    Crowd.Hit("heavy","bronze","perfect",2,1); Crowd.Advance();
    Require(Playing(*Crowd.M,"danger") && Playing(*Crowd.M,"perfect_guard") &&
            Playing(*Crowd.M,"rise_water") && CopiesOf(*Crowd.M,"hit_water_heavy")==1 &&
            CopiesOf(*Crowd.M,"wire")==1 && Crowd.MaxLive<=16,"chord crowd masked a tell or parry");
    std::cout << "Muted effects matched the reference, repeated volleys and pulses left "
              << Crowd.MaxLive << " voices including parry and both warnings\n";
}

void VerifyChords()
{
    TestChoices();
    TestWet();
    TestGlass();
    TestChordMix();
}

void WaterScene(FScene& S, int T)
{
    auto& F=S.F;
    auto& P=F.Bodies[0];
    if (!T)
    {
        F.Volume=.85f;
        P.Boons={"undertow","river_step","cool_blood"};
        S.Add("gilt_hound",1.62f,-1.73f);
        S.Add("bronze_sentinel",2.05f,-2.67f);
    }
    if (T==19) S.Move(1,"thrust_1",11);
    if (T==65) S.Move(1,"thrust_2",10);
    if (T==104) S.Move(1,"sweep_3",16);
    if (T==30 || T==75 || T==120)
    {
        S.Swing(P.Action);
        if (T==120) Wet(S,"undertow",1,1.62f,-1.73f,2);
        S.Hit(P.Action,"gold");
    }
    if (T==150)
    {
        S.Move(1,"locomotion");
        Wet(S,"water_echo",1,1.62f,-1.73f);
        S.Hit("water_echo","gold"); S.Hit("water_echo","bronze","light",1,3);
    }
    if (T==204 || T==273)
    {
        S.Move(1,"dodge",0,17,13);
        auto& E=S.Emit("dodge",1); E.Dx=T==204 ? 1.f : -1.f;
        if (T==273) { E.Move="river_step"; E.Element="water"; }
    }
    if (T==221 || T==290) S.Move(1,"locomotion");
    if (T==319) S.Move(1,"thrust_1",11);
    if (T==330)
    {
        S.Swing("thrust_1"); Wet(S,"cool_blood",1,0,0,1,8); S.Hit("thrust_1","gold");
    }
    if (T==374)
    {
        S.Move(1,"locomotion"); F.Boss=true;
        auto& Copy=S.Add("echo",-1.9f,-1.46f);
        Copy.EchoOf="martim"; Copy.Boons=P.Boons;
    }
    if (T==404) S.Move(4,"sweep_3",16);
    if (T==420)
    {
        S.Swing("sweep_3","light",4); WetTell(S,4,0,0);
        S.Hit("sweep_3","flesh","light",4,1);
    }
    if (T==480)
    {
        Wet(S,"undertow_echo",4,0,0); S.Hit("undertow_echo","bronze","perfect",4,1);
    }
    if (T==575) WetTell(S,4,-2.8f,-1);
    if (T==635) Wet(S,"undertow_echo",4,-2.8f,-1);
}

void GlassScene(FScene& S, int T)
{
    auto& F=S.F;
    auto& P=F.Bodies[0];
    if (!T)
    {
        F.Volume=.85f;
        P.Kind="spatharios"; P.Boons={"cut_glass"};
        S.Add("gilt_hound",-1.4f,-1.35f);
        S.Add("bronze_sentinel",3.65f,-1.35f);
    }
    if (T==22 || T==112 || T==382) S.Move(1,"sabre_1",8);
    if (T==30 || T==120 || T==390)
    {
        S.Swing("sabre_1");
        if (T==120) P.Boons.push_back("starfall");
        if (T==390) P.Boons.push_back("clear_pane");
        if (T!=30) Shards(S,"starfall",1,T==390 ? 3 : 0,-1.4f,-1.35f);
        S.Hit("sabre_1","gold","light",1,2,true);
    }
    if (T==137 || T==407)
        for (int I=0; I<2; ++I) S.Hit("starfall","bronze","light",1,3);
    if (T==189 || T==489) S.Tell(3,"overhead");
    if (T==234 || T==534)
    {
        const bool Seek=T==534;
        if (!Seek) P.Boons={"cut_glass","clear_pane"};
        Shards(S,"clear_pane",1,Seek ? 2 : 0,0,0,Seek ? -1.f : 1.f);
        S.Hit("overhead","bronze","perfect",3,1);
    }
    if (T==247 || T==540)
        for (int I=0; I<3; ++I) S.Hit("clear_pane",T==247 ? "bronze" : "gold","light",1,T==247 ? 3 : 2);
    if (T==348) P.Boons={"cut_glass","starfall"};
}

void ChoiceScene(FScene& S, int T)
{
    auto& F=S.F;
    F.Volume=.85f; F.Phase="boon";
    if (T>=18 && (T-18)%168==0 && T<18+6*168)
    {
        const auto Name=Choices[(T-18)/168];
        F.Bodies[0].Boons.push_back(Name);
        S.Emit("boon",1).Move=Name;
    }
}

void ChordAuditions()
{
    Take("Water",738,WaterScene);
    Take("Glass",648,GlassScene);
    Take("SixChoices",1074,ChoiceScene);
}
