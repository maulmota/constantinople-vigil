// Numerical checks run by render.cpp against the shipping PCM and mixer.
const FVoice* Playing(const FMixer& M, const char* Name)
{
    const int Key=M.Bank.Find(Name);
    Require(Key>=0,"test cue missing");
    for (int I=0; I<M.Live; ++I) if (M.Playing[I].Cue.Key==Key) return &M.Playing[I];
    return nullptr;
}

float Maximum(const float* Stereo, int First=0, int End=Quantum)
{
    float Peak=0;
    for (int I=First*2; I<End*2; ++I) Peak=std::max(Peak,std::abs(Stereo[I]));
    return Peak;
}

void TestChamber()
{
    auto M=NewMixer();
    // At every fourth output sample interpolation lands on the exact
    // 12 kHz convolver output. Compare this to time-domain convolution.
    float Source[32]{}, Low=0, Filtered=0;
    for (int I=0; I<32; ++I)
    {
        for (int J=0; J<4; ++J)
        {
            Low+=.41f*((I+J==0 ? 1.f : 0.f)-Low);
            Filtered+=.4f*(Low-Filtered);
        }
        Source[I]=Filtered;
    }
    for (const bool Small : {false,true})
    {
        M->Chamber.Clear(Small);
        const auto* H=M->Bank.First(Small ? "room_narthex" : "room_nave");
        const int Length=static_cast<int>(H->Row.Length);
        const int Trim=Small ? 91 : 128;
        double Error=0, Energy=0, Difference=0;
        for (int I=0; I<Length+350; ++I)
        {
            float L,R;
            for (int J=0; J<4; ++J) M->Chamber.Sample(I+J==0 ? 1.f : 0.f,L,R);
            for (int C=0; C<2; ++C)
            {
                double Reference=0;
                for (int J=0; J<32; ++J)
                {
                    const int Offset=I-128-J+Trim;
                    if (Offset>=Trim && Offset<Length)
                        Reference+=Source[J]*H->Read(Offset,C)*H->Row.Gain;
                }
                Error=std::max(Error,std::abs(Reference-(C ? R : L)));
                Energy+=Reference*Reference;
            }
            Difference+=Square(L-R);
        }
        Require(Error<.00001 && Energy>.000001 && Difference>.000001,"stereo convolution mismatch");
        std::cout << H->Row.Name << " maximum error against direct convolution " << Error << '\n';
    }
}

void TestTransport()
{
    const auto M=NewMixer();
    for (bool Boss : {false,true})
    {
        FScore Always, LitAgain;
        Require(Always.Prepare(M->Bank) && LitAgain.Prepare(M->Bank),"chorus setup failed");
        FListener A;
        A.Air=EAir::Gilded; A.Watch=8; A.Safe=false; A.Intensity=.1f;
        A.Boss=Boss ? EBoss::Empress : EBoss::None;
        FListener B=A;
        double Diff=0;
        for (int I=0; I<4*Rate; ++I)
        {
            // A single singer disappears and returns without starting a
            // phrase again, including in the separate seven-beat meter.
            if (I==Rate/2) B.Lamps=4094;
            if (I==3*Rate) B.Lamps=4095;
            float L=0,R=0,X=0,Y=0,HL=0,HR=0,HX=0,HY=0;
            Always.Sample(A,L,R,HL,HR);
            LitAgain.Sample(B,X,Y,HX,HY);
            Require(HL==HX && HR==HY,"lamp altered an unrelated bed");
            if (I<Rate/2 || I>Frames(3.75f))
                Require(L==X && R==Y,"relit singer lost sample alignment");
            else Diff+=Square(L-X)+Square(R-Y);
        }
        Require(Diff>1,"lamp change inaudible");
    }
    std::cout << "Relit singers rejoined sample-exactly in both meters\n";
}

void TestFirstWatch()
{
    // A dark reference removes the bed and the identical drum performance.
    // Both early tiers have one singer. Measure the actual stereo output,
    // including the pan law and the return to the original sample clock.
    const auto M=NewMixer();
    for (float Pressure : {.106f,.36f})
    {
        FScore Part[6];
        for (auto& V : Part) Require(V.Prepare(M->Bank),"early choir setup");
        FListener Ear;
        Ear.Air=EAir::Gilded; Ear.Watch=1; Ear.Safe=false; Ear.Intensity=Pressure;
        constexpr int Mask[]={0,4095,4095^(1<<5),4095^(1<<6),1<<5,1<<6};
        double Left[6]{},Right[6]{};
        constexpr int Beat=25200;
        for (int I=0; I<Rate*3; ++I)
        {
            float L[6]{},R[6]{},AL[6]{},AR[6]{};
            for (int J=0; J<6; ++J)
            {
                Ear.Lamps=(I>=2*Beat && I<4*Beat) ? Mask[J] : 4095;
                Part[J].Sample(Ear,L[J],R[J],AL[J],AR[J]);
                Require(AL[J]==AL[0] && AR[J]==AR[0],"lamp changed the room signal");
                if (I>=2*Beat+Frames(.25f) && I<4*Beat)
                {
                    Left[J]+=Square(L[J]-L[0]); Right[J]+=Square(R[J]-R[0]);
                }
                if (I>=4*Beat+Frames(.25f)) Require(L[J]==L[0] && R[J]==R[0],"relit cantor lost phase");
            }
        }
        const double Reference=Left[1]+Right[1];
        Require(Reference>1,"no early soloist");
        for (int J=2; J<6; ++J)
        {
            const double Expected=.18+.82*(J<=3 ? 11 : 1)/12.;
            const double Heard=std::sqrt((Left[J]+Right[J])/Reference);
            Require(std::abs(Heard-Expected)<.0001,"first Watch lost the choir curve");
        }
        Require(Right[2]>Left[2] && Left[3]>Right[3] && Left[4]>Right[4] && Right[5]>Left[5],
                "the voice leaned away from a surviving lamp");
    }
    FScene Quiet,Low,Full;
    for (int I=0; I<170; ++I)
    {
        for (auto* S : {&Quiet,&Low,&Full})
        {
            S->F.Ambience=S->F.Effects=0;
            S->F.Music=S==&Quiet ? 0.f : S==&Low ? .1625f : .65f;
            if (I==32) S->F.Lamps=1;
            if (I==88) S->F.Lamps=0;
            if (I==125) S->F.Lamps=4095;
            S->Advance();
        }
        Require(Maximum(Quiet.Stereo)==0,"lamp bypassed mute");
        for (int J=0; J<2*Quantum; ++J)
            Require(std::abs(Low.Stereo[J]*4-Full.Stereo[J])<.000001f,"reduced music changed lamp balance");
    }
    Require(Low.Peak>.0001f,"missing reduced music");
    std::cout<<"First Watch solo, both tiers, last lamp, stereo, silence, music fader and relight passed\n";
}

void TestDirector()
{
    for (int I=0; I<3; ++I)
    {
        static constexpr ETimbre Choices[]={ETimbre::Gravel,ETimbre::Clear,ETimbre::Low};
        FScene S;
        for (int T=0; T<=15; ++T) { Portrait(S,T,I); S.Advance(); }
        const FVoice* V=Playing(*S.M,"breath_effort");
        Require(V && V->Cue.Voice==Choices[I] && V->RateNow>.93f && V->RateNow<1.07f,
                "fighter timbre override lost");
    }
    {
        FScene S;
        S.F.Bodies[0].Out=true;
        S.Add("varangian",6,-2).Build.Look.Choice="Clear";
        S.F.Online=true;
        S.Emit("skill",2).Move="peal";
        S.Advance();
        const FVoice* V=Playing(*S.M,"breath_effort");
        Require(S.M->Ear.X==6 && S.M->Ear.Z==-2 && V && V->Cue.Voice==ETimbre::Clear &&
                !V->Cue.At.Spatial,"spectator followed wrong fighter or voice");
        S.Emit("ringOut",2); S.Advance();
        Require(Playing(*S.M,"semantron") && !Playing(*S.M,"ring_city"),"friend ended our night");
    }
    {
        FScene S;
        S.Add("quadriga",-2,-4);
        S.BreakBridle(0); S.BreakBridle(1);
        S.Advance();
        const FVoice* V=Playing(*S.M,"chain_break");
        Require(V && V->Cue.At.X<-3 && Playing(*S.M,"fleck_bronze") && Playing(*S.M,"wire") &&
                !Playing(*S.M,"death_glass"),"bronze bridle routed as glass");
        Require(LooseHorse(7) && LooseHorse(11) && LooseHorse(13) && LooseHorse(14) &&
                !LooseHorse(10) && !LooseHorse(0),"incorrect bridle mask");
    }
    {
        FScene S;
        S.Add("gilt_hound", 0, -2);
        S.Move(1,"thrust_1",11);
        for (int I=0; I<11; ++I) S.Advance();
        const int Key=S.M->Bank.Find("whoosh_light");
        const auto Start=S.M->LastStart[Key];
        Require(Start>=0 && Start<S.M->Clock && !Playing(*S.M,"contact_light"),"late approach or early impact");
        S.F.Bodies[0].ActionTick+=3;
        S.F.Bodies[0].FrozenUntil=S.F.Tick+3;
        S.Swing("thrust_1"); S.Hit("thrust_1","gold");
        S.Advance();
        Require(S.M->LastStart[Key]==Start && Playing(*S.M,"contact_light"),"hit stop re-triggered swing");
        for (int I=0; I<12; ++I) S.Advance();
        S.Hit("execute","gold","execution",1,2,false,true);
        S.Advance();
        Require(Maximum(S.Stereo,600)==0,"execution release not silent");
        S.Advance();
        Require(Maximum(S.Stereo)==0,"execution gap leaked");
        S.Advance(); S.Advance();
        Require(Maximum(S.Stereo)>.1f,"execution missing");
    }
    {
        FScene S;
        S.Move(1,"charge");
        S.Advance();
        const auto* Begin=Playing(*S.M,"charge");
        Require(Begin && Begin->Cue.Loop==1,"missing charge");
        const auto At=Begin->Start;
        for (int I=0; I<108; ++I) S.Advance();
        Require(Playing(*S.M,"charge") && Playing(*S.M,"charge")->Start==At,"charge restarted");
        S.F.Paused=true;
        S.Director.UI("equip"); S.Advance();
        Require(Playing(*S.M,"ui_equip"),"pause silenced controls");
        for (int I=0; I<8; ++I) S.Advance();
        Require(!Playing(*S.M,"charge"),"orphan loop");
        S.F.Volume=0;
        for (int I=0; I<24; ++I) S.Advance();
        Require(Maximum(S.Stereo)==0,"master failed to mute");
    }
    std::cout << "Voice, spectator, bridle, wind-up, hit stop, execution, pause and loop checks passed\n";
}

void TestBuses()
{
    const auto M=NewMixer();
    FPacket Data;
    Data.Ear.Air=EAir::Gilded;
    Data.Ear.Music=Data.Ear.Ambience=0;
    const int Contact=M->Bank.Find("contact_heavy");
    Data.Add(Contact, FPoint(-11,-3), .56f);
    Data.Add(Contact, FPoint(1,-2), 1.f, 1.f, 0, 1, 0, EAccent::Heavy);
    Data.Add(M->Bank.Find("death_bronze"));
    Data.Add(M->Bank.Find("vault"));
    float X[Quantum*2]{};
    Require(M->Queue.Push(Data),"queue unavailable");
    M->Render(X,Quantum);
    const auto* Heard=Playing(*M,"contact_heavy");
    Require(Heard && Heard->Cue.At.X==1 && M->HitDuck.Target<.7f,"distant hit stole local attack");
    Require(Heard->TargetR>Heard->TargetL,"camera panning reversed");
    Data.Count=0;
    Data.Ear.Effects=0;
    M->Queue.Push(Data);
    for (int I=0; I<12; ++I) M->Render(X,Quantum);
    Require(Maximum(X)==0,"effects leaked through the room");
    Data.Ear.Ambience=.7f;
    M->Queue.Push(Data);
    for (int I=0; I<12; ++I) M->Render(X,Quantum);
    Require(Maximum(X)>.001f,"ambient bed did not return");
    Data.Ear.Ambience=0;
    M->Queue.Push(Data);
    for (int I=0; I<12; ++I) M->Render(X,Quantum);
    Require(Maximum(X)==0,"ambient tail leaked after mute");
    std::cout << "Independent effects and ambience returns, panning and local attack priority passed\n";
}

void TestPressure()
{
    FScene S;
    S.Add("drowned_oarsman",0,-2);
    auto& M=*S.M;
    constexpr const char* Strikes[]={"hit_marble_light","hit_bronze_heavy","hit_water_light","contact_light",
        "contact_heavy","thump","death_gold","hit_glass_light","axe_arc","arrow_wood","axe_edge","sabre_edge",
        "mace_arc","spear_edge","fleck_marble","fleck_glass","fleck_gold","fleck_bronze","hit_flesh_heavy",
        "hit_bronze_light","hit_gold_light","death_bronze","ignite","flame_pot","shipbreaker","staff_wick",
        "step_marble_bare","step_marble_bronze","step_marble_boot","step_marble_soft","step_marble_paw",
        "step_marble_sandal","armour","quiver","valve","coins","cloth","staff_tap","wire","flask","oath",
        "rise_moth","warn_warden","warn_archer","warn_echo","lamp_out","vault","tide","embers_high","bell"};
    FPacket Data;
    Data.Ear.Air=EAir::Burning;
    Data.Ear.Safe=false;
    Data.Ear.Intensity=1;
    Data.Ear.Watch=9;
    int MaxLive=0;
    float Peak=0;
    for (int T=0; T<180; ++T)
    {
        Data.Count=0;
        for (int Repeat=0; Repeat<3; ++Repeat)
            for (const char* Name : Strikes)
                Data.Add(M.Bank.Find(Name), FPoint(.18f*Repeat,-.2f));
        Require(Data.Count==MaxRequests && M.Queue.Push(Data),"request budget");
        M.Render(S.Stereo,Quantum);
        MaxLive=std::max(MaxLive,M.Live);
        Peak=std::max(Peak,Maximum(S.Stereo));
        Require(M.Live<=MaxVoices && std::isfinite(Peak) && Peak<=.790001f,"voice cap or limiter failed");
    }
    Require(MaxLive>=45,"pressure test did not exercise stealing");
    // A stalled device drops excess transient packets. The wooden strike is
    // persistent and still plays once when the audio device begins reading.
    S.F.Tick=180;
    for (unsigned I=0; I<FQueue::Count; ++I) Require(M.Queue.Push(Data),"queue too small");
    S.Emit("ringOut",1);
    S.Advance();
    S.Advance();
    Require(Playing(M,"ring_city") && Playing(M,"sting_ring"),"ending lost during saturation");
    const auto RingAt=M.RingAt;
    S.Emit("ringOut",1);
    S.Advance();
    Require(M.RingAt==RingAt,"ending double-triggered");
    for (int T=0; T<170; ++T)
    {
        if (T==21) S.F.Phase="hub";
        if (T==89) S.Director.UI("move");
        S.Advance();
        if (T>74 && T<125) Require(Maximum(S.Stereo)==0,"early hub interrupted main silence");
    }
    Require(Playing(M,"ring_city") && Maximum(S.Stereo)>0,"morning lost at hub");
    std::cout << MaxLive << " active or fading voices under pressure, peak " << Peak
              << ", queue recovery and transition to hub passed\n";
}

void TestCallbackSizes()
{
    const auto A=NewMixer(), B=NewMixer();
    FPacket P;
    P.Ear.Safe=false; P.Ear.Intensity=.94f; P.Ear.Air=EAir::Drowned;
    P.Add(A->Bank.Find("hit_bronze_heavy"),FPoint(-1,-1));
    P.Add(A->Bank.Find("tide"),FPoint(2,0),.8f,1.f,.093f);
    P.Add(A->Bank.Find("wildfire"),FPoint(),.8f,1.f,0,1,23);
    Require(A->Queue.Push(P) && B->Queue.Push(P),"callback setup");
    constexpr int Length=Rate*2+311;
    std::vector<float> X(Length*2), Y(Length*2);
    A->Render(X.data(),Length);
    constexpr int Sizes[]={512,1024,256,127,960,511,128,512,800};
    for (int I=0, J=0; I<Length; ++J)
    {
        const int FramesToMix=std::min(Length-I,Sizes[J%9]);
        B->Render(Y.data()+2*I,FramesToMix);
        I+=FramesToMix;
    }
    Require(X==Y,"device buffer length changed mix timing");
    std::cout << "Identical output across 127 to 1024 frame callback sizes\n";
}

void TestBow()
{
    FScene S;
    S.F.Music=S.F.Ambience=0;
    S.F.Bodies[0].Kind="toxotes";
    S.Add("drowned_oarsman",1,-8);
    double Early=0, Late=0;
    static constexpr FName Moves[]={"shot_1","shot_2","shot_3"};
    for (int I=0; I<18; ++I)
    {
        const int Part=I%3;
        const FName Move=Moves[Part];
        const int64_t Start=S.M->Clock;
        S.Swing(Move);
        for (int J=0; J<1+(Part==2); ++J)
        {
            S.Loose("arrow",0);
            S.F.Events.back().Move=Move;
        }
        float Last=0;
        for (int T=0; T<10; ++T)
        {
            S.Advance();
            if (!T)
            {
                const auto* Horn=Playing(*S.M,"bow_horn");
                Require(Horn && Horn->Start==Start && !Horn->Cue.At.Spatial && Horn->Cue.Accent==EAccent::Release,
                        "bow attack no longer anchored to release");
                Require(Playing(*S.M,"bow_release") && (Playing(*S.M,"string_snap")!=nullptr)==(Part==2),
                        "wrong bow articulation");
                Require((Part!=1 || Horn->RateNow>1.12f) && (Part!=2 || Horn->RateNow<1.f),
                        "return and paired draw lost their pitch contrast");
            }
            // A first difference emphasizes the bright attack. Compare the
            // first 10 ms after lookahead with the 40-85 ms fletching pass.
            for (int J=0; J<Quantum; ++J)
            {
                const int At=T*Quantum+J-FMaster::Delay;
                const float Mono=.5f*(S.Stereo[J*2]+S.Stereo[J*2+1]);
                if (At>=0 && At<Frames(.01f)) Early+=Square(Mono-Last);
                if (At>=Frames(.04f) && At<Frames(.085f)) Late+=Square(Mono-Last);
                Last=Mono;
            }
        }
        Require(!Playing(*S.M,"arrow_wood"),"premature arrow impact");
        S.Hit(Move,"water",Part==2 ? "heavy" : "light");
        if (Part==2) S.Hit(Move,"water","heavy");
        S.Advance();
        const char* Water=Part==0 ? "hit_water_light" : Part==1 ? "fleck_water" : "hit_water_heavy";
        const auto* Wet=Playing(*S.M,Water);
        const auto* Wood=Playing(*S.M,"arrow_wood");
        Require(Wood && Wet && Wet->Start>Wood->Start && Wet->Damping<1 && Wet->Cue.At.Spatial,
                "missing wood, depth or damped water response");
        if (Part==1) Require(!Playing(*S.M,"hit_water_light"),"skim layered a second splash");
        if (Part==2)
        {
            int Deep=0;
            for (int K=0; K<S.M->Live; ++K) Deep+=S.M->Playing[K].Cue.Key==Wet->Cue.Key;
            Require(Deep==1,"paired shot doubled its heavy impact");
        }
        for (int T=0; T<43; ++T) S.Advance();
    }
    const double Contrast=10*std::log10(4.5*Early/Late);
    Require(std::isfinite(Contrast) && Contrast>4,"bow swish masks the attack");
    S.F.Flood=.14f;
    S.Move(1,"shot_1",14);
    for (int I=0; I<28; ++I)
    {
        auto& B=S.F.Bodies[0];
        B.Vx=2.7f; B.X+=B.Vx/60;
        S.Advance();
    }
    Require(Playing(*S.M,"step_marble_soft") && Playing(*S.M,"step_water_light"),
            "wet bow strafe lost the foot or splash");
    std::cout << "18 releases, skims, paired hits and wet strafe passed, attack vs swish "
              << Contrast << " dB (first difference)\n";
}

void TestWarnings()
{
    FScene S;
    S.F.Watch=6;
    S.Add("porphyry_empress",-7,-9);
    S.Add("drowned_oarsman",2,-2);
    // Saturate the game-thread packet before a perfect guard and a fan of
    // three red vein warnings, as generated by one Empress attack.
    for (int I=0; I<MaxRequests; ++I) S.Emit("dodge",1);
    S.Hit("overhead","bronze","perfect",3,1);
    for (int I=0; I<3; ++I)
    {
        S.Tell(2,"vein",true);
        S.F.Events.back().Id=S.F.Warnings.back().Id=50+I;
    }
    S.Advance();
    const auto* Danger=Playing(*S.M,"danger");
    const auto* Tell=Playing(*S.M,"warn_empress");
    Require(Danger && Tell && Playing(*S.M,"perfect_guard"),"saturation lost a parry or red tell");
    Require(Danger->Start==Frames(.008f) && Danger->TargetL>Danger->TargetR &&
            Tell->Start==0 && Danger->Wet<.06f,"red attack timing, depth or direction lost");
    Require(S.M->WarningDuck.Target<.65f && S.M->HitDuck.Target<.45f,"guard or red signal lost priority");
    for (int I=0; I<58; ++I) S.Advance();
    Require(S.M->WarningDuck.Value>.99f,"warning held the score down");
    S.Tell(3,"lunge");
    S.Advance();
    const auto* Oar=Playing(*S.M,"warn_drowned");
    Require(Oar && Oar->Cue.Accent==EAccent::Tell && !Playing(*S.M,"danger") &&
            S.M->WarningDuck.Target>.75f && S.M->WarningDuck.Target<.9f,"guardable tell misclassified");
    FScene Muted, Reference;
    for (auto* Scene : {&Muted,&Reference})
    {
        Scene->F.Effects=0;
        Scene->Add("bronze_sentinel",2,-4);
    }
    Muted.Tell(2,"stomp",true);
    for (int I=0; I<30; ++I)
    {
        Muted.Advance(); Reference.Advance();
        Require(std::equal(Muted.Stereo,Muted.Stereo+2*Quantum,Reference.Stereo),
                "muting effects left audible warning ducking");
    }
    std::cout << "Full packet parry, red fan, normal tell, music recovery and effects mute passed\n";
}

void Verify()
{
    TestChamber(); TestTransport(); TestFirstWatch(); TestDirector(); TestBuses(); TestPressure(); TestCallbackSizes();
    TestBow(); TestWarnings();
}
