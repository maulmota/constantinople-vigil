// Listening fixtures for the keeper's events, in 60 Hz gameplay ticks.
// All sounds, including the two genuine releases, go through the director.
namespace Observatory
{
constexpr float Right=TwoPi*.25f;

void Start(FScene& S,bool Busy=false)
{
    auto& F=S.F;
    F.Watch=9; F.Wave=3; F.Hour=F.Boss=true; F.Volume=.85f;
    F.Online=Busy;
    S.Add("horologist",0,-3.35f);
    if (Busy)
    {
        F.State="drowned"; F.Flood=.14f;
        S.Add("martim",-1.42f,-2.11f).Build.WeaponSet="mattock";
        S.Add("toxotes",3.5f,1.77f).Build.WeaponSet="crossbow";
        S.Add("kandelaptes",-3.88f,.56f).Build.WeaponSet="codex";
    }
    else F.Ambience=F.Music=0;
}

void Dial(FScene& S,int Id,float X,float Z,float Yaw,bool Tell)
{
    auto& F=S.F;
    auto& W=F.Warnings.emplace_back();
    W.Id=Id; W.By=2; W.Move="hour_noon"; W.Shape="ring"; W.Red=true;
    W.X=X; W.Z=Z; W.Yaw=Yaw; W.Radius=2.65f; W.Tick=F.Bodies[1].ActionTick;
    W.Lands=W.Tick+168; W.AimLockTick=W.Tick+48;
    if (Tell)
    {
        auto& E=S.Emit("telegraph",2);
        E.Id=W.Id; E.Move=W.Move; E.X=X; E.Z=Z; E.Yaw=Yaw;
    }
}

void Contact(FScene& S,FName Material,float Radius,float Reach,float Turn=0,int Count=0)
{
    const auto& B=S.F.Bodies[1];
    auto& E=S.Emit("impact",2);
    E.Material=Material; E.Radius=Radius; E.Move=B.Action; E.Yaw=B.Yaw+Turn;
    E.X+=Reach*std::sin(E.Yaw); E.Z+=Reach*std::cos(E.Yaw);
    E.Amount=static_cast<float>(Count);
}

void Arrest(FScene& S)
{
    auto& B=S.F.Bodies[1];
    auto& E=S.Emit("hourBroken",2,1);
    E.Kind=B.Kind; E.Material="bronze"; E.Move="hour_noon"; E.Yaw=B.Yaw;
    E.X=B.X+.98f*std::sin(B.Yaw); E.Z=B.Z+.98f*std::cos(B.Yaw);
    S.Move(2,"staggered",180,0,0);
    S.Emit("stagger",0,2);
    B.Variant=0;
}

void Turn(FScene& S,int Age,bool Wins,bool Party=false)
{
    if (Age<0 || Age>168) return;
    auto& F=S.F;
    auto& B=F.Bodies[1];
    if (!Age) S.Move(2,"hour_noon",168,1,81);
    if (Age==168)
    {
        if (Wins) Arrest(S);
        else
        {
            S.Swing("hour_noon","heavy",2);
            Contact(S,"glass",2.65f,0);
            B.Variant=0;
        }
        return;
    }
    // Deliberately unsorted. The listener's invitation is third by id.
    if (Party)
    {
        Dial(S,145,-3.88f,.56f,-Right,!Age);
        Dial(S,101,-1.42f,-2.11f,-Right,!Age);
        Dial(S,122,3.50f,1.77f,0,!Age);
    }
    Dial(S,133,0,0,Wins ? Right : -Right,!Age);
    if (Wins)
    {
        auto& Listener=F.Bodies[0];
        Listener.X=1.70f*Unit((Age-58)/27.f);
        F.Camera.Y=-100.f*Listener.X;
        const int Quiet=std::clamp(Age-85,0,30);
        B.Variant=(Quiet/2)<<(Party ? 8 : 0);
    }
    if (Age==48 || Age==88 || Age==128)
        Contact(S,"bronze",.22f,.98f,0,3-(Age-48)/40);
}

void Eclipse(FScene& S,int Age)
{
    if (!Age)
    {
        S.F.Bodies[1].Phase=2;
        S.Move(2,"hour_eclipse",48,24,48); S.Emit("bossPhase",2);
    }
    if (Age==60) Contact(S,"glass",.76f,0);
}

void Sweep(FScene& S,int Age,bool Back=false)
{
    const int Wind=Back ? 60 : 72;
    const auto Move=Back ? "hour_return" : "hour_sweep";
    if (!Age)
    {
        S.Move(2,Move,Wind,28,Back ? 90 : 6);
        S.Tell(2,Move); S.F.Warnings.back().Shape="arc";
    }
    if (Age==Wind) S.Swing(Move,"heavy",2);
    if (Age==Wind+27) Contact(S,"bronze",.48f,3.50f,(Back ? -78.f : 78.f)*(TwoPi/360.f));
}

void Sight(FScene& S,int Age)
{
    if (!Age) { S.Move(2,"hour_sight",78,6,72); S.Tell(2,"hour_sight"); }
    if (Age==78)
    {
        S.Swing("hour_sight","light",2); Contact(S,"glass",.52f,3.50f);
    }
}

void Noon(FScene& S,int T)
{
    // Two isolated outcomes back to back for comparison, without the
    // normal 15-second gameplay cooldown between attempts.
    if (!T) Start(S);
    Turn(S,T-12,false);
    Turn(S,T-261,true);
}

void Gnomon(FScene& S,int T)
{
    if (!T) { Start(S); S.F.Bodies[1].Z=-5.65f; }
    auto& B=S.F.Bodies[1];
    if (T>0 && T<=59) { B.Vz=2.35f; B.Z+=B.Vz/60; }
    else B.Vz=0;
    Sight(S,T-71);
    Eclipse(S,T-235);
    Sweep(S,T-373); Sweep(S,T-479,true);
}

void FourDials(FScene& S,int T)
{
    if (!T) Start(S,true);
    if (T==10 || T==204) S.Move(3,"mattock_1",18,9,18);
    if (T==28 || T==222) S.Swing("mattock_1","light",3);
    if (T==31 || T==225) S.Hit("mattock_1","bronze","light",3);
    if (T==48) S.Move(3,"mattock_2",17,9,18);
    if (T==65) S.Swing("mattock_2","light",3);
    if (T==69) S.Hit("mattock_2","bronze","light",3);
    if (T==97) S.Move(3,"mattock_3",22,11,23);
    if (T==119) S.Swing("mattock_3","heavy",3);
    if (T==123) S.Hit("mattock_3","bronze","heavy",3);
    if (T==145) S.Move(3,"mattock_heavy",30,7,31);
    if (T==175) S.Swing("mattock_heavy","heavy",3);
    if (T==177) S.Hit("mattock_heavy","bronze","heavy",3,2,true);
    if (T>=7 && T<275)
    {
        const int Age=(T-7)%56;
        if (!Age) S.Move(4,"bolt_1",12,2,34);
        if (Age==12) Armaments::Launch(S,4,"bolt_1","bolt");
        if (Age==22) S.Hit("bolt_1","bronze","light",4);
        if (Age==31) Armaments::Latch(S,4);
    }
    if (T==2 || T==78 || T==220) S.Move(5,"glyph_1",13,3,16);
    if (T==15 || T==91 || T==233) Armaments::Launch(S,5,"glyph_1","glass_script");
    if (T==26 || T==102 || T==244) S.Hit("glyph_1","bronze","light",5,2,false,false,"glass");
    if (T==125) S.Move(5,"illuminate",14,1,23);
    if (T==139) Armaments::Page(S,5,0,-3.35f);
    if (T==169) Armaments::Ignite(S,5);
    Turn(S,T-96,true,true);
    if (T==191) S.Move(1,"guard");
    if (T==268) S.Move(1,"locomotion");
    auto& P=S.F.Bodies[0];
    if (T>=268 && T<298)
    {
        P.Vx=-2.2f; P.Vz=-4.17f;
        P.X+=P.Vx/60; P.Z+=P.Vz/60;
        S.F.Camera.X=430+100*P.Z; S.F.Camera.Y=-100*P.X;
    }
    else P.Vx=P.Vz=0;
    if (T==298) { S.Move(1,"execute",19,12,47); S.Swing("execute","execution"); }
    if (T==317) S.Hit("execute","bronze","execution");
}

void Eleven(FScene& S,int T)
{
    if (!T) { Start(S); S.F.Music=.65f; }
    Eclipse(S,T-539);
}
}

void HourAuditions()
{
    Take("Noon",520,Observatory::Noon);
    Take("Gnomon",643,Observatory::Gnomon);
    Take("FourDials",401,Observatory::FourDials);
    Take("Eleven",1260,Observatory::Eleven);
}
