namespace Sunrise
{
void Gate()
{
    FScene S;
    auto& F=S.F;
    for (int I=0; I<20; ++I)
    {
        F.Tick=111; Victory(S); F.Practice={}; F.LocalId=1; F.Original=false;
        auto& B=F.Bodies[0]; B.Hp=100; B.Out=B.RungOut=false; B.Kind="martim";
        B.RungWatch=B.DownUntil=0;
        switch (I)
        {
        case 0: F.Watch=8; break;
        case 1: F.Watch=13; break;
        case 2: F.Phase="wave"; break;
        case 3: F.Result="fell"; break;
        case 4: F.Practice="echo"; break;
        case 5: F.LocalId=8; break;
        case 6: B.Hp=0; break;
        case 7: B.Out=true; break;
        case 8: B.RungOut=true; break;
        case 9: F.DawnSeconds=-1; break;
        case 10: B.Kind="echo"; break;
        case 11: F.Original=true; F.Watch=10; break;
        case 12: F.Original=true; F.Watch=12; break;
        case 13: F.Result="interrupted"; break;
        case 14: B.DownUntil=215; break;
        case 15: B.RungOut=true; B.RungWatch=9; break;
        case 16: B.RungOut=true; B.RungWatch=12; B.Hp=0; break;
        case 17: B.RungOut=true; B.RungWatch=12; B.Out=true; break;
        case 18: break;
        case 19: F.DawnSeconds=5; break;
        }
        // Delayed or duplicated network events cannot override the frame.
        S.Emit("over").Result="dawn";
        if (F.Phase=="over") S.Emit("ringOut",1);
        S.Director.Update(S.M->Bank,F,1.f/60,true,S.M->Queue);
        F.Events.clear();
        S.M->Queue.Drain([&](const FPacket& Data)
        {
            int Count=0, Endings=0;
            for (int J=0; J<Data.Count; ++J)
            {
                const int Key=Data.Requests[J].Key;
                Count+=Key==S.M->Bank.Find("sting_dawn");
                Endings+=Key==S.M->Bank.Find("sting_ring") || Key==S.M->Bank.Find("ring_city") ||
                         Key==S.M->Bank.Find("dawn") || Key==S.M->Bank.Find("lamp_lit");
            }
            Require(Data.Ear.Dawn==(I>=18) && Count==(I>=18 ? 1 : 0) && Endings==(I>=18 ? 3 : 0),
                    "wrong Dawn audience");
        });
    }
    F.Tick=210; F.Watch=8; F.Result="rang_out"; F.DawnSeconds=-1;
    F.Bodies[0].RungOut=true; F.Bodies[0].RungWatch=8;
    S.Emit("over").Result="rang_out"; S.Emit("ringOut",1);
    S.Advance();
    Require(!S.M->Ear.Dawn && Playing(*S.M,"ring_city") && Playing(*S.M,"sting_ring") &&
            !Playing(*S.M,"sting_dawn"),"Dawn displaced Ring Out");
    std::cout<<"Dawn: eighteen exclusions including stale events, ordinary and reduced displays, Ring Out passed\n";
}

void Results()
{
    for (int Watch : {9,10,11,12}) for (bool Original : {false,true}) for (bool Ring : {false,true})
    {
        if (Original && Watch!=9) continue;
        FScene S; auto& F=S.F;
        F.Tick=720; F.Watch=Watch; F.Original=Original; F.Online=true; F.Keeper=true;
        F.Phase=Ring ? "choice" : "wave";
        S.Add("toxotes",2,3);
        if (Ring)
        {
            F.Bodies[0].RungOut=true; F.Bodies[0].RungWatch=Watch;
            S.Emit("ringOut",1);
        }
        S.Advance();
        Require(!S.M->Ear.Dawn && !Playing(*S.M,"ring_city") && !Playing(*S.M,"sting_dawn"),"premature ending");
        F.Phase="over"; F.Result="dawn"; F.DawnSeconds=0;
        S.Emit("over").Result="dawn";
        if (Ring) { S.Emit("ringOut",1); S.Emit("ringOut",2); }
        S.Advance();
        const FVoice* Theme=Playing(*S.M,"sting_dawn");
        Require(S.M->Ear.Dawn && S.M->Ear.KeeperDawn==(Watch==12) && Theme && !Playing(*S.M,"ring_city") &&
                !Playing(*S.M,"sting_ring") && !Playing(*S.M,"semantron"),"wrong vote or Keeper cue");
        int Breaths=0;
        for (int I=0; I<S.M->Live; ++I)
        {
            const auto& V=S.M->Playing[I];
            if (V.Cue.Accent!=EAccent::Petal) continue;
            if (!Breaths) Require(std::abs(V.Start-Quantum+Frames(.096f/V.Cue.Pitch)-Frames(1.7f))<=1,
                                  "first smaller wick moved");
            ++Breaths;
        }
        Require(Breaths==(Watch==12 ? 2 : 1),"wrong number of wick breaths");
        const double Cursor=Theme->Cursor/Theme->Take->Row.SampleRate;
        Require(std::abs(Cursor-1./60.-(Watch==12 ? 0. : 3.56))<1./Rate,"wrong pickup");
    }
    for (bool Split : {false,true})
    {
        FScene S; auto& F=S.F; F.Phase="choice"; F.Watch=9; F.Tick=620; F.Online=true;
        S.Add("toxotes",1,0);
        F.Bodies[0].RungOut=true; F.Bodies[0].RungWatch=9;
        S.Emit("ringOut",1);
        for (int T=0; T<130; ++T)
        {
            S.Advance();
            Require(!Playing(*S.M,"ring_city") && !Playing(*S.M,"sting_dawn"),"room still voting");
        }
        if (Split) { F.Phase="breath"; F.Watch=10; S.Emit("oath",2); }
        else { F.Phase="over"; F.Result="interrupted"; S.Emit("over").Result="dawn"; }
        const int64_t Start=S.M->Clock;
        S.Advance();
        Require(!Playing(*S.M,"sting_dawn") && bool(Playing(*S.M,"ring_city"))==Split &&
                bool(Playing(*S.M,"sting_ring"))==Split,"lost split vote or played interrupted ending");
        if (!Split) continue;
        for (int T=0; T<770; ++T) S.Advance();
        F.Phase="over"; F.Result="dawn"; F.DawnSeconds=5;
        S.Emit("ringOut",1); S.Emit("over").Result="dawn"; S.Advance();
        Require(!S.M->Ear.Dawn && S.M->RingAt==Start && !Playing(*S.M,"ring_city") &&
                !Playing(*S.M,"sting_dawn"),"former spectator heard another ending");
    }
    std::cout<<"Dawn: Original IX and Expanded IX-XII, standing and final rings, split and interrupted votes passed\n";
}

void ShortPhrase()
{
    FScene A,B,C;
    const int Strike=42, Win=Strike+84;
    for (int T=0; T<Win+570; ++T)
    {
        for (FScene* S : {&A,&B,&C})
        {
            auto& F=S->F;
            if (!T) { F.Original=true; F.Watch=9; F.Boss=true; S->Add("quadriga",.3f,-2.25f); }
            if (T==Strike) { F.Bodies[1].Hp=0; S->Hit("heavy","bronze","heavy",1,2,true,true); }
            if (T>=Strike) F.Tick=Strike;
            if (T>=Win)
            {
                F.Phase="over"; F.Result="dawn";
                F.DawnSeconds=S==&C || (S==&B && T>=Win+39) ? 5.f : std::min(5.f,(T-Win)/60.f);
                if (T==Win || (S==&B && (T==Win+39 || T==Win+315))) S->Emit("over").Result="dawn";
            }
            S->Advance();
        }
        Require(!std::memcmp(A.Stereo,B.Stereo,sizeof(A.Stereo)) &&
                !std::memcmp(A.Stereo,C.Stereo,sizeof(A.Stereo)),"early skip, repeated result or reduced pickup changed");
        const FVoice* Theme=Playing(*A.M,"sting_dawn");
        if (T<Win)
        {
            Require(!Theme && !A.M->Ear.Dawn,"scene began during final blow");
            if (T==Strike) Require(Playing(*A.M,"wreck"),"lost Quadriga fall");
        }
        else if (T<Win+446)
        {
            Require(Theme && Theme->Start==Win*Quantum && Theme->Jitter==1,"pickup restarted or detuned");
            const double Time=(T-Win+1)/60.;
            Require(std::abs(Theme->Cursor/Theme->Take->Row.SampleRate-3.56-Time)<1./Rate,"short melody moved");
        }
        else Require(!Theme,"short theme failed to resolve");
    }
    Require(A.M->MusicDuck.Value>.95f,"summary accompaniment returned late");
    std::cout<<"Dawn: 84-tick fall and 7.44 s cadence stable across skips, reduced motion and repeated results\n";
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
    Sunrise::Results();
    Sunrise::ShortPhrase();
    Sunrise::Continuity();
    Sunrise::Transfer();
    Sunrise::Pressure();
}
