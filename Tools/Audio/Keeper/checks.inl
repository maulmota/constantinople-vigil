// These checks drive the same director, mixer and sample clock as a game frame.
namespace Lantern
{
using Arsenal::Inspect;
using Arsenal::Count;

void Watches()
{
    FScene S;
    auto& F=S.F;
    F.Boss=true;
    for (int Flags=0; Flags<16; ++Flags)
        for (int I=0; I<2; ++I)
            for (int W=3; W<=12; W+=3)
            {
                F.Watch=W; F.Phase=I ? "wave" : "breath";
                F.Bellfounder=(Flags&1)!=0; F.Sounding=(Flags&2)!=0;
                F.Hour=(Flags&4)!=0; F.Keeper=(Flags&8)!=0;
                const auto Expected=W==3 ? (F.Bellfounder ? EBoss::Bellfounder : EBoss::Warden) :
                                    W==6 ? (F.Sounding ? EBoss::Sounder : EBoss::Empress) :
                                    W==9 ? (F.Hour ? EBoss::Horologist : EBoss::Quadriga) :
                                           (F.Keeper ? EBoss::Keeper : EBoss::Echo);
                Require(Inspect(S,true).Ear.Boss==Expected,"unrelated Watch selection changed score");
            }
    S.Add("echo",1,2);
    Require(Inspect(S,true).Ear.Boss==EBoss::Echo,"Keeper displaced visible Echo");
    F.Keeper=false; F.Bodies[1].Kind="keeper";
    Require(Inspect(S,true).Ear.Boss==EBoss::Keeper,"missing visible Keeper");
    F.Bodies[1].Hp=0;
    Require(Inspect(S).Ear.Boss==EBoss::Keeper,"Keeper lost defeated cadence");
    F.Watch=3;
    Require(Inspect(S).Ear.Boss==EBoss::Bellfounder,"Keeper cadence leaked between Watches");
}

void Transitions()
{
    FScene S;
    auto& F=S.F;
    for (int T=0; T<=496; ++T)
    {
        F.Tick=T;
        LostName(S,T);
        // An old impact may be retained for a second frame by a client.
        if (T==108 || T==126 || T==277 || T==475)
        {
            const auto Duplicate=F.Events.back();
            F.Events.push_back(Duplicate);
        }
        auto P=Inspect(S,T==0);
        Require(P.Ear.Lamps==F.Lamps,"stale lamp harmony");
        Require(Count(S,P,"name_snuff")==int(T==108 || T==126) &&
                Count(S,P,"name_fall")==int(T==180) &&
                Count(S,P,"name_catch")==int(T==277 || T==388) &&
                Count(S,P,"name_drop")==int(T==356) &&
                Count(S,P,"name_home")==int(T==475) &&
                !Count(S,P,"name_lost"),"wrong transition or duplicate");
        Require(!Count(S,P,"lamp_lit") && !Count(S,P,"lamp_out"),"double lamp on reserved site");
        Require(Count(S,P,"keeper_sole")==int(T==144 || T==168 || T==192 || T==216),"backward gait");
        Require(Count(S,P,"name_lamp")==int(T==314),"destination leaked to non-carrier");
        Require(Count(S,P,"name_step")==int(T==228 || T==255),"wrong loose flame footfall");
        for (int I=0; I<P.Count; ++I)
        {
            const auto& R=P.Requests[I];
            if (R.Key!=S.M->Bank.Find("name_snuff")) continue;
            Require(R.At.X==(T==108 ? -10.5f : 10.5f) && R.At.Z==-5 &&
                    R.Pitch==(T==108 ? 1.f : .8408964f),"reflected snuff in wrong place or key");
        }
    }
    // Interrupt in retreat. The stolen lights return silently, another
    // lamp remains independently audible throughout the transition.
    for (int Death=0; Death<2; ++Death)
    {
        FScene A;
        Begin(A); auto& G=A.F;
        Inspect(A,true); G.Tick=108;
        Name(A,"name_snuff",Left,-10.5f,-5);
        G.Lamps&=~1;
        const auto Off=Inspect(A);
        Require(Count(A,Off,"lamp_out")==1 && Count(A,Off,"name_snuff")==1,"lost unrelated lamp");
        G.Tick=109; G.Lamps|=(1<<Left); G.Bodies[1].Variant=0;
        A.Move(2,"stagger"); if (Death) G.Bodies[1].Hp=0;
        Require(!Count(A,Inspect(A),"lamp_lit"),"false reward on interruption");
        G.Tick=110; G.Lamps|=1;
        Require(Count(A,Inspect(A),"lamp_lit")==1,"ordinary lamp stayed locked");
        G.Tick=180;
        const auto P=Inspect(A);
        Require(!Count(A,P,"name_fall") && !Count(A,P,"keeper_sole"),"invented interrupted cue");
    }
}

void Compass()
{
    FScene S;
    auto& F=S.F;
    Begin(S,true);
    F.Camera.Y=-530; F.Camera.X=-320;
    F.Bodies[0].X=4; F.Bodies[0].Z=8;
    auto& M=*S.M;
    for (int Turn=0; Turn<8; ++Turn)
    {
        F.View.Yaw=Turn*45.;
        FPacket P=Inspect(S,true);
        P.Ear.Guiding=P.Ear.LooseName=true;
        for (const EAccent Accent:{EAccent::Name,EAccent::Wick,EAccent::Guide})
        {
            const float Yaw=TwoPi*Turn/8;
            for (const FPoint At:{FPoint(7,-4),FPoint(-2,-8),FPoint(9,5),FPoint(5.4f,-2.9f)})
            {
                M.Live=P.Count=0;
                const char* Key=Accent==EAccent::Guide ? "name_lamp" :
                                Accent==EAccent::Name ? "name_home" : "name_step";
                P.Add(M.Bank.Find(Key),At,1,1,0,1,0,Accent);
                M.Accept(P);
                Require(M.Live==1,"silent reminder");
                auto& V=M.Playing[0];
                const float X=At.X-5.3f, Z=At.Z+3.2f, R=std::sqrt(X*X+Z*Z);
                const float Expected=R<.75f ? 0 : -.89f*(X*std::cos(Yaw)+Z*std::sin(Yaw))/R;
                const float A=Square(V.TargetL), B=Square(V.TargetR);
                Require(std::abs((B-A)/(B+A)-Expected)<.00001f,"caption and camera disagree");
                if (Accent==EAccent::Guide && R>=.75f)
                {
                    const auto& Policy=Strips[static_cast<int>(EBus::Host)];
                    const float Metres=std::sqrt(Square(At.X-4)+Square(At.Z-8));
                    const float Level=std::max(.72f,1.f/(1.f+std::pow(Metres/Policy.Radius,Policy.Power)));
                    Require(std::abs(std::sqrt(A+B)/V.Trim-Policy.Gain*Level)<.00001f,"distance from wrong origin");
                }
                auto Changed=P.Ear;
                Changed.ForwardX*=-1; Changed.ForwardZ*=-1;
                V.Place(Changed,false);
                Require(A==Square(V.TargetL) && B==Square(V.TargetR),"mid-word camera flip");
            }
        }
    }
    FScene R;
    double L[2]{}, RightSide[2]{};
    for (int T=0; T<=238; ++T)
    {
        Lantern::Bearings(R,T); R.Advance();
        if ((T>=49 && T<72) || (T>=167 && T<190))
            for (int I=0; I<Quantum; ++I)
            {
                L[T>100]+=Square(R.Stereo[2*I]);
                RightSide[T>100]+=Square(R.Stereo[2*I+1]);
            }
        if (T==238) Require(!Playing(*R.M,"name_lamp"),"guide after confirmed return");
    }
    Require(RightSide[0]>4*L[0] && L[1]>4*RightSide[1],"weak or reversed camera bearing");
    std::cout<<"Keeper camera 96 projections, isolated lamp sides "
             <<10*std::log10(RightSide[0]/L[0])<<" / "<<10*std::log10(L[1]/RightSide[1])<<" dB\n";
}

void Client()
{
    FScene S;
    Lantern::Bearings(S,0);
    auto& F=S.F;
    F.Tick=100; Name(S,"name_catch",Right,1,0);
    F.Events.clear();
    F.Tick=137;
    const auto First=Inspect(S,true);
    Require(!Count(S,First,"name_lamp") && !Count(S,First,"name_catch"),"invented join cue");
    F.Tick=195;
    Require(!Count(S,Inspect(S),"name_lamp"),"hint replay after sleep");
    F.Tick=198;
    Require(Count(S,Inspect(S),"name_lamp")==1,"missed 20 Hz reminder");
    Require(!Count(S,Inspect(S),"name_lamp"),"repeated same-tick reminder");
    F.Tick=204; Name(S,"name_drop",Right,-7,6); Inspect(S);
    for (int T=207; T<=303; T+=3)
    {
        F.Tick=T;
        auto P=Inspect(S);
        Require(Count(S,P,"name_step")==int(T==243 || T==297),"dropped reminder cadence");
        for (int I=0; I<P.Count; ++I)
            if (P.Requests[I].Accent==EAccent::Wick)
                Require(P.Requests[I].At.X==-7 && P.Requests[I].At.Z==6,"wrong rescue point");
    }
}

void Gallery()
{
    FScene S;
    FScore A,B;
    Require(A.Prepare(S.M->Bank) && B.Prepare(S.M->Bank),"Keeper score setup");
    FListener Ear;
    Ear.Air=EAir::Drowned; Ear.Boss=EBoss::Keeper; Ear.Watch=12; Ear.Safe=false;
    constexpr int Period=49*Rate;
    double Missing=0, Tail=0;
    for (int I=0; I<Period+3*Rate; ++I)
    {
        const int Since=I-Period;
        Ear.KeeperDawn=Ear.Safe=Since>=Rate;
        Ear.Lamps=4095;
        float L=0,R=0,AL=0,AR=0,LastL=0,LastR=0;
        A.Sample(Ear,L,R,AL,AR,&LastL,&LastR);
        if (Since>=-Rate && Since<Rate/4) Ear.Lamps&=~Both;
        float X=0,Z=0,AX=0,AZ=0,RestL=0,RestR=0;
        B.Sample(Ear,X,Z,AX,AZ,&RestL,&RestR);
        if (Since>=-Rate && Since<Rate/4) Missing+=Square(X-L)+Square(Z-R);
        // Give the crown its .32 s ramp after the light returns at .25 s.
        else if (Since>=Frames(.58f))
            Require(L==X && R==Z && LastL==RestL && LastR==RestR,"singers lost the seven-beat phase");
        if (Since<Rate || Since>=Rate+Frames(1.67f))
            Require(LastL==0 && LastR==0,"choir masked wick or played before the cut");
        else Tail+=Square(LastL)+Square(LastR);
    }
    Require(Missing>.001 && Tail>.001,"no lamp change or no choir at Dawn");
}

void Mix()
{
    FScene S;
    auto& M=*S.M;
    Begin(S,true);
    auto P=Inspect(S,true);
    P.Count=0;
    for (int I=0; I<MaxRequests; ++I)
        P.Add(M.Bank.Find("keeper_light"),{.2f,1});
    P.Add(M.Bank.Find("warn_keeper_tamp"),{0,2},1,1,0,1,0,EAccent::Tell);
    P.Add(M.Bank.Find("danger"),{0,2},1,1,0,1,0,EAccent::Danger);
    P.Add(M.Bank.Find("perfect_guard"),{0,1},1,1,0,1,0,EAccent::Perfect);
    P.Add(M.Bank.Find("name_catch"),{1,0},1,1,0,1,0,EAccent::Name);
    Require(P.Count==MaxRequests,"packet overflow");
    M.Accept(P); M.Render(S.Stereo,Quantum);
    for (const auto* Key:{"warn_keeper_tamp","danger","perfect_guard","name_catch"})
        Require(Playing(M,Key) && Playing(M,Key)->FadeStep>=0,"masked guard, danger or name");
    Require(Maximum(S.Stereo)>.005f && Maximum(S.Stereo)<.79001f,"invalid stress peak");
    for (int Path=0; Path<2; ++Path)
    {
        FScene A;
        for (int I=0; I<=854; ++I)
        {
            if (Path) UnderTheHood(A,I); else LostName(A,I);
            A.F.Effects=A.F.Ambience=A.F.Music=0;
            A.Advance();
            Require(Maximum(A.Stereo)==0,"Keeper bypassed a fader");
        }
    }
}

void Attacks()
{
    FScene S;
    for (int T=0; T<=870; ++T)
    {
        S.F.Tick=T; UnderTheHood(S,T);
        const auto P=Inspect(S,T==0);
        Require(Count(S,P,"warn_keeper_sweep")==int(T==24) && Count(S,P,"keeper_sweep")==int(T==96) &&
                Count(S,P,"perfect_guard")==int(T==107) && Count(S,P,"danger")==int(T==206) &&
                Count(S,P,"warn_keeper_tamp")==int(T==206) && Count(S,P,"keeper_tamp")==int(T==284) &&
                Count(S,P,"warn_keeper_oil")==int(T==399) &&
                Count(S,P,"keeper_pour")==int(T==483 || T==495 || T==507) &&
                Count(S,P,"keeper_oil")==int(T==531 || T==543 || T==555) &&
                Count(S,P,"name_lost")==int(T==661) && Count(S,P,"warn_keeper_loss")==int(T==661) &&
                Count(S,P,"keeper_loss")==int(T==736) && Count(S,P,"keeper_open")==int(T==854),
                "wrong warning, release, guard or contact");
        const bool Moving=T>=96 && T<=117;
        Require(P.Ear.Hood.Spatial==Moving,"hood extends beyond sweep");
        if (Moving)
        {
            const float Angle=TwoPi/360.f*(-72.f+144.f*(T-96)/21.f);
            const float X=3.491281f*std::sin(Angle)-.25f*std::cos(Angle);
            const float Z=3.491281f*std::cos(Angle)+.25f*std::sin(Angle)-3.2f;
            Require(std::abs(P.Ear.Hood.X-X)<.0001f && std::abs(P.Ear.Hood.Z-Z)<.0001f,"tip drift");
        }
        for (int I=0; I<P.Count; ++I)
        {
            const auto& R=P.Requests[I];
            if (R.Key==S.M->Bank.Find("keeper_tamp"))
                Require(R.At.X==-.25f && std::abs(R.At.Z+.196231f)<.0001f,"wrong floor contact");
            if (R.Key==S.M->Bank.Find("keeper_oil"))
                Require(R.At.X==(T-543)/4.f && R.At.Z==-.6f,"wrong landing in oil volley");
        }
    }
    S.F.Tick=900; Tell(S,"keeper_oil"); Inspect(S);
    for (int T=901; T<=1060; ++T)
    {
        S.F.Tick=T;
        const auto P=Inspect(S);
        Require(!Count(S,P,"keeper_pour") && !Count(S,P,"keeper_oil"),"invented cancelled oil");
    }
}
}

void VerifyKeeper()
{
    Lantern::Watches();
    Lantern::Transitions();
    Lantern::Attacks();
    Lantern::Compass();
    Lantern::Client();
    Lantern::Gallery();
    Lantern::Mix();
    std::cout<<"Keeper late join, 20 Hz cadence, score seam, choir tail, full packet and mute passed\n";
    std::cout<<"Keeper Watch selection, double snuff, rescue, cancellation, physical contacts and warnings passed\n";
}
