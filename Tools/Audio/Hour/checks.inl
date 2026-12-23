// The numerical tests use the same queue, bank and 48 kHz mix as the game.
namespace Observatory
{
void TestWatches()
{
    FScene S;
    auto& F=S.F;
    int Cases=0;
    for (int W=1; W<=12; ++W) for (int Choice=0; Choice<8; ++Choice)
    {
        F.Watch=W; F.Bellfounder=(Choice&1)!=0; F.Sounding=(Choice&2)!=0; F.Hour=(Choice&4)!=0;
        EBoss Want=W<6 ? EBoss::Warden : W<9 ? EBoss::Empress : W<12 ? EBoss::Quadriga : EBoss::Echo;
        if (W==3 && F.Bellfounder) Want=EBoss::Bellfounder;
        if (W==6 && F.Sounding) Want=EBoss::Sounder;
        if (W==9 && F.Hour) Want=EBoss::Horologist;
        for (auto Part : {"breath","wave","boon"}) for (bool Boss : {false,true})
        {
            F.Phase=Part; F.Boss=Boss; S.Advance();
            Require(S.M->Ear.Boss==(F.Fighting() && Boss ? Want : EBoss::None),"Hour leaked into another Watch");
            ++Cases;
        }
    }
    F.Phase="wave"; F.Watch=9; F.Hour=false;
    S.Add("horologist",0,-3); S.Advance();
    Require(S.M->Ear.Boss==EBoss::Horologist,"visible keeper lost to schedule");
    F.Bodies[1].Hp=0; S.Advance();
    Require(S.M->Ear.Boss==EBoss::Horologist,"cadence ended on death");
    F.Bodies.pop_back(); S.Advance();
    Require(S.M->Ear.Boss==EBoss::Quadriga,"keeper retained the chariot's part");
    F.Hour=true; S.Add("quadriga",0,-4); S.Advance();
    Require(S.M->Ear.Boss==EBoss::Quadriga,"schedule displaced visible chariot");
    std::cout<<"Hour: "<<Cases<<" Watch and flag cases, visible override and coda passed\n";
}


void TestDials()
{
    double Worst=100;
    for (bool Turned : {false,true}) for (bool Jam : {false,true})
    {
        FScene S;
        Start(S,true);
        auto& F=S.F;
        auto& M=*S.M;
        F.Ambience=F.Music=0; F.Flood=0;
        if (Turned) { F.View.Yaw=0; F.Camera.X=-960; }
        double L=0,R=0;
        for (int T=0; T<190; ++T)
        {
            Turn(S,T,Jam,true);
            // The simulation can deliver repeated invitations in the same
            // packet, or an entire copy at the following presentation frame.
            if (T==1)
            {
                auto& E=S.Emit("telegraph",2);
                E.Tick=0; E.Move="hour_noon";
            }
            S.Advance();
            if (T==0)
            {
                const auto* Call=Playing(M,"warn_hour_noon");
                Require(Call && Call->Start==0 && CopiesOf(M,"warn_hour_noon")==1 &&
                        CopiesOf(M,"danger")==1 && std::abs(Call->Cue.At.X-(Jam ? 1.70f : -1.70f))<.001f,
                        "wrong dial, duplicate signal or missing red pair");
            }
            if (T>=11 && T<39)
                for (int I=0; I<Quantum; ++I) { L+=Square(S.Stereo[2*I]); R+=Square(S.Stereo[2*I+1]); }
            const auto* Name=T==48 ? "hour_notch" : T==88 ? "hour_first" : T==128 ? "hour_second" :
                             T==168 ? (Jam ? "hour_broken" : "hour_flash") : nullptr;
            if (Name)
            {
                const auto* V=Playing(M,Name);
                Require(V && V->Start==T*Quantum && CopiesOf(M,Name)==1,"notch missed its tick");
                Require(std::abs(V->Cue.At.Z-(T==168 && !Jam ? -3.35f : -2.37f))<.001f,
                        "tooth or axis misplaced");
                if (T==168) Require(!Playing(M,"thump"),"arrest doubled the stagger");
            }
            Require(!!Playing(M,"hour_hold")==bool(Jam && T>=115 && T<168),"false or late sustained latch");
            Require(!Playing(M,Jam ? "hour_flash" : "hour_broken"),"false noon result");
        }
        Worst=std::min(Worst,10*std::log10(Jam!=Turned ? R/L : L/R));
    }
    Require(Worst>6,"weak directional invitation");
    FScene Interrupted;
    Start(Interrupted,true);
    for (int T=0; T<198; ++T)
    {
        if (T<103) Turn(Interrupted,T,true,true);
        if (T==103)
        {
            Interrupted.Move(2,"staggered",120,0,0);
            Interrupted.Emit("stagger",0,2);
        }
        Interrupted.Advance();
    }
    auto& M=*Interrupted.M;
    Require(M.LastStart[M.Bank.Find("hour_first")]==88*Quantum,"lost first tooth before interruption");
    for (const char* Name : {"hour_second","hour_broken","hour_flash","hour_hold"})
        Require(M.LastTake[M.Bank.Find(Name)]<0,"cancelled noon played a later cue");
    std::cout<<"Noon: four invitations, one warning, "<<Worst<<" dB worst side advantage, "
             <<"ticks 48/88/128/168, one arrest, flash and interruption passed\n";
}

void TestOverlap()
{
    FScene S;
    Start(S,true);
    S.Move(2,"hour_noon",168,1,81);
    auto& F=S.F;
    F.Tick=87;
    auto& B=F.Bodies[1];
    for (int I=0; I<8; ++I)
    {
        Dial(S,42,-1.73f,0,Right,false);
        Dial(S,41,1.30f,0,-Right,false);
        Dial(S,19,4.21f,0,-Right,false);
        Dial(S,92,-1.f,0,-Right,false);
        // First and last dials are remote or face away. The two middle
        // dials overlap at the listener, but just one close latch is heard.
        B.Variant=I==0 ? 15 : I==1 ? 15<<12 : I==2 ? 14<<8 :
                  I==3 ? 15<<8 : I==4 ? 15<<4 : I==5 ? 0xff0 : I==6 ? 0 : 15<<8;
        if (I==7) F.Bodies[0].X=2.75f;
        S.Advance();
        Require(CopiesOf(*S.M,"hour_hold")==int(I>=3 && I<=5),"wrong shadow or progress nibble");
    }
    // Real packet pressure. A remote flood of incidental hits must leave a
    // place for the red pair, a local parry and the correct call.
    FScene Full;
    Start(Full,true);
    for (int I=0; I<MaxRequests+5; ++I) Full.Emit("dodge",3);
    Turn(Full,0,true,true);
    Full.Hit("hour_sweep","bronze","perfect",2,1);
    auto& Mix=*Full.M;
    Full.Director.Update(Mix.Bank,Full.F,1.f/60,true,Mix.Queue);
    int Heard=0;
    Mix.Queue.Drain([&](const FPacket& Packet)
    {
        Require(Packet.Count==MaxRequests,"packet test did not fill");
        for (int I=0; I<Packet.Count; ++I) Heard+=Packet.Requests[I].Key==Mix.Bank.Find("warn_hour_noon");
        Mix.Accept(Packet);
    });
    Require(Heard==1 && Playing(Mix,"danger") && Playing(Mix,"perfect_guard"),"full packet lost warning or parry");
    std::cout<<"Recess: unsorted overlaps, full latch, moving off, full packet and parry passed\n";
}

void TestHands()
{
    int Samples=0;
    float Worst=1;
    for (bool Back : {false,true}) for (bool Flip : {false,true})
    {
        FScene S;
        Start(S);
        auto& F=S.F;
        auto& M=*S.M;
        auto& B=F.Bodies[1];
        if (Flip) { F.View.Yaw=0; F.Camera.X=-430; }
        const int W=Back ? 60 : 72;
        for (int T=0; T<=W+29; ++T)
        {
            Sweep(S,T,Back);
            S.Advance();
            const auto* Edge=Playing(M,"hour_needle");
            if (!T) Require(Playing(M,Back ? "warn_hour_return" : "warn_hour_sweep"),"no wind key");
            const int Age=T-W;
            if (Age<0 || Age>=28) { Require(!Edge,"metal outside active interval"); continue; }
            const float Yaw=(Back ? -1.f : 1.f)*(-78.f+156.f*Age/27.f)*TwoPi/360.f;
            const float X=B.X+3.5f*std::sin(Yaw), Z=B.Z+3.5f*std::cos(Yaw);
            Require(Edge && CopiesOf(M,"hour_needle")==1 && Edge->Start==W*Quantum && Edge->Cue.Loop==2 &&
                    std::abs(Edge->Cue.At.X-X)<.0001f && std::abs(Edge->Cue.At.Z-Z)<.0001f,
                    "needle drift, doubling or restart");
            if (Age==0 || Age==27)
            {
                const bool OnRight=(X>0)!=Flip;
                const float Ratio=(Edge->CurrentR-Edge->CurrentL)/(Edge->CurrentL+Edge->CurrentR);
                Worst=std::min(Worst,OnRight ? Ratio : -Ratio);
            }
            if (!Age) Require(Playing(M,"hour_throw") && !Playing(M,"hour_stop"),"wrong axle release");
            if (Age==27)
            {
                const auto* Stop=Playing(M,"hour_stop");
                Require(Stop && Stop->Start==T*Quantum && std::abs(Stop->Cue.At.X-X)<.0001f &&
                        std::abs(Stop->Cue.At.Z-Z)<.0001f,"detached stop");
            }
            ++Samples;
        }
    }
    Require(Worst>.22f,"moving metal collapsed toward centre");
    FScene Parry;
    Start(Parry);
    for (int T=0; T<=208; ++T)
    {
        if (T<81) Sweep(Parry,T);
        if (T==81)
        {
            Parry.Hit("hour_sweep","bronze","perfect",2,1);
            Parry.Move(2,"staggered",180,0,0);
            Parry.Emit("stagger",0,2);
        }
        Parry.Advance();
        if (T==81) Require(Playing(*Parry.M,"perfect_guard") && !Playing(*Parry.M,"hour_needle"),
                           "interrupted sweep kept moving");
    }
    for (const auto* Name : {"hour_stop","warn_hour_return"})
        Require(Parry.M->LastTake[Parry.M->Bank.Find(Name)]<0,"parried pair invented a stop or return");
    FScene Beam;
    Start(Beam);
    for (int T=0; T<=85; ++T)
    {
        Sight(Beam,T); Beam.Advance();
        if (!T) Require(Playing(*Beam.M,"warn_hour_sight"),"silent slit");
        if (T==78)
        {
            const auto* Lens=Playing(*Beam.M,"hour_thrust");
            Require(Lens && Lens->Start==T*Quantum && std::abs(Lens->Cue.At.Z-.15f)<.0001f &&
                    CopiesOf(*Beam.M,"hour_thrust")==1 && !Playing(*Beam.M,"hour_throw"),"wrong sight release");
        }
    }
    std::cout<<"Gnomon: "<<Samples<<" poses, worst endpoint difference/sum "<<Worst
             <<", simultaneous sight cues, parry and cancelled return passed\n";
}

void TestPallets()
{
    for (bool Reverse : {false,true})
    {
        FScene S;
        Start(S);
        auto& B=S.F.Bodies[1];
        B.Phase=Reverse ? 2 : 1;
        for (int T=0; T<=159; ++T)
        {
            B.Vz=T<91 ? 2.35f : 0;
            B.Z+=B.Vz/60;
            S.Advance();
        }
        auto& M=*S.M;
        const auto Last=[&](const char* Key){return M.LastStart[M.Bank.Find(Key)];};
        Require(Last(Reverse ? "hour_toe" : "hour_heel")==86*Quantum &&
                Last(Reverse ? "hour_heel" : "hour_toe")==58*Quantum,"foot step interval or idle tick");
        for (int Age=0; Age<=135; ++Age)
        {
            Turn(S,Age,false); S.Advance();
        }
        Require(Last(Reverse ? "hour_second" : "hour_first")==248*Quantum &&
                Last(Reverse ? "hour_first" : "hour_second")==288*Quantum,
                "reversed pawl order or timing");
    }
    for (int Case=0; Case<4; ++Case)
    {
        FScene S;
        Start(S); S.Advance();
        auto& M=*S.M;
        FPacket Spare;
        Spare.Ear=M.Ear;
        for (unsigned I=0; I<FQueue::Count; ++I) Require(M.Queue.Push(Spare),"short device queue");
        Arrest(S);
        if (Case==2) S.F.Effects=0;
        S.Director.Update(M.Bank,S.F,1.f/60,false,M.Queue);
        S.F.Events.clear();
        M.Queue.Drain([](const FPacket&){});
        S.F.Tick+=Case==1 ? 13 : 2;
        S.F.Effects=1;
        if (Case==3) S.F.Phase="breath";
        S.Advance(); S.Advance();
        Require(CopiesOf(M,"hour_broken")==int(Case==0) && !Playing(M,"hour_flash"),
                "lost jam after short stall or replayed a stale arrest");
    }
    std::cout<<"Pallets: 1.12 m footfalls, idle silence, reverse order and bounded queue retry passed\n";
}

void TestPhase()
{
    FScene Muted, Reference;
    Start(Muted); Start(Reference);
    for (auto* S : {&Muted,&Reference})
    {
        S->F.Music=.65f; S->F.Ambience=.70f; S->F.Effects=0;
    }
    for (int T=0; T<399; ++T)
    {
        for (auto* S : {&Muted,&Reference})
        {
            Turn(*S,T,true); Eclipse(*S,T-182); Sweep(*S,T-310);
            if (S==&Reference) S->F.Events.clear();
            S->Advance();
        }
        Require(std::memcmp(Muted.Stereo,Reference.Stereo,sizeof(Muted.Stereo))==0,"effects mute disturbed score");
        if (T>=182) Require(Muted.M->Ear.Phase==(T<242 ? 1 : 2),"reversal entered before occultation");
    }
    auto& M=*Muted.M;
    for (auto* Name : {"warn_hour_noon","hour_hold","hour_broken","hour_reverse","hour_needle"})
        Require(M.LastTake[M.Bank.Find(Name)]<0,"muted cue consumed a take");
    Muted.F.Effects=1; Muted.Advance();
    Require(Playing(M,"hour_needle") && !Playing(M,"hour_throw") && !Playing(M,"warn_hour_sweep"),
            "unmute replayed attack instead of joining the moving point");
    const auto* Main=M.Bank.First("answer_horologist");
    const auto* Answer=M.Bank.First("hour_after");
    Require(Main && Answer && Main->Row.Length==49*16000 && Main->Row.SampleRate==16000 &&
            Answer->Row.Length==49*16000 && Answer->Row.SampleRate==16000 &&
            Main->Row.Channels==2 && Answer->Row.Channels==1,"wrong phase stem or period");
    FScore A,B;
    Require(A.Prepare(M.Bank) && B.Prepare(M.Bank),"could not start keeper scores");
    FListener Left=M.Ear, RightEar=M.Ear;
    Left.Phase=1; RightEar.Phase=2;
    double Energy=0;
    for (int T=0; T<50*Rate; ++T)
    {
        if (T==6*Rate) Left.Phase=2;
        if (T==14*Rate) Left.Lamps=31;
        if (T==16*Rate) Left.Lamps=4095;
        if (T==38*Rate) Left.Boss=EBoss::Quadriga;
        if (T==39*Rate) Left.Boss=EBoss::Horologist;
        float L=0,R=0,X=0,Y=0,AL=0,AR=0,BL=0,BR=0;
        A.Sample(Left,L,R,AL,AR); B.Sample(RightEar,X,Y,BL,BR);
        if (T<6*Rate) Energy+=Square(L-X)+Square(R-Y);
        if ((T>=8*Rate && T<14*Rate) || (T>=17*Rate && T<38*Rate) || T>=41*Rate)
            Require(L==X && R==Y,"reverse, choir or coda lost the 49 second pulse");
    }
    Require(Energy>1,"missing return desk");
    std::cout<<"Eclipse: silent effects exact, live unmute, counterline at 60, late entry and 49 s wrap passed\n";
}
}

void VerifyHour()
{
    Observatory::TestWatches();
    Observatory::TestDials();
    Observatory::TestOverlap();
    Observatory::TestHands();
    Observatory::TestPallets();
    Observatory::TestPhase();
}
