namespace Sunrise
{
void Gate()
{
    FScene S;
    auto& F=S.F;
    for (int I=0; I<13; ++I)
    {
        F.Tick=111; Victory(S); F.Practice={}; F.LocalId=1;
        auto& B=F.Bodies[0]; B.Hp=100; B.Out=B.RungOut=false; B.Kind="martim";
        switch (I)
        {
        case 0: F.Watch=9; break;
        case 1: F.Watch=11; break;
        case 2: F.Phase="wave"; break;
        case 3: F.Result="fell"; break;
        case 4: F.Practice="echo"; break;
        case 5: F.LocalId=8; break;
        case 6: B.Hp=0; break;
        case 7: B.Out=true; break;
        case 8: B.RungOut=true; break;
        case 9: F.DawnSeconds=-1; break;
        case 10: B.Kind="echo"; break;
        case 11: break;
        case 12: F.DawnSeconds=5; break;
        }
        S.Director.Update(S.M->Bank,F,1.f/60,true,S.M->Queue);
        S.M->Queue.Drain([&](const FPacket& Data)
        {
            int Count=0;
            for (int J=0; J<Data.Count; ++J)
                Count+=Data.Requests[J].Key==S.M->Bank.Find("sting_dawn");
            Require(Data.Ear.Dawn==(I>=11) && Count==(I>=11 ? 1 : 0),"wrong Dawn audience");
        });
    }
    F.Tick=210; Victory(S);
    S.Emit("over").Result="dawn"; S.Emit("ringOut",1);
    S.Advance();
    Require(!S.M->Ear.Dawn && Playing(*S.M,"ring_city") && Playing(*S.M,"sting_ring") &&
            !Playing(*S.M,"sting_dawn"),"Dawn displaced Ring Out");
    std::cout<<"Dawn: eleven exclusions, ordinary and reduced displays, late state and Ring Out priority passed\n";
}

void Continuity()
{
    FScene A,B,C;
    double Answer=0;
    const int64_t Start=120*Quantum;
    for (int T=0; T<882; ++T)
    {
        CloseNight(A,T); CloseNight(B,T,false,true,93); CloseNight(C,T,false,true,0);
        if (T==367 || T==523) B.Emit("over").Result="dawn";
        A.Advance(); B.Advance(); C.Advance();
        Require(!std::memcmp(A.Stereo,B.Stereo,sizeof(A.Stereo)) &&
                !std::memcmp(A.Stereo,C.Stereo,sizeof(A.Stereo)),"skip or repeated result changed the sound");
        if (T==120)
        {
            int Count=0;
            for (int I=0; I<A.M->Live; ++I)
            {
                const FVoice& V=A.M->Playing[I];
                if (V.Cue.Accent!=EAccent::Petal || V.FadeStep<0) continue;
                const auto Crest=V.Start-Start+Frames(.096f/V.Cue.Pitch);
                const int Expected=Frames(Count ? 3.72f : 1.7f);
                Require(std::abs(Crest-Expected)<=1 && V.Jitter==1,"wick mistimed");
                ++Count;
            }
            Require(Count==2 && !Playing(*A.M,"coins"),"missing light or overlapping loot");
        }
        if (T>=120 && T<778)
        {
            const auto* V=Playing(*A.M,"sting_dawn");
            Require(V && V->Start==Start && V->FadeStep>=0 && V->Jitter==1,"cadence restarted or detuned");
            const double Time=(A.M->Clock-Start)/double(Rate);
            Require(std::abs(V->Cursor/V->Take->Row.SampleRate-Time)<1./Rate,"melody moved with the menu");
        }
        if (T>=455 && T<540)
            for (float X : A.Stereo) Answer+=X*X;
    }
    Require(Answer>1. && !Playing(*A.M,"sting_dawn") && A.M->MusicDuck.Value>.90f,
            "missing D or missing return under summary");
    std::cout<<"Dawn: 705600 stereo frames identical for full watch, 1.55 s skip and reduced motion, "
             <<"both breaths within one sample, original 11 s cadence passed\n";
}

void Transfer()
{
    for (int Exit : {2,121,301,565,780})
    {
        FScene S;
        auto& F=S.F;
        F.Tick=119; F.Music=1; F.Effects=F.Ambience=0;
        S.Advance(); Victory(S);
        for (int I=0; I<Exit; ++I) { F.Tick=120; S.Advance(); }
        F.Phase="hub"; F.Result={}; F.DawnSeconds=-1; F.Watch=0;
        const int64_t Start=S.M->Clock;
        for (int I=0; I<88; ++I)
        {
            F.Tick=I==4 ? 0 : I+1;
            S.Advance();
            const bool Dawn=Playing(*S.M,"sting_dawn")!=nullptr;
            if (Exit<660)
            {
                if (I<23) Require(Dawn && S.M->MusicDuck.Value==0,"abrupt cut or early hub music");
                if (I>26) Require(!Dawn,"ending leaked into the hub");
                Require(!Dawn || S.M->MusicDuck.Value==0,"overlapping scores");
                Require(S.M->DawnFadeUntil-Start==Frames(.42f)+FMaster::Delay,"fade restarted on second reset");
            }
            else Require(!S.M->DawnFadeUntil,"late departure needlessly silenced the hub");
        }
        Require(S.M->MusicDuck.Value>.90f,"hub did not resume");
    }
    std::cout<<"Dawn: four live exits, one late exit, 420 ms farewell and repeated reset without score overlap passed\n";
}

void Pressure()
{
    FScene S;
    S.F.Tick=119; S.Advance(); Victory(S);
    FPacket Empty;
    Empty.Ear=S.M->Ear;
    for (unsigned I=0; I<FQueue::Count; ++I) Require(S.M->Queue.Push(Empty),"short queue");
    S.Emit("over").Result="dawn"; S.Advance();
    Require(!Playing(*S.M,"sting_dawn"),"blocked packet should retry");
    for (int I=0; I<140; ++I) S.Emit("heal",1).Amount=29;
    S.Advance();
    Require(Playing(*S.M,"sting_dawn") && Playing(*S.M,"dawn"),"retry lost opening at full pressure");
    for (int Mode=0; Mode<5; ++Mode)
    {
        FScene Test;
        auto& F=Test.F;
        F.Tick=140; Victory(Test,5); F.Online=true;
        F.Effects=Mode==0 || Mode==2 ? 1.f : 0.f;
        F.Ambience=Mode==0 || Mode==3 ? 1.f : 0.f;
        F.Music=Mode==0 || Mode==1 ? .65f : 0;
        if (!Mode) F.Volume=0;
        double Energy=0;
        for (int I=0; I<290; ++I)
        {
            F.Tick=140; Test.Advance();
            if (!I)
            {
                Require(bool(Playing(*Test.M,"dawn"))==(F.Effects>0),"wrong effects fallback");
                Require(bool(Playing(*Test.M,"lamp_lit"))==(F.Ambience>0),"wrong wick fader");
            }
            for (float X : Test.Stereo) Energy+=X*X;
        }
        Require((!Mode || Mode==4) ? Energy==0. : Energy>.01,"wrong isolated fader");
    }
    std::cout<<"Dawn: sleeping queue, saturated packet and five fader combinations passed\n";
}
}

void VerifyDawn()
{
    Sunrise::Gate();
    Sunrise::Continuity();
    Sunrise::Transfer();
    Sunrise::Pressure();
}
