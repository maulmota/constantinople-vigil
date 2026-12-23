// Standalone presentation fixtures. Geometry and times match VigilSounder.
// Duplicate tells are intentional. The two strips are separate warnings.
void PilotStart(FScene& S, FName Room="gilded")
{
    auto& F=S.F;
    F.Watch=6; F.Wave=2; F.Boss=F.Sounding=true; F.State=Room; F.Volume=.85f;
    S.Add("sounder",0,-6.85f);
}

void PilotTell(FScene& S, FName Move, bool End=false, bool Reverse=false)
{
    auto& F=S.F;
    auto& B=F.Bodies[1];
    const bool Scull=Move=="sounder_scull", Red=Move=="sounder_breaker";
    const int Delay=Scull ? 63 : Red ? 84 : 75;
    S.Move(2,Move,Delay,Scull ? 30 : 9,Red || Scull ? 72 : End ? 96 : 6);
    for (int K=0; K<(Red ? 1 : 2); ++K)
    {
        S.Tell(2,Move,Red);
        auto& W=F.Warnings.back();
        auto& E=F.Events.back();
        const int I=Reverse ? 1-K : K;
        const float Side=Move=="sounder_starboard" ? -1.f : 1.f;
        const float Across=Red ? 0.f : Scull ? (I ? .825f : -.825f) : Side*(I ? 3.35f : -1.95f);
        const float Ahead=Scull ? .18f : .85f;
        W.Id=E.Id=F.Tick*10+2+I;
        W.Lands=F.Tick+Delay; W.Shape=E.Kind=Scull ? "arc" : "line";
        W.Length=Scull ? 0.f : 14.f; W.Width=Red ? 3.2f : Scull ? 0.f : I ? 1.7f : 4.5f;
        W.Radius=Scull ? 2.266738f : 0.f; E.Radius=Scull ? W.Radius : W.Length;
        W.X=E.X=B.X+Ahead*std::sin(B.Yaw)+Across*std::cos(B.Yaw);
        W.Z=E.Z=B.Z+Ahead*std::cos(B.Yaw)-Across*std::sin(B.Yaw);
        W.Yaw=E.Yaw=B.Yaw+(Scull ? (I ? 82.5f : -82.5f)*TwoPi/360.f : 0.f);
    }
}

void PilotRelease(FScene& S, FName Move)
{
    auto& F=S.F;
    auto& B=F.Bodies[1];
    const bool Scull=Move=="sounder_scull", Red=Move=="sounder_breaker";
    auto& Swing=S.Emit("swing",2,1);
    Swing.Move=Move; Swing.Weight=Red ? "heavy" : "light";
    Swing.X=B.X; Swing.Z=B.Z; Swing.Yaw=B.Yaw;
    const float X=std::sin(B.Yaw), Z=std::cos(B.Yaw);
    for (int Side : {-1,1})
    {
        if (Move==(Side>0 ? "sounder_port" : "sounder_starboard")) continue;
        auto& E=S.Emit("impact",2); E.Move=Move; E.Material="water"; E.Yaw=B.Yaw;
        const float Across=Side*(Scull ? 1.4117f : 2.60f);
        const float Ahead=Scull ? 2.3695f : 1.31590272f;
        E.X=B.X+Ahead*X+Across*Z; E.Z=B.Z+Ahead*Z-Across*X;
        E.Radius=Scull ? .46f : .84f;
    }
    if (Scull) return;
    auto& Zone=F.Fields.emplace_back();
    Zone.Id=F.Tick+82; Zone.Kind=Move;
    Zone.X=B.X+.85f*X; Zone.Z=B.Z+.85f*Z;
    Zone.Tx=Zone.X+14*X; Zone.Tz=Zone.Z+14*Z;
    Zone.Start=F.Tick; Zone.Until=F.Tick+84;
}

void PilotFight(FScene& S,int T)
{
    if (!T) { PilotStart(S,"drowned"); S.F.Bodies[1].Z-=2.8f; S.Emit("spawn",2); }
    auto& F=S.F;
    auto& P=F.Bodies[0]; auto& B=F.Bodies[1];
    B.Vz=T<70 ? 2.4f : 0; B.Z+=B.Vz/60;
    P.Vx=P.Vz=0;
    if (T>=108 && T<128) P.Vx=4.2f;
    if (T>=210 && T<250) P.Vx=-4.2f;
    if (T>=270 && T<318) P.Vz=-5.5f;
    if (T>=366 && T<386) { P.Vx=-3.6f; P.Vz=-4.5f; }
    if (T>=511 && T<571) { P.Vx=2.6f; P.Vz=5.1f; }
    if (T>=639 && T<656) P.Vx=2.8f*60/17;
    if (T>=837 && T<857) P.Vx=-4.2f;
    if (T>=911 && T<959) P.Vz=-5.f;
    P.X+=P.Vx/60; P.Z+=P.Vz/60;
    F.Camera.Y=-100*P.X; F.Camera.X=430+100*P.Z;
    if (T==96 || T==808) PilotTell(S,"sounder_port",T==808);
    if (T==186 || T==718) PilotTell(S,"sounder_starboard",T==186);
    if (T==171 || T==883) PilotRelease(S,"sounder_port");
    if (T==261 || T==793) PilotRelease(S,"sounder_starboard");
    if (T==311) S.Move(1,"thrust_1",11);
    if (T==322) { S.Swing("thrust_1"); S.Hit("thrust_1","water"); }
    if (T==340 || T==956) S.Move(1,"heavy",21);
    if (T==361 || T==977)
    {
        S.Swing("heavy","heavy"); S.Hit("heavy","water","heavy",1,2,false,T==977);
        if (T==977) B.Hp=0;
    }
    if (T==366) { S.Move(1,"locomotion"); PilotTell(S,"sounder_scull"); }
    if (T==429) PilotRelease(S,"sounder_scull");
    if (T==440) S.Hit("sounder_scull","bronze","perfect",2,1);
    if (T==510) { B.Phase=2; S.Emit("bossPhase",2); }
    if (T==535) PilotTell(S,"sounder_breaker");
    if (T==619) PilotRelease(S,"sounder_breaker");
    if (T==639) { S.Move(1,"dodge"); S.Emit("dodge",1); }
    if (T==656) S.Move(1,"locomotion");
    if (T==824) S.Hit("sounder_starboard","bronze","perfect",2,1);
}

void Bearings(FScene& S, int T)
{
    if (!T) { PilotStart(S); S.F.Music=S.F.Ambience=0; }
    if (T==180) { S.F.View.Yaw=0; S.F.Camera.X=-430; }
    if (T==12 || T==192) PilotTell(S,"sounder_port");
    if (T==102 || T==282) PilotTell(S,"sounder_starboard",false,true);
}

void SounderAuditions()
{
    Take("Sounder",1128,PilotFight);
    Take("FindTheGap",360,Bearings);
    const auto Room=[](FScene& S,int T,FName Name)
    {
        if (!T) { PilotStart(S,Name); S.F.Ambience=S.F.Effects=0; }
    };
    Take("ProwGilded",294,[&](FScene& S,int T){ Room(S,T,"gilded"); });
    Take("ProwDrowned",294,[&](FScene& S,int T){ Room(S,T,"drowned"); });
    Take("ProwBurning",294,[&](FScene& S,int T){ Room(S,T,"burning"); });
}
