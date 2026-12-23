namespace Lantern
{
constexpr int Left=7, Right=9;
constexpr int Both=(1<<Left)|(1<<Right);

void Begin(FScene& S,bool Quiet=false)
{
    auto& F=S.F;
    F.Watch=12; F.Keeper=F.Boss=F.Online=true; F.State="gilded";
    F.Camera.X=450; F.Camera.Y=0; F.View.Yaw=180;
    if (Quiet) F.Music=F.Ambience=0;
    auto& B=S.Add("keeper",-10.5f,-3.4f);
    B.Yaw=TwoPi*.5f; B.Phase=2; B.Hp=B.MaxHp=640;
    B.Variant=(Left+1)|((Right+1)<<4);
    S.Move(2,"keeper_snuff",108,1,119);
}

void Name(FScene& S,FName Action,int Index,float X,float Z,int By=1)
{
    auto& B=S.F.Bodies[1];
    auto& F=S.F;
    auto& E=S.Emit("impact",2,By);
    E.Id=Index+1; E.Move=Action; E.Material=E.Element="light";
    E.X=X; E.Z=Z; E.Tx=Index==Left ? -10.5f : 10.5f; E.Tz=-5;
    if (Action=="name_snuff")
    {
        E.On=Index==Right;
        E.Amount=(F.Lamps&(1<<Index)) ? 1.f : 0.f;
        B.Variant|=1<<(E.On ? 9 : 8);
        if (E.Amount>0) B.Variant|=1<<(E.On ? 11 : 10);
        F.Lamps&=~(1<<Index);
    }
    else if (Action=="name_fall")
    {
        auto& V=F.Fields.emplace_back();
        V.Kind="lost_name"; V.Id=42; V.By=2; V.X=V.Tx=.77f; V.Z=V.Tz=-.64f;
        V.Warn=F.Tick; V.Start=F.Tick+48; V.End=F.Tick+75; V.Until=F.Tick+255; V.R=1.15f;
    }
    else if (Action=="name_catch")
    {
        auto& V=F.Fields.at(0);
        if (V.Warn!=V.Start) V.Until=F.Tick+240;
        V.Kind="carried_name"; V.By=By; V.X=X; V.Z=Z;
        V.Start=F.Tick; V.End=V.Until; V.R=2;
        V.Tx=E.Tx; V.Tz=E.Tz;
    }
    else if (Action=="name_drop")
    {
        auto& V=F.Fields.at(0);
        V.Kind="lost_name"; V.By=2; V.X=V.Tx=X; V.Z=V.Tz=Z;
        V.Warn=V.Start=V.End=F.Tick; V.R=1.15f;
    }
    else if (Action=="name_home" || Action=="name_lost")
    {
        if (Action=="name_home")
        {
            F.Lamps|=Both; S.Move(2,"stagger",0,180,0);
        }
        B.Variant=Action=="name_home" ? 0 : 4096;
        F.Fields.clear();
    }
}

void LostName(FScene& S,int T)
{
    auto& F=S.F;
    if (!T)
    {
        Begin(S); F.Music=.52f;
        S.Add("toxotes",3.9f,-1.43f);
    }
    auto& B=F.Bodies[1];
    if (T==108) Name(S,"name_snuff",Left,-10.5f,-5);
    if (T==126) Name(S,"name_snuff",Right,10.5f,-5);
    if (T>=132 && T<228) { B.Vz=2.875f; B.Z+=B.Vz/60; }
    if (T==180) Name(S,"name_fall",Left,-10.5f,-5);
    if (T==228) { B.Vz=0; S.Move(2,"keeper_draw",0,120,0); }
    if (T>=255 && T<277) F.Fields[0].X-=1.15f/60;
    if (T==277) Name(S,"name_catch",Right,.4f,-.64f);
    if (T>=277 && T<356)
    {
        auto& P=F.Bodies[0];
        P.X=F.Fields[0].X=.4f+.043f*(T-277); P.Vx=2.58f;
        P.Z=F.Fields[0].Z=-.64f-.01f*(T-277); P.Vz=-.6f;
        F.Camera.Y=-P.X*100; F.Camera.X=(P.Z+4.5f)*100;
    }
    if (T==356)
    {
        auto& P=F.Bodies[0]; P.Vx=P.Vz=0;
        Name(S,"name_drop",Right,P.X,P.Z);
    }
    if (T==388) Name(S,"name_catch",Right,3.9f,-1.43f,3);
    if (T>=388 && T<475)
    {
        auto& A=F.Bodies[2];
        A.Vx=3.91f; A.Vz=-2.14f;
        A.X=F.Fields[0].X=3.9f+(T-388)*A.Vx/60;
        A.Z=F.Fields[0].Z=-1.43f+(T-388)*A.Vz/60;
    }
    if (T==475)
    {
        F.Bodies[2].Vx=F.Bodies[2].Vz=0;
        Name(S,"name_home",Right,10.5f,-5,3);
    }
}

void Bearings(FScene& S,int T)
{
    auto& F=S.F;
    if (!T)
    {
        Begin(S,true); F.Camera.X=0;
        S.Move(2,"keeper_draw",0,120,0);
        F.Lamps&=~Both; F.Bodies[1].Variant|=3<<8;
        auto& V=F.Fields.emplace_back();
        V.Kind="lost_name"; V.By=2; V.Id=15; V.Warn=0; V.Start=V.End=1;
        V.Until=255; V.X=.41f; V.Z=-.2f;
    }
    if (T==12) Name(S,"name_catch",Right,.4f,-.2f);
    if (T==138) F.View.Yaw=0;
    if (T==234) Name(S,"name_home",Right,10.5f,-5);
    if (T==297)
    {
        F.View.Yaw=180;
        auto& B=F.Bodies[1];
        B.Variant=Left+1;
        Name(S,"name_snuff",Left,-10.5f,-5);
    }
    if (T==369) Name(S,"name_fall",Left,-10.5f,-5);
    if (T==455) Name(S,"name_catch",Left,-.11f,-.37f);
    if (T==557) Name(S,"name_home",Left,-10.5f,-5);
}

void Tell(FScene& S,FName Action)
{
    auto& F=S.F;
    auto& B=F.Bodies[1];
    const bool Tamp=Action=="keeper_tamp", Oil=Action=="keeper_oil", Sweep=Action=="keeper_sweep";
    const int Wind=Tamp ? 78 : Oil ? 84 : Sweep ? 72 : 75;
    S.Move(2,Action,Wind,Tamp ? 8 : Oil ? 25 : Sweep ? 22 : 6,76);
    for (int I=0; I<(Oil ? 3 : 1); ++I)
    {
        const FPoint At=Tamp ? FromHull(B,B.Yaw,-.25f,3.003769f) :
                        Oil ? FPoint{float(I*3-3),-.6f} : FPoint{B.X,B.Z};
        auto& W=F.Warnings.emplace_back();
        W.Id=100+F.Tick+I; W.Shape=Sweep ? "fan" : "ring"; W.By=2; W.Move=Action;
        W.Tick=W.AimLockTick=F.Tick; W.Lands=F.Tick+(Oil ? 132+I*12 : Wind);
        W.X=At.X; W.Z=At.Z; W.Yaw=B.Yaw;
        W.Radius=Tamp ? 1.4f : Oil ? 1.35f : Sweep ? 3.5f : 3.2f; W.Red=Tamp;
        auto& E=S.Emit("telegraph",2,1); E.Move=Action; E.Id=W.Id; E.Kind="keeper";
        E.Yaw=W.Yaw; E.X=W.X; E.Z=W.Z;
    }
}

void Touch(FScene& S,FName Action,bool Swing,int Index=0)
{
    auto& B=S.F.Bodies[1];
    auto& E=S.Emit(Swing ? "swing" : "impact",2,1);
    E.Move=Action; E.Kind="keeper"; E.Id=B.ActionTick+100+Index; E.Yaw=B.Yaw;
    FPoint P{B.X,B.Z};
    if (Action=="keeper_sweep") P=FromHull(B,B.Yaw-.4f*TwoPi*.5f,-.25f,3.491281f);
    if (Action=="keeper_tamp") P=FromHull(B,B.Yaw,-.25f,3.003769f);
    if (Action=="keeper_oil")
    {
        E.Tx=float(Index*3-3); E.Tz=-.6f;
        P=Swing ? FromHull(B,B.Yaw,-1.162f,.994f) : FPoint{E.Tx,E.Tz};
    }
    E.X=P.X; E.Z=P.Z;
    E.Element=E.Material=Action=="keeper_oil" || Action=="keeper_loss" ? "fire" : "bronze";
}

void UnderTheHood(FScene& S,int T)
{
    if (!T)
    {
        Begin(S); S.F.Music=.42f;
        auto& B=S.F.Bodies[1]; B.X=0; B.Z=-3.2f; B.Yaw=0; B.Variant=0;
        S.Move(2,"locomotion");
    }
    if (T==24) Tell(S,"keeper_sweep");
    if (T==96) Touch(S,"keeper_sweep",true);
    if (T==107) S.Hit("keeper_sweep","bronze","perfect",2,1);
    if (T==206) Tell(S,"keeper_tamp");
    if (T==273) S.Emit("dodge",1);
    if (T==284) { Touch(S,"keeper_tamp",true); Touch(S,"keeper_tamp",false); }
    if (T==399) Tell(S,"keeper_oil");
    for (int I=0; I<3; ++I)
    {
        if (T==483+12*I) Touch(S,"keeper_oil",true,I);
        if (T==531+12*I) Touch(S,"keeper_oil",false,I);
    }
    if (T==661) { Name(S,"name_lost",Left,.1f,-2.2f); Tell(S,"keeper_loss"); }
    if (T==736) { Touch(S,"keeper_loss",true); Touch(S,"keeper_loss",false); }
    if (T==737) S.Hit("keeper_loss","bronze","guarded",2,1);
    if (T==854) S.Emit("bossPhase",2);
}

void NamesAtDawn(FScene& S,int T)
{
    auto& F=S.F;
    if (!T)
    {
        Begin(S); F.Music=.65f;
        F.Bodies[1].X=-2; F.Bodies[1].Z=-2;
        S.Move(2,"keeper_draw",0,120,0);
    }
    if (T==143) Name(S,"name_snuff",Left,-10.5f,-5);
    if (T==161) Name(S,"name_snuff",Right,10.5f,-5);
    if (T==215) Name(S,"name_fall",Left,-10.5f,-5);
    if (T==320) Name(S,"name_catch",Right,.52f,-.56f);
    if (T==510) Name(S,"name_home",Right,10.5f,-5);
    if (T==605) S.Swing("heavy","heavy");
    if (T==620)
    {
        S.Hit("heavy","ash","heavy",1,2,true,true);
        F.Bodies[1].Hp=0;
        Sunrise::Victory(S); S.Emit("watchClear"); S.Emit("loot",1);
        S.Emit("over").Result="dawn";
    }
    if (T>=620) { F.Tick=620; F.DawnSeconds=std::min((T-620)/60.f,5.f); }
}
}

void KeeperAuditions()
{
    Take("LostName",664,Lantern::LostName);
    Take("LampBearing",666,Lantern::Bearings);
    Take("UnderTheHood",963,Lantern::UnderTheHood);
    Take("NamesAtDawn",1360,Lantern::NamesAtDawn);
}
