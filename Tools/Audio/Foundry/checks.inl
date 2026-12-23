// Assertions for the same native director, queue, mixer and score that ship.
void TestPracticePost()
{
    Require(!Hero(BodyOf("practice_post")) && !Boss(BodyOf("practice_post")) &&
            !Identity(BodyOf("practice_post")).Dry, "post misclassified as living");
    struct FContact { FName Kit, Move, Weight, Element; const char* Sound; };
    constexpr FContact Hits[]={
        {"martim","thrust_1","light","","hit_wood_light"},
        {"varangian","axe_heavy","heavy","","hit_wood_heavy"},
        {"toxotes","shot_3","heavy","","hit_wood_arrow"},
        {"toxotes","loose","heavy","glass","hit_wood_arrow"},
        {"toxotes","rain","light","glass","hit_wood_arrow"},
        {"kandelaptes","ember_1","light","fire","hit_wood_fire"},
        {"spatharios","sabre_1","light","","hit_wood_light"},
        {"melodos","peal","heavy","bronze","hit_wood_glint"},
        {"martim","harvest","heavy","light","hit_wood_glint"},
        {"alchemist","brine","light","water","hit_wood_brine"},
        {"alchemist","jet_3","light","fire","hit_wood_fire"}
    };
    for (const FContact& H : Hits)
    {
        FScene S;
        S.F.Music=S.F.Ambience=0;
        S.F.Practice="practice_post";
        S.F.Bodies[0].Kind=H.Kit;
        S.Add(S.F.Practice,1,-2).Action="idle";
        S.Emit("spawn",2); S.Advance();
        Require(S.M->Live==0 && S.M->Ear.Boss==EBoss::None,"post emitted an arrival");
        S.Hit(H.Move,"wood",H.Weight,1,2,false,false,H.Element);
        if (H.Move=="shot_3") S.Hit(H.Move,"wood","heavy");
        const int64_t Start=S.M->Clock;
        S.Advance();
        const FVoice* V=Playing(*S.M,H.Sound);
        Require(V && V->Start==Start+Frames(.003f) && V->TargetR>V->TargetL &&
                !Playing(*S.M,"hit_flesh_light") && !Playing(*S.M,"hit_flesh_heavy") &&
                !Playing(*S.M,"breath_hurt"),"wrong post articulation, position or timing");
        if (H.Move=="shot_3")
        {
            int Shafts=0;
            for (int J=0; J<S.M->Live; ++J) Shafts+=S.M->Playing[J].Cue.Key==V->Cue.Key;
            Require(Shafts==1 && Playing(*S.M,"fleck_wood"),"paired shot doubled the cedar body");
        }
    }
    FScene Jet;
    Jet.F.Bodies[0].Kind="alchemist"; Jet.Add("practice_post",0,-1.7f);
    int Hot=0;
    for (int T=0; T<144; ++T)
    {
        if (T%12==0) Jet.Hit("wildfire","wood","light",1,2,false,false,"fire");
        Jet.Advance();
        Hot+=Jet.M->LastStart[Jet.M->Bank.Find("hit_wood_fire")]==T*Quantum+Frames(.012f);
    }
    Require(Hot==4,"continuous fire repeated a full impact on each pulse");
    std::cout << "Post: seven kits, " << std::size(Hits)
              << " contacts, single shaft body and " << Hot << " scorches in 12 pulses passed\n";
}

void TestFoundryCalls()
{
    FScene S;
    FoundryStart(S);
    S.F.Bodies[1].X=-2;
    auto& M=*S.M;
    int Requests=0;
    FoundryTell(S,"foundry_toll");
    S.Director.Update(M.Bank,S.F,1.f/60,true,M.Queue);
    M.Queue.Drain([&](const FPacket& P)
    {
        for (int I=0; I<P.Count; ++I)
            Requests+=P.Requests[I].Key==M.Bank.Find("warn_foundry_toll");
        M.Accept(P);
    });
    Require(Requests==1 && Playing(M,"warn_foundry_toll") && !Playing(M,"danger") &&
            M.Ear.Boss==EBoss::Bellfounder,"three lanes did not produce one guardable warning");
    S.F.Events.clear(); S.F.Warnings.clear();
    for (int T=0; T<=183; ++T)
    {
        if (T==90) S.Swing("foundry_toll","light",2);
        if (T==102) FoundryTell(S,"foundry_echo");
        if (T==183) S.Swing("foundry_echo","heavy",2);
        S.Advance();
        if (T==102)
        {
            const auto* Rim=Playing(M,"warn_foundry_rim");
            Require(Rim && Rim->Cue.Accent==EAccent::Rim && Rim->TargetL>Rim->TargetR &&
                    Rim->Start==102*Quantum && Rim->Wet<.02f,"lost open-rim warning");
        }
        if (T<183) Require(!Playing(M,"foundry_echo"),"scheduled an echo before its swing");
    }
    const auto* A=Playing(M,"foundry_toll");
    const auto* B=Playing(M,"foundry_echo");
    Require(A && B && A->Start==90*Quantum && B->Start-A->Start==74400 &&
            !Playing(M,"whoosh_heavy"),"incorrect pulse separation or extra swing");
    for (int I=0; I<32; ++I) S.Advance();
    S.F.Bodies[1].X=0;
    FoundryTell(S,"foundry_sweep"); S.Advance();
    const auto* Sweep=Playing(M,"warn_foundry_sweep");
    Require(Sweep && Sweep->Cue.At.X<-1 && Sweep->TargetL>Sweep->TargetR && !Playing(M,"danger"),
            "mallet warning is centred or unguardable");
    for (int I=0; I<59; ++I) S.Advance();
    S.Swing("foundry_sweep","light",2); S.Hit("foundry_sweep","bronze","perfect",2,1); S.Advance();
    Require(Playing(M,"foundry_sweep") && Playing(M,"perfect_guard") &&
            Playing(M,"foundry_sweep")->Cue.At.X<-1,"sweep lost its side or parry");
    for (int I=0; I<40; ++I) S.Advance();
    for (int I=0; I<MaxRequests; ++I) S.Emit("dodge",1);
    S.Hit("foundry_sweep","bronze","perfect",2,1);
    FoundryTell(S,"foundry_crush");
    const auto Start=M.Clock;
    S.Advance();
    Require(Playing(M,"perfect_guard") && Playing(M,"warn_foundry_crush") && Playing(M,"danger") &&
            Playing(M,"danger")->Start==Start+Frames(.008f) && M.WarningDuck.Target<.65f &&
            M.HitDuck.Target<.45f,"full packet lost the parry, crush or red code");
    FScene Missing;
    Missing.F.Bellfounder=true; Missing.F.Watch=3; Missing.Advance();
    Require(Missing.M->Ear.Boss==EBoss::None,"campaign flag started the solo before the boss");
    Missing.F.Boss=true; Missing.Advance();
    Require(Missing.M->Ear.Boss==EBoss::Bellfounder,"boss intro fell back to the Warden");
    std::cout << "Foundry: one call for three lanes, 9600 frames to open, 74400 between tolls,"
                 " one-sided sweep, full packet red crush and perfect guard passed\n";
}

void TestFoundryCut()
{
    FScene S;
    FoundryStart(S);
    auto& M=*S.M;
    S.Swing("foundry_toll","light",2);
    for (int I=0; I<12; ++I) S.Advance();
    FoundryTell(S,"foundry_echo");
    for (int I=0; I<31; ++I) S.Advance();
    Require(Playing(M,"foundry_toll") && Playing(M,"warn_foundry_rim"),"no casting to damp");
    FoundryCut(S);
    S.Hit("thrust_1","bronze");
    S.Advance();
    Require(!Playing(M,"foundry_toll") && !Playing(M,"warn_foundry_rim") &&
            Playing(M,"foundry_choke") && Playing(M,"contact_light") && Playing(M,"hit_bronze_light"),
            "choke erased the weapon, or failed to stop its own casting in 14 ms");
    double During=0, After=0;
    for (int I=0; I<119; ++I)
    {
        S.Advance();
        Require(!Playing(M,"foundry_echo"),"interrupted reply arrived later");
        if (I>=13 && I<23) During+=M.MusicDuck.Value;
        if (I>=105 && I<115) After+=M.MusicDuck.Value;
    }
    Require(During<.53 && After>9.96,"earned rest too faint or did not release");

    // No stale rim if the opening and a quick interrupt arrive in one frame.
    FScene Joined;
    FoundryStart(Joined); FoundryTell(Joined,"foundry_echo"); FoundryCut(Joined); Joined.Advance();
    Require(!Playing(*Joined.M,"warn_foundry_rim") && Playing(*Joined.M,"foundry_choke"),
            "batched open and choke left a false warning");

    // Losing a transient on a full device queue must not leave bronze ringing.
    FScene Busy;
    FoundryStart(Busy); Busy.Swing("foundry_toll","light",2); Busy.Advance();
    FPacket Full;
    Full.Ear=Busy.M->Ear;
    for (unsigned I=0; I<FQueue::Count; ++I) Require(Busy.M->Queue.Push(Full),"queue setup");
    FoundryCut(Busy); Busy.Advance();
    Require(Playing(*Busy.M,"foundry_toll"),"queue test failed to drop the first packet");
    Busy.Advance();
    Require(!Playing(*Busy.M,"foundry_toll") && Busy.M->MusicDuck.Target<.06f,
            "full device queue swallowed the stop");
    FScene Fell;
    FoundryStart(Fell); FoundryTell(Fell,"foundry_echo"); Fell.Advance();
    Fell.Emit("death",2,2).Material="bronze"; Fell.F.Bodies[1].Hp=0; Fell.Advance();
    Require(!Playing(*Fell.M,"warn_foundry_rim") && !Playing(*Fell.M,"foundry_choke") &&
            Playing(*Fell.M,"death_bronze") && Fell.M->MusicDuck.Target==1.f,
            "ordinary death reset the victory cadence or granted a false interrupt");
    std::cout << "Choke: " << 20*std::log10(During/After)
              << " dB score rest, weapon intact, no ghost echo, batching and stalled queue passed\n";
}

void TestFoundryMute()
{
    FScene Muted, Reference;
    for (FScene* Scene : {&Muted,&Reference})
    {
        FoundryStart(*Scene);
        Scene->F.Effects=0;
    }
    for (int T=0; T<168; ++T)
    {
        if (T==0) FoundryTell(Muted,"foundry_toll");
        if (T==90) Muted.Swing("foundry_toll","light",2);
        if (T==102) FoundryTell(Muted,"foundry_echo");
        if (T==133) FoundryCut(Muted);
        Muted.Advance(); Reference.Advance();
        Require(std::equal(Muted.Stereo,Muted.Stereo+2*Quantum,Reference.Stereo),
                "muted Foundry events moved an audible fader");
    }
    const FBank& Bank=Muted.M->Bank;
    const auto* Stem=Bank.First("answer_bellfounder");
    Require(Stem && Stem->Row.Length==49*Rate && Stem->Row.SampleRate==Rate &&
            Stem->Row.Channels==2 && Stem->Row.Bus==EBus::Score,"Foundry stem format or period");
    FScore Steady, Late;
    Require(Steady.Prepare(Bank) && Late.Prepare(Bank),"Foundry score setup");
    FListener A=Reference.M->Ear, B=A;
    B.Boss=EBoss::Warden;
    double Difference=0;
    // Switch a running score and extinguish lamps. The response must rejoin
    // both the lead and returning singers on the same sample through the wrap.
    for (int T=0; T<50*Rate; ++T)
    {
        if (T==2*Rate) B.Boss=EBoss::Bellfounder;
        if (T==5*Rate) B.Lamps=0;
        if (T==7*Rate) B.Lamps=A.Lamps;
        float L=0,R=0,X=0,Y=0,AL=0,AR=0,BL=0,BR=0;
        Steady.Sample(A,L,R,AL,AR); Late.Sample(B,X,Y,BL,BR);
        if (T<2*Rate) Difference+=Square(L-X)+Square(R-Y);
        if ((T>=3*Rate && T<5*Rate) || T>=8*Rate)
            Require(L==X && R==Y && AL==BL && AR==BR,"late response or singer drifted");
    }
    Require(Difference>1,"Warden and Bellfounder responses sound identical");
    std::cout << "Effects mute sample-exact; late boss entry and choir rejoined on phase through 49 s seam\n";
}

void VerifyFoundry()
{
    TestPracticePost(); TestFoundryCalls(); TestFoundryCut(); TestFoundryMute();
}
