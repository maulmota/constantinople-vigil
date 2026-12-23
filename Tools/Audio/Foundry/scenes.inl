// Included by the standalone renderer. These are presentation frames only.
void FoundryStart(FScene& S)
{
    S.F.Boss=S.F.Bellfounder=true;
    S.F.Watch=9; S.F.Wave=2; S.F.Volume=.85f;
    S.Add("bellfounder",0,-4);
}

void FoundryTell(FScene& S,FName Move)
{
    const bool Rim=Move=="foundry_echo", Sweep=Move=="foundry_sweep", Crush=Move=="foundry_crush";
    const int Windup=Rim ? 81 : Sweep ? 60 : Crush ? 75 : 90;
    S.Move(2,Move,Windup,Sweep ? 21 : Crush ? 9 : 6,Rim ? 57 : Sweep ? 54 : Crush ? 72 : 6);
    if (Rim) S.Emit("bellOpen",2).Move=Move;
    const int Rays=Sweep || Crush ? 0 : 1;
    for (int K=-Rays; K<=Rays; ++K)
    {
        S.Tell(2,Move,Crush);
        auto& E=S.F.Events.back();
        auto& W=S.F.Warnings.back();
        E.Id=W.Id=S.F.Tick*10+K+4;
        E.X=W.X; E.Z=W.Z;
        E.Kind=W.Shape=Sweep ? "arc" : "line";
        E.Yaw=W.Yaw=(Sweep ? -45.f : K*42.f)*(TwoPi/360);
        E.Radius=Sweep ? 4.4f : Crush ? 9.f : 15.f;
        W.Radius=Sweep ? E.Radius : 0;
        W.Length=Sweep ? 0 : E.Radius; W.Width=Crush ? 1.8f : 1.2f;
        W.Lands=S.F.Tick+Windup;
    }
}

void FoundryCut(FScene& S)
{
    S.Move(2,"staggered",0,132,0);
    S.Emit("stagger",0,2);
    auto& E=S.Emit("bellSilenced",2,1);
    E.Move="foundry_echo"; E.Material="bronze"; E.Kind="bellfounder";
    E.X=S.F.Bodies[1].X; E.Z=S.F.Bodies[1].Z;
}

void PracticePost(FScene& S,int T)
{
    auto& F=S.F;
    if (!T)
    {
        F.Volume=.85f; F.Music=0; F.Ambience=.22f;
        F.Practice="practice_post";
        S.Add(F.Practice,.12f,-1.7f).Action="idle";
    }
    auto& P=F.Bodies[0];
    auto& Post=F.Bodies[1];
    if (T==9 || T==42 || T==73)
        S.Move(1,T==9 ? "thrust_1" : T==42 ? "thrust_2" : "sweep_3",T==73 ? 16 : 11);
    if (T==20 || T==53 || T==89)
    {
        const FName W=T==89 ? "heavy" : "light";
        S.Swing(P.Action,W); S.Hit(P.Action,"wood",W);
    }
    if (T==137) { P.Kind="varangian"; S.Move(1,"axe_heavy",24); }
    if (T==161) { S.Swing("axe_heavy","heavy"); S.Hit("axe_heavy","wood","heavy"); }
    if (T==211) { P.Kind="toxotes"; Post.X=-1.2f; Post.Z=-7; }
    for (int I=0; I<3; ++I)
    {
        const int Age=T-(229+39*I);
        const FName Move=I==0 ? "shot_1" : I==1 ? "shot_2" : "shot_3";
        if (Age==-14) S.Move(1,Move,14);
        if (Age==0)
        {
            S.Loose("arrow",0);
            F.Events.back().Move=Move;
        }
        if (Age==9)
        {
            S.Hit(Move,"wood",I==2 ? "heavy" : "light");
            if (I==2) S.Hit(Move,"wood","heavy");
        }
    }
    if (T==364) { P.Kind="kandelaptes"; Post.X=1.2f; S.Move(1,"ember_1",16); }
    if (T==380) S.Loose("ember",.52f);
    if (T==399) S.Hit("ember_1","wood","light",1,2,false,false,"fire");
    if (T==449) { P.Kind="spatharios"; Post.X=.14f; Post.Z=-1.7f; S.Move(1,"sabre_1",8); }
    if (T==473) S.Move(1,"sabre_2",9);
    if (T==457 || T==482) { S.Swing(P.Action); S.Hit(P.Action,"wood"); }
    if (T==531) { P.Kind="melodos"; S.Move(1,"mace_3",18); }
    if (T==549) { S.Swing("mace_3","heavy"); S.Hit("mace_3","wood","heavy",1,2,false,false,"bronze"); }
    if (T==614)
    {
        P.Kind="alchemist"; S.Move(1,"brine");
        S.Swing("brine"); S.Hit("brine","wood","light",1,2,false,false,"water");
    }
    if (T==669) { S.Move(1,"wildfire",28,108); S.Emit("skill",1).Move="wildfire"; }
    if (T>=697 && T<805 && (T-697)%12==0)
    {
        S.Swing("wildfire"); S.Hit("wildfire","wood","light",1,2,false,false,"fire");
    }
    if (T==805) S.Move(1,"locomotion");
}

void Bellfounder(FScene& S,int T)
{
    if (!T)
    {
        FoundryStart(S);
        S.Emit("spawn",2);
    }
    auto& B=S.F.Bodies[1];
    if (T<96)
    {
        B.Vz=1.42f;
        B.Z+=B.Vz/60;
    }
    else B.Vz=0;
    if (T==108 || T==776) FoundryTell(S,"foundry_toll");
    if (T==198 || T==866) S.Swing("foundry_toll","light",2);
    if (T==210 || T==878) FoundryTell(S,"foundry_echo");
    if (T==291) S.Swing("foundry_echo","heavy",2);
    if (T==365) FoundryTell(S,"foundry_sweep");
    if (T==425) { S.Swing("foundry_sweep","light",2); S.Hit("foundry_sweep","bronze","perfect",2,1); }
    if (T==515) FoundryTell(S,"foundry_crush");
    if (T==575) S.Emit("dodge",1);
    if (T==590) S.Swing("foundry_crush","heavy",2);
    if (T==667) { B.Phase=2; S.Emit("bossPhase",2); }
    if (T==907) S.Move(1,"thrust_1",11);
    if (T==918)
    {
        S.Swing("thrust_1"); FoundryCut(S); S.Hit("thrust_1","bronze");
    }
    if (T==983) S.Move(1,"heavy",21);
    if (T==1004) { S.Swing("heavy","heavy"); S.Hit("heavy","bronze","heavy"); }
    if (T==1060) { S.Move(1,"locomotion"); S.Move(2,"locomotion"); }
    if (T==1088) { S.Hit("thrust_1","bronze","heavy",1,2,false,true); B.Hp=0; }
}

void FoundryScore(FScene& S,int T)
{
    if (!T)
    {
        FoundryStart(S);
        S.F.Ambience=S.F.Effects=0;
    }
}

void FoundryAuditions()
{
    Take("PracticePost",864,PracticePost);
    Take("Bellfounder",1176,Bellfounder);
    Take("FoundryScore",588,FoundryScore);
}
