// Numerical checks for the pilot. Geometry, timing, level, pitch and stereo
// tests exercise the production queue and voices used by the auditions.
void TestPilotWatches()
{
    FScene S;
    auto& F=S.F;
    int Cases=0;
    for (int Watch=1; Watch<=12; ++Watch) for (int Mask=0; Mask<4; ++Mask)
    {
        F.Watch=Watch; F.Bellfounder=(Mask&1)!=0; F.Sounding=(Mask&2)!=0;
        EBoss Expected=Watch<6 ? EBoss::Warden : Watch<9 ? EBoss::Empress :
                      Watch<12 ? EBoss::Quadriga : EBoss::Echo;
        if (Watch==3 && F.Bellfounder) Expected=EBoss::Bellfounder;
        if (Watch==6 && F.Sounding) Expected=EBoss::Sounder;
        for (auto Phase : {"breath","wave","boon"}) for (bool BossWave : {false,true})
        {
            F.Phase=Phase; F.Boss=BossWave;
            S.Advance();
            Require(S.M->Ear.Boss==(BossWave && F.Fighting() ? Expected : EBoss::None),
                    "optional score escaped its own boss wave");
            ++Cases;
        }
    }
    F.Phase="wave"; F.Watch=9; S.Add("bellfounder",0,-4);
    S.Advance();
    Require(S.M->Ear.Boss==EBoss::Bellfounder,"actual Bellfounder lost to scheduled boss");
    F.Bodies[1].Hp=0; S.Advance();
    Require(S.M->Ear.Boss==EBoss::Bellfounder,"cadence changed before the body left");
    F.Bodies.pop_back(); S.Advance();
    Require(S.M->Ear.Boss==EBoss::Quadriga,"departed body retained the solo");
    F.Watch=6; S.Add("porphyry_empress",0,-4); S.Advance();
    Require(S.M->Ear.Boss==EBoss::Empress,"actual Empress lost to Sounding flag");
    F.Bodies[1].Hp=0; F.Phase="breath"; S.Advance();
    Require(S.M->Ear.Boss==EBoss::Sounder,"old coda leaked into the next count-in");
    std::cout << "Boss selection: " << Cases << " Watch, flag, phase and wave cases, live precedence and coda passed\n";
}

void TestPilotBearing()
{
    double WorstStereo=100, WorstPitch=100;
    for (bool Port : {false,true}) for (bool Flip : {false,true})
    {
        FScene S;
        PilotStart(S);
        auto& F=S.F;
        F.Music=F.Ambience=0;
        if (Flip) { F.View.Yaw=0; F.Camera.X=-430; }
        const auto Move=Port ? "sounder_port" : "sounder_starboard";
        const auto Call=Port ? "warn_sounder_port" : "warn_sounder_starboard";
        PilotTell(S,Move,false,Flip);
        double L=0,R=0;
        double X[2]{},Y[2]{};
        for (int T=0; T<26; ++T)
        {
            S.Advance();
            if (!T)
            {
                const auto* V=Playing(*S.M,Call);
                Require(V && V->Start==0 && V->Cue.Accent==EAccent::Bearing &&
                        std::abs(V->Cue.At.X-(Port ? 1.4f : -1.4f))<.001f &&
                        CopiesOf(*S.M,Call)==1 && !Playing(*S.M,"danger"),"lost or double gap cue");
            }
            for (int I=0; I<Quantum; ++I)
            {
                const float A=S.Stereo[I*2], B=S.Stereo[I*2+1];
                L+=A*A; R+=B*B;
                const int K=T*Quantum+I-FMaster::Delay;
                if (K<Frames(.236f) || K>=Frames(.351f)) continue;
                // In mono the last finger settles on D5 for port, F#4 for
                // starboard. Measure the two fundamental frequencies directly.
                for (int J=0; J<2; ++J)
                {
                    const double Phase=TwoPi*(J ? 587.33 : 367.08125)*K/Rate;
                    X[J]+=(A+B)*std::cos(Phase); Y[J]+=(A+B)*std::sin(Phase);
                }
            }
        }
        const double Low=X[0]*X[0]+Y[0]*Y[0], High=X[1]*X[1]+Y[1]*Y[1];
        WorstStereo=std::min(WorstStereo,10*std::log10(Port!=Flip ? R/L : L/R));
        WorstPitch=std::min(WorstPitch,10*std::log10(Port ? High/Low : Low/High));
        S.Move(2,"locomotion");
        for (int T=26; T<168; ++T) S.Advance();
        for (auto* Name : {"sounder_bite","sounder_wake","sounder_drive","sounder_plant"})
            Require(S.M->LastStart[S.M->Bank.Find(Name)]<0,"a cancelled tell released a wave");
    }
    Require(WorstStereo>7 && WorstPitch>12,"weak stereo bearing or ambiguous mono contour");
    FScene Turn;
    PilotStart(Turn);
    auto& F=Turn.F;
    F.Bodies[1].X=-6.85f; F.Bodies[1].Z=0; F.Bodies[1].Yaw=TwoPi*.25f;
    F.View.Yaw=90;
    PilotTell(Turn,"sounder_port"); Turn.Advance();
    const auto* V=Playing(*Turn.M,"warn_sounder_port");
    Require(V && V->TargetR>2*V->TargetL,"rotated axis lost port");
    F.View.Yaw=270; Turn.Advance();
    V=Playing(*Turn.M,"warn_sounder_port");
    Require(V && V->TargetL>2*V->TargetR,"playing bearing ignored camera turn");
    F.Bodies[0].Z=-1.4f; Turn.Advance();
    V=Playing(*Turn.M,"warn_sounder_port");
    Require(V && V->TargetL==V->TargetR,"in-gap cue still pulled to one side");
    std::cout << "Gap: worst stereo advantage " << WorstStereo << " dB, mono pitch contrast " << WorstPitch
              << " dB, reversed view, moving listener and cancellation passed\n";
}

void TestPilotWakes()
{
    FScene S;
    PilotStart(S); PilotTell(S,"sounder_port");
    for (int T=0; T<75; ++T) S.Advance();
    auto& F=S.F;
    auto& M=*S.M;
    const auto First=M.Clock;
    PilotRelease(S,"sounder_port"); S.Advance();
    const auto* Bite=Playing(M,"sounder_bite");
    const auto* Wake=Playing(M,"sounder_wake");
    const auto* Foam=Playing(M,"sounder_foam");
    Require(Bite && Bite->Start==First && Bite->TargetL>Bite->TargetR && Bite->Cue.At.X< -2.59f &&
            CopiesOf(M,"sounder_bite")==1 && Wake && Foam &&
            std::abs(Wake->Cue.At.X+1.95f)<.0001f && std::abs(Foam->Cue.At.X-3.35f)<.0001f &&
            std::abs(Wake->Cue.At.Z+6-1.f/12)<.0001f,"wrong blade or crest launch");
    const float Outside=Wake->Cue.Gain;
    while (F.Tick<90) S.Advance();
    PilotTell(S,"sounder_starboard",true,true); S.Advance();
    Wake=Playing(M,"sounder_wake");
    Require(Wake && Wake->Start==First && Playing(M,"warn_sounder_starboard") &&
            !Playing(M,"sounder_plant"),"new tell erased a travelling crest or planted early");
    F.Bodies[0].X=1.4f;
    while (F.Tick<112) S.Advance();
    Wake=Playing(M,"sounder_wake");
    Require(Wake && std::abs(Wake->Cue.At.Z-1.f/12)<.0001f &&
            Wake->Cue.Gain<.30f*Outside,"wash did not cross at 10 metres per second or clear the gap");
    const double Difference=20*std::log10(Outside/Wake->Cue.Gain);
    while (F.Tick<165) S.Advance();
    Require(!Playing(M,"sounder_wake") && !Playing(M,"sounder_foam"),"old crest outlived its field");
    PilotRelease(S,"sounder_starboard"); S.Advance();
    Bite=Playing(M,"sounder_bite");
    Require(Bite && Bite->Start==First+Rate*3/2 && Bite->TargetR>Bite->TargetL && Bite->Cue.At.X>2.59f &&
            CopiesOf(M,"sounder_bite")==1,"second stroke timing or tip");
    while (F.Tick<174) S.Advance();
    const auto PlantAt=M.Clock; S.Advance();
    const auto* Plant=Playing(M,"sounder_plant");
    Require(Plant && Plant->Start==PlantAt,"final blades did not settle");
    F.Bodies[1].X=4; F.Bodies[1].Yaw=TwoPi*.5f;
    while (F.Tick<200) S.Advance();
    Wake=Playing(M,"sounder_wake");
    Require(Wake && std::abs(Wake->Cue.At.X-1.95f)<.0001f &&
            M.LastStart[M.Bank.Find("sounder_plant")]==PlantAt,"released wake followed the pilot or plant repeated");
    std::cout << "Oars: 60000-frame warning, 72000 between catches, 10 m/s, " << Difference
              << " dB wash reduction in opening, one final plant passed\n";
}

void TestPilotDefence()
{
    FScene S;
    PilotStart(S);
    PilotTell(S,"sounder_scull");
    S.Advance();
    auto& M=*S.M;
    Require(CopiesOf(M,"warn_sounder_scull")==1 && !Playing(M,"danger"),
            "the two ivory arcs did not share one guardable tell");
    while (S.F.Tick<63) S.Advance();
    PilotRelease(S,"sounder_scull"); S.Advance();
    Require(CopiesOf(M,"sounder_bite")==2 && CopiesOf(M,"sounder_foam")==2 &&
            CopiesOf(M,"sounder_scull")==1,"lost a sculling blade");
    int Positions=0;
    for (int N=0; N<30; ++N)
    {
        if (N==11) S.Hit("sounder_scull","bronze","perfect",2,1);
        if (N) S.Advance();
        if (N==11)
        {
            const auto* V=Playing(M,"perfect_guard");
            Require(V && V->Cue.Accent==EAccent::Perfect,"parry lost under a sweep");
        }
        for (int I=0; I<M.Live; ++I)
        {
            const auto& V=M.Playing[I];
            if (V.Cue.Key!=M.Bank.Find("sounder_foam")) continue;
            const float Angle=(N*4.5f+17.25f)*TwoPi/360;
            const float X=(V.Cue.Loop>0 ? 1.f : -1.f)*(.825f+2.266738f*std::sin(Angle));
            Require(std::abs(V.Cue.At.X-X)<.0001f &&
                    std::abs(V.Cue.At.Z+6.85f-.18f-2.266738f*std::cos(Angle))<.0001f &&
                    V.Start==63*Quantum,"scull moved off the swept arc or restarted");
            ++Positions;
        }
    }
    for (int I=0; I<6; ++I) S.Advance();
    Require(Positions==60 && !Playing(M,"sounder_foam"),"missing tips or orphaned scull");
    FScene Red;
    PilotStart(Red);
    for (int I=0; I<MaxRequests; ++I) Red.Emit("dodge",1);
    Red.Hit("sounder_scull","bronze","perfect",2,1);
    PilotTell(Red,"sounder_breaker"); Red.Advance();
    auto& R=*Red.M;
    const auto* Code=Playing(R,"danger");
    Require(Code && Code->Start==Frames(.008f) && Playing(R,"perfect_guard") &&
            Playing(R,"warn_sounder_breaker"),"full frame lost breaker, red code or parry");
    while (Red.F.Tick<84) Red.Advance();
    PilotRelease(Red,"sounder_breaker"); Red.Advance();
    const auto* Wash=Playing(R,"sounder_wake");
    Require(Wash && CopiesOf(R,"sounder_bite")==2 && !Playing(R,"sounder_foam") &&
            Playing(R,"sounder_breaker") && Wash->Start==84*Quantum,"central breaker geometry or timing");
    const float Normal=Wash->Cue.Gain;
    const auto WashGain=[&]()
    {
        const auto* V=Playing(R,"sounder_wake");
        Require(V!=nullptr,"missing moving water during defence");
        return V->Cue.Gain;
    };
    Red.F.Online=true; Red.Add("toxotes",2,-1);
    Red.Move(3,"dodge"); Red.Advance();
    Require(WashGain()==Normal,"other player's dodge lowered our wash");
    Red.Move(1,"dodge"); Red.Advance();
    Require(WashGain()<Normal*.4f,"dodge masked by breaker");
    Red.Move(1,"locomotion"); Red.Advance();
    Require(WashGain()==Normal,"wash failed to recover");
    FScene Bronze;
    PilotStart(Bronze);
    Bronze.Hit("thrust_1","water"); Bronze.Advance();
    Require(Playing(*Bronze.M,"sounder_shell_light") && !Playing(*Bronze.M,"hit_water_light"),
            "a direct hit missed the bronze shell");
    for (int I=0; I<10; ++I) Bronze.Advance();
    Bronze.Hit("heavy","water","heavy"); Bronze.Advance();
    Require(Playing(*Bronze.M,"sounder_shell_heavy") && Playing(*Bronze.M,"sounder_shiver") &&
            !Playing(*Bronze.M,"sounder_bite"),"hull confused with blade");
    std::cout << "Scull: 60 tip positions, full-frame breaker, simultaneous blades, defence and hull passed\n";
}

void TestPilotMusic()
{
    FScene Muted, Reference;
    for (auto* S : {&Muted,&Reference})
    {
        PilotStart(*S); S->F.Effects=0;
    }
    for (int T=0; T<263; ++T)
    {
        if (T==0) PilotTell(Muted,"sounder_port");
        if (T==75) PilotRelease(Muted,"sounder_port");
        if (T==90) PilotTell(Muted,"sounder_starboard",true);
        if (T==165) PilotRelease(Muted,"sounder_starboard");
        if (T==190) PilotTell(Muted,"sounder_breaker");
        Muted.Advance(); Reference.Advance();
        Require(std::equal(Muted.Stereo,Muted.Stereo+2*Quantum,Reference.Stereo),
                "muted pilot moved a music or ambience fader");
    }
    auto& Bank=Muted.M->Bank;
    Require(Muted.M->LastStart[Bank.Find("vault")]>=0 &&
            Muted.M->LastTake[Bank.Find("vault")]==Reference.M->LastTake[Bank.Find("vault")],
            "silent effects consumed the next ambient variation");
    PilotRelease(Muted,"sounder_breaker"); Muted.Advance();
    Require(!Playing(*Muted.M,"sounder_bite") && !Playing(*Muted.M,"sounder_wake"),
            "muted effects allocated new voices");
    Muted.F.Effects=1; Muted.Advance();
    Require(Playing(*Muted.M,"sounder_wake") && !Playing(*Muted.M,"sounder_bite"),
            "unmuting missed the active wash or replayed a spent impact");
    const auto* Stem=Bank.First("answer_sounder");
    Require(Stem && Stem->Row.SampleRate==Rate && Stem->Row.Length==49*Rate &&
            Stem->Row.Channels==2,"pilot stem format");
    for (auto* Name : {"prow_gilded","prow_drowned","prow_burning"})
    {
        const auto* Room=Bank.First(Name);
        Require(Room && Room->Row.SampleRate==16000 && Room->Row.Length==49*16000 &&
                Room->Row.Channels==1,"nave player format");
    }
    FScore Steady, Late;
    Require(Steady.Prepare(Bank) && Late.Prepare(Bank),"pilot score setup");
    FListener A=Reference.M->Ear, B=A;
    B.Boss=EBoss::Empress;
    double Delta[3]{};
    for (int T=0; T<50*Rate; ++T)
    {
        if (T==2*Rate) B.Boss=EBoss::Sounder;
        if (T==4*Rate) B.Air=EAir::Drowned;
        if (T==6*Rate) B.Air=EAir::Burning;
        if (T==8*Rate) B.Air=A.Air;
        if (T==10*Rate) B.Lamps=0;
        if (T==11*Rate) B.Lamps=A.Lamps;
        float L=0,R=0,X=0,Y=0,AL=0,AR=0,BL=0,BR=0;
        Steady.Sample(A,L,R,AL,AR); Late.Sample(B,X,Y,BL,BR);
        const int Sec=T/Rate;
        if (Sec==1 || Sec==5 || Sec==7)
            Delta[Sec==1 ? 0 : Sec==5 ? 1 : 2]+=Square(L-X)+Square(R-Y);
        if (Sec==3 || Sec==9 || Sec>=12)
            Require(L==X && R==Y,"room, choir or melody drifted through the wrap");
    }
    Require(Delta[0]>1 && Delta[1]>.01 && Delta[2]>.01,"missing response or silent nave variant");
    std::cout << "Pilot: muted reference identical, three distinct naves, late entry and choir locked through 49 s\n";
}

// Defence drill. Body state, release and damage are independent signals.
void TestPostArms()
{
    for (bool Red : {false,true}) for (bool Cancel : {false,true})
    {
        FScene S;
        S.F.Practice="practice_post";
        S.Add("practice_post",0,-1.7f);
        const int W=Red ? 84 : 72;
        const char* Move=Red ? "post_overhead" : "post_sweep";
        const char* Wind=Red ? "chain_taut" : "draw_creak";
        const char* Release=Red ? "whoosh_heavy" : "whoosh_light";
        auto& M=*S.M;
        for (int T=0; T<60+W+10; ++T)
        {
            if (T==60) { S.Move(2,Move,W,Red ? 1 : 9,Red ? 96 : 84); S.Tell(2,Move,Red); }
            if (Cancel && T==80) S.Emit("telegraphEnd",2); // stale body for several frames
            if (!Cancel && T==60+W) S.Swing(Move,Red ? "heavy" : "light",2);
            if (!Cancel && !Red && T==60+W+3) S.Hit(Move,"bronze","perfect",2,1);
            S.Advance();
            if (T==60)
            {
                auto* Call=Playing(M,Red ? "danger" : "nock");
                Require(Call && Call->Cue.Accent==(Red ? EAccent::Danger : EAccent::Tell) &&
                        Playing(M,Wind) && !Playing(M,Release),"guard post wrong tell");
            }
            if (T==91 && Cancel) Require(!Playing(M,Wind),"post winding after interruption");
            if (T==60+W)
                Require(Cancel ? !Playing(M,Release) : Playing(M,Release) && Playing(M,Release)->Start==T*Quantum,
                        "guard post stroke timing");
        }
        Require(!Playing(M,Wind) && !Playing(M,"contact_heavy") && !Playing(M,"contact_light") &&
                (!!Playing(M,"perfect_guard")==(!Cancel && !Red)),"guard post invented a hit or lost a parry");
    }
    FScene S;
    S.Add("practice_post",0,-1.7f);
    S.Hit("post_sweep","bronze","guarded",2,1);
    S.Advance();
    Require(Playing(*S.M,"guard") && !Playing(*S.M,"perfect_guard"),"ordinary post guard changed");
    std::cout<<"Post arms: ivory, red, 72/84 tick releases, guard, parry, clear and cancellation passed\n";
}

void VerifySounder()
{
    TestPostArms();
    TestPilotWatches();
    TestPilotBearing();
    TestPilotWakes();
    TestPilotDefence();
    TestPilotMusic();
}
